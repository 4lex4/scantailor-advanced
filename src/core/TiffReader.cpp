// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "TiffReader.h"

#include <imageproc/ImageBits.h>
#include <tiff.h>
#include <tiffio.h>

#include <QDebug>
#include <QIODevice>
#include <QImage>
#include <QRgb>
#include <QSysInfo>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <new>
#include <utility>

#include "Dpm.h"
#include "ImageMetadata.h"
#include "ImageMetadataLoader.h"
#include "NonCopyable.h"
#include "VirtualFunction.h"

namespace {
constexpr int kMaxIndexedBitsPerSample{8};
constexpr uint32_t kAlphaMask{0xFF000000U};
constexpr uint32_t kRedMask{0x00FF0000U};
constexpr uint32_t kGreenMask{0x0000FF00U};
constexpr uint32_t kBlueMask{0x000000FFU};
constexpr unsigned kRedShift{16U};
constexpr unsigned kGreenShift{8U};
constexpr unsigned kByteShift{8U};
constexpr unsigned char kBigEndianMagic{0x4d};
constexpr unsigned char kLittleEndianMagic{0x49};
constexpr int kTiffVersionClassic{42};
constexpr int kTiffVersionBig{43};
constexpr float kCmPerMeter{100.0F};

template <typename... Args>
int tiffGetField(TIFF* handle, uint32_t tag, Args&&... args) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
  return TIFFGetField(handle, tag, std::forward<Args>(args)...);
}

template <typename... Args>
int tiffGetFieldDefaulted(TIFF* handle, uint32_t tag, Args&&... args) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
  return TIFFGetFieldDefaulted(handle, tag, std::forward<Args>(args)...);
}

tsize_t deviceRead(thandle_t context, tdata_t data, tsize_t size) {
  auto* dev = static_cast<QIODevice*>(context);
  return static_cast<tsize_t>(dev->read(static_cast<char*>(data), size));
}

tsize_t deviceWrite([[maybe_unused]] thandle_t context, [[maybe_unused]] tdata_t data, [[maybe_unused]] tsize_t size) {
  // Not implemented.
  return 0;
}

toff_t deviceSeek(thandle_t context, toff_t offset, int whence) {
  auto* dev = static_cast<QIODevice*>(context);

  switch (whence) {
    case SEEK_SET:
      dev->seek(offset);
      break;
    case SEEK_CUR:
      dev->seek(dev->pos() + offset);
      break;
    case SEEK_END:
      dev->seek(dev->size() + offset);
      break;
    default:
      break;
  }
  return dev->pos();
}

int deviceClose(thandle_t context) {
  auto* dev = static_cast<QIODevice*>(context);
  dev->close();
  return 0;
}

toff_t deviceSize(thandle_t context) {
  const auto* dev = static_cast<const QIODevice*>(context);
  return dev->size();
}

int deviceMap(thandle_t, tdata_t*, toff_t*) {
  // Not implemented.
  return 0;
}

void deviceUnmap(thandle_t, tdata_t, toff_t) {
  // Not implemented.
}

void convertAbgrToArgb(const uint32_t* src, uint32_t* dst, int count) {
  for (int i = 0; i < count; ++i) {
    const uint32_t srcWord = src[i];
    uint32_t dstWord = srcWord & kAlphaMask;                 // A
    dstWord |= (srcWord & kRedMask) >> kRedShift;            // B
    dstWord |= srcWord & kGreenMask;                         // G
    dstWord |= (srcWord & kBlueMask) << kRedShift;           // R
    dst[i] = dstWord;
  }
}
}  // namespace

class TiffReader::TiffHeader {
 public:
  enum class Signature : std::uint8_t { INVALID_SIGNATURE, TIFF_BIG_ENDIAN, TIFF_LITTLE_ENDIAN };

  TiffHeader() = default;

  TiffHeader(Signature signature, int version) : m_signature(signature), m_version(version) {}

  [[nodiscard]] Signature signature() const { return m_signature; }

  [[nodiscard]] int version() const { return m_version; }

 private:
  Signature m_signature{Signature::INVALID_SIGNATURE};
  int m_version{0};
};


class TiffReader::TiffHandle {
 public:
  explicit TiffHandle(TIFF* handle) : m_handle(handle) {}

  TiffHandle(const TiffHandle&) = delete;
  TiffHandle& operator=(const TiffHandle&) = delete;
  TiffHandle(TiffHandle&&) = delete;
  TiffHandle& operator=(TiffHandle&&) = delete;

  ~TiffHandle() {
    if (m_handle) {
      TIFFClose(m_handle);
    }
  }

  [[nodiscard]] TIFF* handle() const { return m_handle; }

 private:
  TIFF* m_handle;
};


template <typename T>
class TiffReader::TiffBuffer : private NonCopyable {

