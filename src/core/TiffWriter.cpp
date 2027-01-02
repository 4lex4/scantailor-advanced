// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "TiffWriter.h"

#include <Constants.h>
#include <Grayscale.h>
#include <imageproc/ImageBits.h>
#include <tiff.h>
#include <tiffio.h>

#include <QDebug>
#include <QImage>
#include <QList>
#include <QRgb>
#include <QtCore/QFile>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

#include "ApplicationSettings.h"
#include "Dpm.h"

namespace {
constexpr double kMetersToCm{0.01};
constexpr double kDpiRoundTolerance{0.02};
constexpr uint16_t kBitsPerByte{8};
constexpr uint32_t kOpaqueWhite{0xffffffffU};
constexpr uint32_t kOpaqueBlack{0xff000000U};
constexpr int kTiffColorMax{0xFFFF};
constexpr int kColorRoundBias{128};
constexpr int kMaxByteValue{255};
constexpr unsigned kAlphaShift{24U};
constexpr unsigned kRedShift{16U};
constexpr unsigned kGreenShift{8U};

template <typename... Args>
int tiffSetField(TIFF* handle, uint32_t tag, Args&&... args) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
  return TIFFSetField(handle, tag, std::forward<Args>(args)...);
}

tsize_t deviceRead([[maybe_unused]] thandle_t context, [[maybe_unused]] tdata_t data, [[maybe_unused]] tsize_t size) {
  // Not implemented.
  return 0;
}

tsize_t deviceWrite(thandle_t context, tdata_t data, tsize_t size) {
  auto* dev = static_cast<QIODevice*>(context);
  return static_cast<tsize_t>(dev->write(static_cast<char*>(data), size));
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
}  // namespace

/**
 * m_reverseBitsLUT[byte] gives the same byte, but with bit order reversed.
 */
const std::array<uint8_t, 256> TiffWriter::m_reverseBitsLUT
    = {0x00, 0x80, 0x40, 0xc0, 0x20, 0xa0, 0x60, 0xe0, 0x10, 0x90, 0x50, 0xd0, 0x30, 0xb0, 0x70, 0xf0, 0x08, 0x88, 0x48,
       0xc8, 0x28, 0xa8, 0x68, 0xe8, 0x18, 0x98, 0x58, 0xd8, 0x38, 0xb8, 0x78, 0xf8, 0x04, 0x84, 0x44, 0xc4, 0x24, 0xa4,
       0x64, 0xe4, 0x14, 0x94, 0x54, 0xd4, 0x34, 0xb4, 0x74, 0xf4, 0x0c, 0x8c, 0x4c, 0xcc, 0x2c, 0xac, 0x6c, 0xec, 0x1c,
       0x9c, 0x5c, 0xdc, 0x3c, 0xbc, 0x7c, 0xfc, 0x02, 0x82, 0x42, 0xc2, 0x22, 0xa2, 0x62, 0xe2, 0x12, 0x92, 0x52, 0xd2,
       0x32, 0xb2, 0x72, 0xf2, 0x0a, 0x8a, 0x4a, 0xca, 0x2a, 0xaa, 0x6a, 0xea, 0x1a, 0x9a, 0x5a, 0xda, 0x3a, 0xba, 0x7a,
       0xfa, 0x06, 0x86, 0x46, 0xc6, 0x26, 0xa6, 0x66, 0xe6, 0x16, 0x96, 0x56, 0xd6, 0x36, 0xb6, 0x76, 0xf6, 0x0e, 0x8e,
       0x4e, 0xce, 0x2e, 0xae, 0x6e, 0xee, 0x1e, 0x9e, 0x5e, 0xde, 0x3e, 0xbe, 0x7e, 0xfe, 0x01, 0x81, 0x41, 0xc1, 0x21,
       0xa1, 0x61, 0xe1, 0x11, 0x91, 0x51, 0xd1, 0x31, 0xb1, 0x71, 0xf1, 0x09, 0x89, 0x49, 0xc9, 0x29, 0xa9, 0x69, 0xe9,
       0x19, 0x99, 0x59, 0xd9, 0x39, 0xb9, 0x79, 0xf9, 0x05, 0x85, 0x45, 0xc5, 0x25, 0xa5, 0x65, 0xe5, 0x15, 0x95, 0x55,
       0xd5, 0x35, 0xb5, 0x75, 0xf5, 0x0d, 0x8d, 0x4d, 0xcd, 0x2d, 0xad, 0x6d, 0xed, 0x1d, 0x9d, 0x5d, 0xdd, 0x3d, 0xbd,
       0x7d, 0xfd, 0x03, 0x83, 0x43, 0xc3, 0x23, 0xa3, 0x63, 0xe3, 0x13, 0x93, 0x53, 0xd3, 0x33, 0xb3, 0x73, 0xf3, 0x0b,
       0x8b, 0x4b, 0xcb, 0x2b, 0xab, 0x6b, 0xeb, 0x1b, 0x9b, 0x5b, 0xdb, 0x3b, 0xbb, 0x7b, 0xfb, 0x07, 0x87, 0x47, 0xc7,
       0x27, 0xa7, 0x67, 0xe7, 0x17, 0x97, 0x57, 0xd7, 0x37, 0xb7, 0x77, 0xf7, 0x0f, 0x8f, 0x4f, 0xcf, 0x2f, 0xaf, 0x6f,
       0xef, 0x1f, 0x9f, 0x5f, 0xdf, 0x3f, 0xbf, 0x7f, 0xff};