 public:
  TiffBuffer() = default;

  explicit TiffBuffer(tsize_t numItems) : m_data(static_cast<T*>(_TIFFmalloc(numItems * sizeof(T)))) {
    if (!m_data) {
      throw std::bad_alloc();
    }
  }

  TiffBuffer(const TiffBuffer&) = delete;
  TiffBuffer& operator=(const TiffBuffer&) = delete;
  TiffBuffer(TiffBuffer&&) = delete;
  TiffBuffer& operator=(TiffBuffer&&) = delete;

  ~TiffBuffer() {
    if (m_data) {
      _TIFFfree(m_data);
    }
  }

  T* data() { return m_data; }

  void swap(TiffBuffer& other) { std::swap(m_data, other.m_data); }

 private:
  T* m_data{nullptr};
};


struct TiffReader::TiffInfo {
  int width{0};
  int height{0};
  uint16_t bitsPerSample{1};
  uint16_t samplesPerPixel{1};
  uint16_t sampleFormat{SAMPLEFORMAT_UINT};
  uint16_t photometric{PHOTOMETRIC_MINISBLACK};
  bool hostBigEndian{QSysInfo::ByteOrder == QSysInfo::BigEndian};
  bool fileBigEndian{false};
};

namespace {
template <typename InfoT, typename HandleT, typename HeaderT>
InfoT readTiffInfo(const HandleT& tif, const HeaderT& header) {
  InfoT info;
  info.fileBigEndian = (header.signature() == HeaderT::Signature::TIFF_BIG_ENDIAN);

  uint16_t compression = 1;
  tiffGetField(tif.handle(), TIFFTAG_COMPRESSION, &compression);
  switch (compression) {
    case COMPRESSION_CCITTFAX3:
    case COMPRESSION_CCITTFAX4:
    case COMPRESSION_CCITTRLE:
    case COMPRESSION_CCITTRLEW:
      info.photometric = PHOTOMETRIC_MINISWHITE;
      break;
    default:
      break;
  }

  tiffGetField(tif.handle(), TIFFTAG_IMAGEWIDTH, &info.width);
  tiffGetField(tif.handle(), TIFFTAG_IMAGELENGTH, &info.height);
  tiffGetField(tif.handle(), TIFFTAG_BITSPERSAMPLE, &info.bitsPerSample);
  tiffGetField(tif.handle(), TIFFTAG_SAMPLESPERPIXEL, &info.samplesPerPixel);
  tiffGetField(tif.handle(), TIFFTAG_SAMPLEFORMAT, &info.sampleFormat);
  tiffGetField(tif.handle(), TIFFTAG_PHOTOMETRIC, &info.photometric);
  return info;
}

template <typename InfoT>
[[nodiscard]] bool mapsToBinaryOrIndexed8(const InfoT& info) {
  if ((info.samplesPerPixel != 1) || (info.sampleFormat != SAMPLEFORMAT_UINT)
      || (info.bitsPerSample > kMaxIndexedBitsPerSample)) {
    return false;
  }

  switch (info.photometric) {
    case PHOTOMETRIC_PALETTE:
    case PHOTOMETRIC_MINISBLACK:
    case PHOTOMETRIC_MINISWHITE:
      return true;
    default:
      break;
  }
  return false;
}
}  // namespace

bool TiffReader::canRead(QIODevice& device) {
  if (!device.isReadable()) {
    return false;
  }
  if (device.isSequential()) {
    // libtiff needs to be able to seek.
    return false;
  }

  const TiffHeader header(readHeader(device));
  return checkHeader(header);
}

ImageMetadataLoader::Status TiffReader::readMetadata(QIODevice& device,
                                                     const VirtualFunction<void, const ImageMetadata&>& out) {
  if (!device.isReadable()) {
    return ImageMetadataLoader::Status::GENERIC_ERROR;
  }
  if (device.isSequential()) {
    // libtiff needs to be able to seek.
    return ImageMetadataLoader::Status::GENERIC_ERROR;
  }

  if (!checkHeader(TiffHeader(readHeader(device)))) {
    return ImageMetadataLoader::Status::FORMAT_NOT_RECOGNIZED;
  }

  const TiffHandle tif(TIFFClientOpen("file", "rBm", &device, &deviceRead, &deviceWrite, &deviceSeek, &deviceClose,
                                      &deviceSize, &deviceMap, &deviceUnmap));
  if (!tif.handle()) {
    return ImageMetadataLoader::Status::GENERIC_ERROR;
  }

  while (true) {
    out(currentPageMetadata(tif));
    if (TIFFReadDirectory(tif.handle()) == 0) {
      break;
    }
  }
  return ImageMetadataLoader::Status::LOADED;
}