class TiffWriter::TiffHandle {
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


bool TiffWriter::writeImage(const QString& filePath, const QImage& image) {
  if (image.isNull()) {
    return false;
  }

  QFile file(filePath);
  if (!file.open(QFile::WriteOnly)) {
    return false;
  }

  if (!writeImage(file, image)) {
    file.remove();
    return false;
  }
  return true;
}

bool TiffWriter::writeImage(QIODevice& device, const QImage& image) {
  if (image.isNull()) {
    return false;
  }
  if (!device.isWritable()) {
    return false;
  }
  if (device.isSequential()) {
    // libtiff needs to be able to seek.
    return false;
  }

  const TiffHandle tif(TIFFClientOpen(
      // Libtiff seems to be buggy with L or H flags,
      // so we use B.
      "file", "wBm", &device, &deviceRead, &deviceWrite, &deviceSeek, &deviceClose, &deviceSize, &deviceMap,
      &deviceUnmap));
  if (!tif.handle()) {
    return false;
  }

  tiffSetField(tif.handle(), TIFFTAG_IMAGEWIDTH, static_cast<uint32_t>(image.width()));
  tiffSetField(tif.handle(), TIFFTAG_IMAGELENGTH, static_cast<uint32_t>(image.height()));
  tiffSetField(tif.handle(), TIFFTAG_SAMPLEFORMAT, SAMPLEFORMAT_UINT);
  tiffSetField(tif.handle(), TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG);
  setDpm(tif, Dpm(image));

  switch (image.format()) {
    case QImage::Format_Mono:
    case QImage::Format_MonoLSB:
    case QImage::Format_Indexed8:
      return writeBitonalOrIndexed8Image(tif, image);
    default:;
  }
  if (image.hasAlphaChannel()) {
    return writeARGB32Image(tif, image.convertToFormat(QImage::Format_ARGB32));
  } else {
    return writeRGB32Image(tif, image.convertToFormat(QImage::Format_RGB32));
  }
}  // TiffWriter::writeImage

/**
 * Set the physical resolution, if it's defined.
 */
void TiffWriter::setDpm(const TiffHandle& tif, const Dpm& dpm) {
  using namespace constants;

  if (dpm.isNull()) {
    return;
  }

  auto xres = static_cast<float>(kMetersToCm * dpm.horizontal());  // cm
  auto yres = static_cast<float>(kMetersToCm * dpm.vertical());    // cm
  uint16_t unit = RESUNIT_CENTIMETER;

  // If we have a round (or almost round) DPI, then
  // write it as DPI rather than dots per cm.
  const double xdpi = dpm.horizontal() * DPM2DPI;
  const double ydpi = dpm.vertical() * DPM2DPI;
  const double roundedXdpi = std::floor(xdpi + 0.5);
  const double roundedYdpi = std::floor(ydpi + 0.5);
  if ((std::fabs(xdpi - roundedXdpi) < kDpiRoundTolerance) && (std::fabs(ydpi - roundedYdpi) < kDpiRoundTolerance)) {
    xres = static_cast<float>(roundedXdpi);
    yres = static_cast<float>(roundedYdpi);
    unit = RESUNIT_INCH;
  }

  tiffSetField(tif.handle(), TIFFTAG_XRESOLUTION, xres);
  tiffSetField(tif.handle(), TIFFTAG_YRESOLUTION, yres);
  tiffSetField(tif.handle(), TIFFTAG_RESOLUTIONUNIT, unit);
}

bool TiffWriter::writeBitonalOrIndexed8Image(const TiffHandle& tif, const QImage& image) {
  tiffSetField(tif.handle(), TIFFTAG_SAMPLESPERPIXEL, static_cast<uint16_t>(1));

  uint16_t bitsPerSample = kBitsPerByte;
  uint16_t photometric = PHOTOMETRIC_PALETTE;
  if (image.isGrayscale()) {
    photometric = PHOTOMETRIC_MINISBLACK;
  }

  switch (image.format()) {
    case QImage::Format_Mono:
    case QImage::Format_MonoLSB:
      bitsPerSample = 1;
      if (image.colorCount() < 2) {
        photometric = PHOTOMETRIC_MINISWHITE;
      } else {
        // Some programs don't understand
        // palettized binary images, so don't
        // use a palette for black and white images.
        const uint32_t c0 = image.color(0);
        const uint32_t c1 = image.color(1);
        if ((c0 == kOpaqueWhite) && (c1 == kOpaqueBlack)) {
          photometric = PHOTOMETRIC_MINISWHITE;
        } else if ((c0 == kOpaqueBlack) && (c1 == kOpaqueWhite)) {
          photometric = PHOTOMETRIC_MINISBLACK;
        }
      }
      break;
    default:;
  }

  if (image.format() == QImage::Format_Indexed8) {
    tiffSetField(tif.handle(), TIFFTAG_COMPRESSION,
                 static_cast<uint16_t>(ApplicationSettings::getInstance().getTiffColorCompression()));
  } else {
    tiffSetField(tif.handle(), TIFFTAG_COMPRESSION,
                 static_cast<uint16_t>(ApplicationSettings::getInstance().getTiffBwCompression()));
  }

  tiffSetField(tif.handle(), TIFFTAG_BITSPERSAMPLE, bitsPerSample);
  tiffSetField(tif.handle(), TIFFTAG_PHOTOMETRIC, photometric);

  if (photometric == PHOTOMETRIC_PALETTE) {
    const int numColors = static_cast<int>(1U << bitsPerSample);
    QList<QRgb> colorTable(image.colorTable());
    if (colorTable.size() > numColors) {
      colorTable.resize(numColors);
    }
    std::vector<uint16_t> pr(numColors, 0);
    std::vector<uint16_t> pg(numColors, 0);
    std::vector<uint16_t> pb(numColors, 0);
    for (int i = 0; i < colorTable.size(); ++i) {
      const QRgb rgb = colorTable[i];
      pr[i] = static_cast<unsigned short>((kTiffColorMax * qRed(rgb) + kColorRoundBias) / kMaxByteValue);
      pg[i] = static_cast<unsigned short>((kTiffColorMax * qGreen(rgb) + kColorRoundBias) / kMaxByteValue);
      pb[i] = static_cast<unsigned short>((kTiffColorMax * qBlue(rgb) + kColorRoundBias) / kMaxByteValue);
    }
    tiffSetField(tif.handle(), TIFFTAG_COLORMAP, pr.data(), pg.data(), pb.data());
  }

  if (image.format() == QImage::Format_Indexed8) {
    return write8bitLines(tif, image);
  } else {
    if (image.format() == QImage::Format_MonoLSB) {
      return writeBinaryLinesReversed(tif, image);
    } else {
      return writeBinaryLinesAsIs(tif, image);
    }
  }
}  // TiffWriter::writeBitonalOrIndexed8Image

bool TiffWriter::writeRGB32Image(const TiffHandle& tif, const QImage& image) {
  assert(image.format() == QImage::Format_RGB32);

  tiffSetField(tif.handle(), TIFFTAG_SAMPLESPERPIXEL, static_cast<uint16_t>(3));
  tiffSetField(tif.handle(), TIFFTAG_COMPRESSION,
               static_cast<uint16_t>(ApplicationSettings::getInstance().getTiffColorCompression()));
  tiffSetField(tif.handle(), TIFFTAG_BITSPERSAMPLE, kBitsPerByte);
  tiffSetField(tif.handle(), TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_RGB);

  const int width = image.width();
  const int height = image.height();

  std::vector<uint8_t> tmpLine(static_cast<std::size_t>(width) * 3);
  const auto* srcPixels = imageproc::pixelData<uint32_t>(image);
  const int srcStride = image.bytesPerLine() / static_cast<int>(sizeof(uint32_t));

  // Libtiff expects "RR GG BB" sequences regardless of CPU byte order.

  for (int y = 0; y < height; ++y) {
    const uint32_t* pSrc = srcPixels + (static_cast<std::ptrdiff_t>(y) * srcStride);
    uint8_t* pDst = tmpLine.data();
    for (int x = 0; x < width; ++x) {
      const uint32_t ARGB = *pSrc;
      pDst[0] = static_cast<uint8_t>(ARGB >> kRedShift);
      pDst[1] = static_cast<uint8_t>(ARGB >> kGreenShift);
      pDst[2] = static_cast<uint8_t>(ARGB);
      ++pSrc;
      pDst += 3;
    }
    if (TIFFWriteScanline(tif.handle(), tmpLine.data(), y) == -1) {
      return false;
    }
  }
  return true;
}  // TiffWriter::writeRGB32Image

bool TiffWriter::writeARGB32Image(const TiffHandle& tif, const QImage& image) {
  assert(image.format() == QImage::Format_ARGB32);

  tiffSetField(tif.handle(), TIFFTAG_SAMPLESPERPIXEL, static_cast<uint16_t>(4));
  tiffSetField(tif.handle(), TIFFTAG_COMPRESSION,
               static_cast<uint16_t>(ApplicationSettings::getInstance().getTiffColorCompression()));
  tiffSetField(tif.handle(), TIFFTAG_BITSPERSAMPLE, kBitsPerByte);
  tiffSetField(tif.handle(), TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_RGB);

  const int width = image.width();
  const int height = image.height();

  std::vector<uint8_t> tmpLine(static_cast<std::size_t>(width) * 4);
  const auto* srcPixels = imageproc::pixelData<uint32_t>(image);
  const int srcStride = image.bytesPerLine() / static_cast<int>(sizeof(uint32_t));

  // Libtiff expects "RR GG BB AA" sequences regardless of CPU byte order.

  for (int y = 0; y < height; ++y) {
    const uint32_t* pSrc = srcPixels + (static_cast<std::ptrdiff_t>(y) * srcStride);
    uint8_t* pDst = tmpLine.data();
    for (int x = 0; x < width; ++x) {
      const uint32_t ARGB = *pSrc;
      pDst[0] = static_cast<uint8_t>(ARGB >> kRedShift);
      pDst[1] = static_cast<uint8_t>(ARGB >> kGreenShift);
      pDst[2] = static_cast<uint8_t>(ARGB);
      pDst[3] = static_cast<uint8_t>(ARGB >> kAlphaShift);
      ++pSrc;
      pDst += 4;
    }
    if (TIFFWriteScanline(tif.handle(), tmpLine.data(), y) == -1) {
      return false;
    }
  }
  return true;
}  // TiffWriter::writeARGB32Image

bool TiffWriter::write8bitLines(const TiffHandle& tif, const QImage& image) {
  const int width = image.width();
  const int height = image.height();

  // TIFFWriteScanline() can actually modify the data you pass it,
  // so we have to use a temporary buffer even when no coversion
  // is required.
  std::vector<uint8_t> tmpLine(width, 0);

  for (int y = 0; y < height; ++y) {
    const uint8_t* srcLine = image.scanLine(y);
    std::memcpy(tmpLine.data(), srcLine, tmpLine.size());
    if (TIFFWriteScanline(tif.handle(), tmpLine.data(), y) == -1) {
      return false;
    }
  }
  return true;
}

bool TiffWriter::writeBinaryLinesAsIs(const TiffHandle& tif, const QImage& image) {
  const int width = image.width();
  const int height = image.height();
  // TIFFWriteScanline() can actually modify the data you pass it,
  // so we have to use a temporary buffer even when no coversion
  // is required.
  const int bpl = (width + 7) / 8;
  std::vector<uint8_t> tmpLine(bpl, 0);

  for (int y = 0; y < height; ++y) {
    const uint8_t* srcLine = image.scanLine(y);
    std::memcpy(tmpLine.data(), srcLine, bpl);
    if (TIFFWriteScanline(tif.handle(), tmpLine.data(), y) == -1) {
      return false;
    }
  }
  return true;
}

bool TiffWriter::writeBinaryLinesReversed(const TiffHandle& tif, const QImage& image) {
  const int width = image.width();
  const int height = image.height();

  const int bpl = (width + 7) / 8;
  std::vector<uint8_t> tmpLine(bpl, 0);

  for (int y = 0; y < height; ++y) {
    const uint8_t* srcLine = image.scanLine(y);
    for (int i = 0; i < bpl; ++i) {
      tmpLine[i] = m_reverseBitsLUT[srcLine[i]];
    }
    if (TIFFWriteScanline(tif.handle(), tmpLine.data(), y) == -1) {
      return false;
    }
  }
  return true;
}