QImage TiffReader::readImage(QIODevice& device, const int pageNum) {
  if (!device.isReadable()) {
    return {};
  }
  if (device.isSequential()) {
    // libtiff needs to be able to seek.
    return {};
  }

  const TiffHeader header(readHeader(device));
  if (!checkHeader(header)) {
    return {};
  }

  const TiffHandle tif(TIFFClientOpen("file", "rBm", &device, &deviceRead, &deviceWrite, &deviceSeek, &deviceClose,
                                      &deviceSize, &deviceMap, &deviceUnmap));
  if (!tif.handle()) {
    return {};
  }

  if (!TIFFSetDirectory(tif.handle(), static_cast<uint16_t>(pageNum))) {
    return {};
  }

  const auto info(readTiffInfo<TiffInfo>(tif, header));

  const ImageMetadata metadata(currentPageMetadata(tif));

  QImage image;

  if (mapsToBinaryOrIndexed8(info)) {
    // Common case optimization.
    image = extractBinaryOrIndexed8Image(tif, info);
  } else {
    // General case.
    image = QImage(info.width, info.height, info.samplesPerPixel == 3 ? QImage::Format_RGB32 : QImage::Format_ARGB32);
    if (image.isNull()) {
      throw std::bad_alloc();
    }

    // For ABGR -> ARGB conversion.
    TiffBuffer<uint32_t> tmpBuffer;
    const uint32_t* srcLine = nullptr;
    auto* dstLine = imageproc::pixelData<uint32_t>(image);

    if (image.bytesPerLine() == static_cast<std::ptrdiff_t>(4) * info.width) {
      // We can avoid creating a temporary buffer in this case.
      if (!TIFFReadRGBAImageOriented(tif.handle(), info.width, info.height, dstLine, ORIENTATION_TOPLEFT, 0)) {
        return {};
      }
      srcLine = dstLine;
    } else {
      TiffBuffer<uint32_t>(static_cast<tsize_t>(info.width) * info.height).swap(tmpBuffer);
      if (!TIFFReadRGBAImageOriented(tif.handle(), info.width, info.height, tmpBuffer.data(), ORIENTATION_TOPLEFT, 0)) {
        return {};
      }
      srcLine = tmpBuffer.data();
    }

    assert(image.bytesPerLine() % 4 == 0);
    const int dstStride = image.bytesPerLine() / 4;
    for (int y = 0; y < info.height; ++y) {
      convertAbgrToArgb(srcLine, dstLine, info.width);
      srcLine += info.width;
      dstLine += dstStride;
    }
  }

  if (!metadata.dpi().isNull()) {
    const Dpm dpm(metadata.dpi());
    image.setDotsPerMeterX(dpm.horizontal());
    image.setDotsPerMeterY(dpm.vertical());
  }
  return image;
}  // TiffReader::readImage

TiffReader::TiffHeader TiffReader::readHeader(QIODevice& device) {
  std::array<char, 4> data{};
  if (device.peek(data.data(), static_cast<std::int64_t>(data.size())) != static_cast<std::int64_t>(data.size())) {
    return {};
  }

  const auto byte0 = static_cast<unsigned char>(data[0]);
  const auto byte1 = static_cast<unsigned char>(data[1]);
  const auto versionByte0 = static_cast<unsigned>(static_cast<unsigned char>(data[2]));
  const auto versionByte1 = static_cast<unsigned>(static_cast<unsigned char>(data[3]));

  if ((byte0 == kBigEndianMagic) && (byte1 == kBigEndianMagic)) {
    const auto version = static_cast<int>((versionByte0 << kByteShift) + versionByte1);
    return {TiffHeader::Signature::TIFF_BIG_ENDIAN, version};
  } else if ((byte0 == kLittleEndianMagic) && (byte1 == kLittleEndianMagic)) {
    const auto version = static_cast<int>((versionByte1 << kByteShift) + versionByte0);
    return {TiffHeader::Signature::TIFF_LITTLE_ENDIAN, version};
  } else {
    return {};
  }
}

bool TiffReader::checkHeader(const TiffHeader& header) {
  if (header.signature() == TiffHeader::Signature::INVALID_SIGNATURE) {
    return false;
  }
  if ((header.version() != kTiffVersionClassic) && (header.version() != kTiffVersionBig)) {
    return false;
  }
  return true;
}

ImageMetadata TiffReader::currentPageMetadata(const TiffHandle& tif) {
  uint32_t width = 0;
  uint32_t height = 0;
  float xres = 0;
  float yres = 0;
  uint16_t resUnit = 0;
  tiffGetField(tif.handle(), TIFFTAG_IMAGEWIDTH, &width);
  tiffGetField(tif.handle(), TIFFTAG_IMAGELENGTH, &height);
  tiffGetField(tif.handle(), TIFFTAG_XRESOLUTION, &xres);
  tiffGetField(tif.handle(), TIFFTAG_YRESOLUTION, &yres);
  tiffGetFieldDefaulted(tif.handle(), TIFFTAG_RESOLUTIONUNIT, &resUnit);
  return {QSize(static_cast<int>(width), static_cast<int>(height)), getDpi(xres, yres, resUnit)};
}

Dpi TiffReader::getDpi(float xres, float yres, unsigned resUnit) {
  switch (resUnit) {
    case RESUNIT_INCH:  // inch
      return {static_cast<int>(std::lround(xres)), static_cast<int>(std::lround(yres))};
    case RESUNIT_CENTIMETER:  // cm
      return Dpi(Dpm(static_cast<int>(std::lround(xres * kCmPerMeter)),
                     static_cast<int>(std::lround(yres * kCmPerMeter))));
    default:
      break;
  }
  return {};
}

QImage TiffReader::extractBinaryOrIndexed8Image(const TiffHandle& tif, const TiffInfo& info) {
  QImage::Format format = QImage::Format_Indexed8;
  if (info.bitsPerSample == 1) {
    // Because we specify B option when opening, we can
    // always use Format_Mono, and not Format_MonoLSB.
    format = QImage::Format_Mono;
  }

  QImage image(info.width, info.height, format);
  if (image.isNull()) {
    throw std::bad_alloc();
  }

  const int numColors = static_cast<int>(1U << info.bitsPerSample);
  image.setColorCount(numColors);

  if (info.photometric == PHOTOMETRIC_PALETTE) {
    uint16_t* pr = nullptr;
    uint16_t* pg = nullptr;
    uint16_t* pb = nullptr;
    tiffGetField(tif.handle(), TIFFTAG_COLORMAP, &pr, &pg, &pb);
    if (!pr || !pg || !pb) {
      return {};
    }
    if (info.hostBigEndian != info.fileBigEndian) {
      TIFFSwabArrayOfShort(pr, numColors);
      TIFFSwabArrayOfShort(pg, numColors);
      TIFFSwabArrayOfShort(pb, numColors);
    }
    const double f = 255.0 / 65535.0;
    for (int i = 0; i < numColors; ++i) {
      const auto r = static_cast<uint32_t>(std::lround(pr[i] * f));
      const auto g = static_cast<uint32_t>(std::lround(pg[i] * f));
      const auto b = static_cast<uint32_t>(std::lround(pb[i] * f));
      image.setColor(i, kAlphaMask | (r << kRedShift) | (g << kGreenShift) | b);
    }
  } else if (info.photometric == PHOTOMETRIC_MINISBLACK) {
    const double f = 255.0 / (numColors - 1);
    for (int i = 0; i < numColors; ++i) {
      const auto gray = static_cast<int>(std::lround(i * f));
      image.setColor(i, qRgb(gray, gray, gray));
    }
  } else if (info.photometric == PHOTOMETRIC_MINISWHITE) {
    const double f = 255.0 / (numColors - 1);
    int c = numColors - 1;
    for (int i = 0; i < numColors; ++i, --c) {
      const auto gray = static_cast<int>(std::lround(c * f));
      image.setColor(i, qRgb(gray, gray, gray));
    }
  } else {
    return {};
  }

  if ((info.bitsPerSample == 1) || (info.bitsPerSample == kMaxIndexedBitsPerSample)) {
    readLines(tif, image);
  } else {
    readAndUnpackLines(tif, info, image);
  }
  return image;
}  // TiffReader::extractBinaryOrIndexed8Image

void TiffReader::readLines(const TiffHandle& tif, QImage& image) {
  const int height = image.height();
  for (int y = 0; y < height; ++y) {
    TIFFReadScanline(tif.handle(), image.scanLine(y), y);
  }
}

void TiffReader::readAndUnpackLines(const TiffHandle& tif, const TiffInfo& info, QImage& image) {
  TiffBuffer<uint8_t> buf(TIFFScanlineSize(tif.handle()));

  const int width = image.width();
  const int height = image.height();
  const unsigned bitsPerSample = info.bitsPerSample;
  const unsigned dstMask = (1U << bitsPerSample) - 1U;

  for (int y = 0; y < height; ++y) {
    TIFFReadScanline(tif.handle(), buf.data(), y);

    unsigned accum = 0;
    unsigned bitsInAccum = 0;

    const uint8_t* src = buf.data();
    auto* dst = image.scanLine(y);

    for (int i = width; i > 0; --i, ++dst) {
      while (bitsInAccum < bitsPerSample) {
        accum <<= kByteShift;
        accum |= *src;
        bitsInAccum += kByteShift;
        ++src;
      }
      bitsInAccum -= bitsPerSample;
      *dst = static_cast<uint8_t>((accum >> bitsInAccum) & dstMask);
    }
  }
}
