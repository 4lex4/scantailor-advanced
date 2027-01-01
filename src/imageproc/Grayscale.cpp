// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "Grayscale.h"

#include <QImage>
#include <QList>
#include <QRgb>
#include <QSize>
#include <QtNumeric>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include <stdexcept>

#include "BinaryImage.h"
#include "BitOps.h"
#include "GrayImage.h"
#include "ImageBits.h"

namespace imageproc {
namespace {
constexpr int kGrayLevels = 256;
constexpr int kMaxGray = 255;
constexpr std::uint8_t kMaxGrayByte = 0xFFU;
constexpr int kBitsPerByte = 8;
constexpr unsigned kByteShift = 3U;
constexpr unsigned kWordShift = 5U;
constexpr unsigned kWordMask = 31U;
constexpr unsigned kMsbShift = 31U;
constexpr QRgb kWhiteRgb = 0xFFFFFFFFU;
constexpr QRgb kBlackRgb = 0xFF000000U;

QImage monoMsbToGrayscale(const QImage& src) {
  const int width = src.width();
  const int height = src.height();

  QImage dst(width, height, QImage::Format_Indexed8);
  dst.setColorTable(createGrayscalePalette());
  if ((width > 0) && (height > 0) && dst.isNull()) {
    throw std::bad_alloc();
  }

  const std::uint8_t* srcLine = src.bits();
  std::uint8_t* dstLine = dst.bits();
  const int srcBpl = src.bytesPerLine();
  const int dstBpl = dst.bytesPerLine();

  std::array<std::uint8_t, 2> bin2gray = {0, kMaxGrayByte};
  if (src.colorCount() >= 2) {
    if (qGray(src.color(0)) > qGray(src.color(1))) {
      // if color 0 is lighter than color 1
      bin2gray[0] = kMaxGrayByte;
      bin2gray[1] = 0;
    }
  }

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width;) {
      const std::uint8_t b = srcLine[x / kBitsPerByte];
      for (int i = kBitsPerByte - 1; i >= 0 && x < width; --i, ++x) {
        dstLine[x] = bin2gray[(static_cast<unsigned>(b) >> static_cast<unsigned>(i)) & 1U];
      }
    }

    srcLine += srcBpl;
    dstLine += dstBpl;
  }

  dst.setDotsPerMeterX(src.dotsPerMeterX());
  dst.setDotsPerMeterY(src.dotsPerMeterY());
  return dst;
}  // monoMsbToGrayscale

QImage monoLsbToGrayscale(const QImage& src) {
  const int width = src.width();
  const int height = src.height();

  QImage dst(width, height, QImage::Format_Indexed8);
  dst.setColorTable(createGrayscalePalette());
  if ((width > 0) && (height > 0) && dst.isNull()) {
    throw std::bad_alloc();
  }

  const std::uint8_t* srcLine = src.bits();
  std::uint8_t* dstLine = dst.bits();
  const int srcBpl = src.bytesPerLine();
  const int dstBpl = dst.bytesPerLine();

  std::array<std::uint8_t, 2> bin2gray = {0, kMaxGrayByte};
  if (src.colorCount() >= 2) {
    if (qGray(src.color(0)) > qGray(src.color(1))) {
      // if color 0 is lighter than color 1
      bin2gray[0] = kMaxGrayByte;
      bin2gray[1] = 0;
    }
  }

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width;) {
      const std::uint8_t b = srcLine[x / kBitsPerByte];
      for (int i = 0; i < kBitsPerByte && x < width; ++i, ++x) {
        dstLine[x] = bin2gray[(static_cast<unsigned>(b) >> static_cast<unsigned>(i)) & 1U];
      }
    }

    srcLine += srcBpl;
    dstLine += dstBpl;
  }

  dst.setDotsPerMeterX(src.dotsPerMeterX());
  dst.setDotsPerMeterY(src.dotsPerMeterY());
  return dst;
}  // monoLsbToGrayscale

QImage anyToGrayscale(const QImage& src) {
  const int width = src.width();
  const int height = src.height();

  QImage dst(width, height, QImage::Format_Indexed8);
  dst.setColorTable(createGrayscalePalette());
  if ((width > 0) && (height > 0) && dst.isNull()) {
    throw std::bad_alloc();
  }

  std::uint8_t* dstLine = dst.bits();
  const int dstBpl = dst.bytesPerLine();

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      dstLine[x] = static_cast<std::uint8_t>(qGray(src.pixel(x, y)));
    }
    dstLine += dstBpl;
  }

  dst.setDotsPerMeterX(src.dotsPerMeterX());
  dst.setDotsPerMeterY(src.dotsPerMeterY());
  return dst;
}
}  // namespace

QList<QRgb> createGrayscalePalette() {
  QList<QRgb> palette(kGrayLevels);
  for (int i = 0; i < kGrayLevels; ++i) {
    palette[i] = qRgb(i, i, i);
  }
  return palette;
}

QImage toGrayscale(const QImage& src) {
  if (src.isNull()) {
    return src;
  }

  switch (src.format()) {
    case QImage::Format_Mono:
      return monoMsbToGrayscale(src);
    case QImage::Format_MonoLSB:
      return monoLsbToGrayscale(src);
    case QImage::Format_Indexed8:
      if (src.isGrayscale()) {
        if (src.colorCount() == kGrayLevels) {
          return src;
        } else {
          QImage dst(src);
          dst.setColorTable(createGrayscalePalette());
          if (!src.isNull() && dst.isNull()) {
            throw std::bad_alloc();
          }
          return dst;
        }
      }
      [[fallthrough]];
    default:
      return anyToGrayscale(src);
  }
}

GrayImage stretchGrayRange(const GrayImage& src, const double blackClipFraction, const double whiteClipFraction) {
  if (src.isNull()) {
    return src;
  }

  GrayImage dst(src);

  const int width = dst.width();
  const int height = dst.height();

  const int numPixels = width * height;
  int blackClipPixels = qRound(blackClipFraction * numPixels);
  int whiteClipPixels = qRound(whiteClipFraction * numPixels);

  const GrayscaleHistogram hist(static_cast<const QImage&>(dst));

  int min = 0;
  if (blackClipFraction >= 1.0) {
    min = qRound(blackClipFraction);
  } else {
    for (; min <= kMaxGray; ++min) {
      if (blackClipPixels < hist[min]) {
        break;
      }
      blackClipPixels -= hist[min];
    }
  }

  int max = kMaxGray;
  if (whiteClipFraction >= 1.0) {
    max = qRound(whiteClipFraction);
  } else {
    for (; max >= 0; --max) {
      if (whiteClipPixels < hist[max]) {
        break;
      }
      whiteClipPixels -= hist[max];
    }
  }

  std::array<std::uint8_t, kGrayLevels> gray_mapping{};

  if (min >= max) {
    const int avg = (min + max) / 2;
    for (int i = 0; i <= avg; ++i) {
      gray_mapping[i] = 0;
    }
    for (int i = avg + 1; i < kGrayLevels; ++i) {
      gray_mapping[i] = kMaxGrayByte;
    }
  } else {
    for (int i = 0; i < kGrayLevels; ++i) {
      const int srcLevel = std::clamp(i, min, max);
      const int num = kMaxGray * (srcLevel - min);
      const int denom = max - min;
      const int dstLevel = (num + denom / 2) / denom;
      gray_mapping[i] = static_cast<std::uint8_t>(dstLevel);
    }
  }

  std::uint8_t* line = dst.data();
  const int stride = dst.stride();

  for (int y = 0; y < height; ++y, line += stride) {
    for (int x = 0; x < width; ++x) {
      line[x] = gray_mapping[line[x]];
    }
  }
  return dst;
}  // stretchGrayRange

GrayImage createFramedImage(const QSize& size, const unsigned char innerColor, const unsigned char frameColor) {
  GrayImage image(size);
  image.fill(innerColor);

  const int width = size.width();
  const int height = size.height();

  unsigned char* line = image.data();
  const int stride = image.stride();

  std::memset(line, frameColor, static_cast<std::size_t>(width));

  for (int y = 0; y < height; ++y, line += stride) {
    line[0] = frameColor;
    line[width - 1] = frameColor;
  }

  std::memset(line - stride, frameColor, static_cast<std::size_t>(width));
  return image;
}

unsigned char darkestGrayLevel(const QImage& image) {
  const QImage gray(toGrayscale(image));

  const int width = image.width();
  const int height = image.height();

  const unsigned char* line = image.bits();
  const int bpl = image.bytesPerLine();

  unsigned char darkest = kMaxGrayByte;

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      darkest = std::min(darkest, line[x]);
    }
    line += bpl;
  }
  return darkest;
}

GrayscaleHistogram::GrayscaleHistogram(const QImage& img) {
  if (img.isNull()) {
    return;
  }

  switch (img.format()) {
    case QImage::Format_Mono:
    case QImage::Format_MonoLSB:
      fromMonoImage(img);
      break;
    case QImage::Format_Indexed8:
      if (img.isGrayscale()) {
        fromGrayscaleImage(img);
        break;
      }
      [[fallthrough]];
    default:
      fromAnyImage(img);
  }
}

GrayscaleHistogram::GrayscaleHistogram(const QImage& img, const BinaryImage& mask) {
  if (img.isNull()) {
    return;
  }

  if (img.size() != mask.size()) {
    throw std::invalid_argument("GrayscaleHistogram: img and mask have different sizes");
  }

  switch (img.format()) {
    case QImage::Format_Mono:
      fromMonoMSBImage(img, mask);
      break;
    case QImage::Format_MonoLSB:
      fromMonoMSBImage(img.convertToFormat(QImage::Format_Mono), mask);
      break;
    case QImage::Format_Indexed8:
      if (img.isGrayscale()) {
        fromGrayscaleImage(img, mask);
        break;
      }
      [[fallthrough]];
    default:
      fromAnyImage(img, mask);
  }
}

void GrayscaleHistogram::fromMonoImage(const QImage& img) {
  const int w = img.width();
  const int h = img.height();
  const int bpl = img.bytesPerLine();
  const auto uw = static_cast<unsigned>(w);
  const int lastByteIdx = static_cast<int>((uw - 1U) >> kByteShift);
  const unsigned lastByteUnusedBits = ((static_cast<unsigned>(lastByteIdx + 1) << kByteShift) - uw);
  auto lastByteMask = static_cast<std::uint8_t>(~std::uint8_t{0});
  if (img.format() == QImage::Format_MonoLSB) {
    lastByteMask = static_cast<std::uint8_t>(static_cast<unsigned>(lastByteMask) >> lastByteUnusedBits);
  } else {
    lastByteMask = static_cast<std::uint8_t>(static_cast<unsigned>(lastByteMask) << lastByteUnusedBits);
  }
  const std::uint8_t* line = img.bits();

  int numBits1 = 0;
  for (int y = 0; y < h; ++y, line += bpl) {
    int i = 0;
    for (; i < lastByteIdx; ++i) {
      numBits1 += countNonZeroBits(line[i]);
    }

    // The last (possibly incomplete) byte.
    numBits1 += countNonZeroBits(static_cast<std::uint8_t>(line[i] & lastByteMask));
  }
  const int numBits0 = w * h - numBits1;

  QRgb color0 = kWhiteRgb;
  QRgb color1 = kBlackRgb;
  if (img.colorCount() >= 2) {
    color0 = img.color(0);
    color1 = img.color(1);
  }

  m_pixels[qGray(color0)] = numBits0;
  m_pixels[qGray(color1)] = numBits1;
}  // GrayscaleHistogram::fromMonoImage

void GrayscaleHistogram::fromMonoMSBImage(const QImage& img, const BinaryImage& mask) {
  const int w = img.width();
  const int h = img.height();
  const int wpl = img.bytesPerLine() / static_cast<int>(sizeof(std::uint32_t));
  const auto uw = static_cast<unsigned>(w);
  const int lastWordIdx = static_cast<int>((uw - 1U) >> kWordShift);
  const unsigned lastWordUnusedBits = ((static_cast<unsigned>(lastWordIdx + 1) << kWordShift) - uw);
  const std::uint32_t lastWordMask = ~std::uint32_t{0} << lastWordUnusedBits;
  const auto* line = pixelData<std::uint32_t>(img);
  const std::uint32_t* maskLine = mask.data();
  const int maskWpl = mask.wordsPerLine();

  int numBits0 = 0;
  int numBits1 = 0;
  for (int y = 0; y < h; ++y, line += wpl, maskLine += maskWpl) {
    int i = 0;
    for (; i < lastWordIdx; ++i) {
      const std::uint32_t maskWord = maskLine[i];
      numBits1 += countNonZeroBits(line[i] & maskWord);
      numBits0 += countNonZeroBits(~line[i] & maskWord);
    }

    // The last (possibly incomplete) word.
    const std::uint32_t maskWord = maskLine[i] & lastWordMask;
    numBits1 += countNonZeroBits(line[i] & maskWord);
    numBits0 += countNonZeroBits(~line[i] & maskWord);
  }

  QRgb color0 = kWhiteRgb;
  QRgb color1 = kBlackRgb;
  if (img.colorCount() >= 2) {
    color0 = img.color(0);
    color1 = img.color(1);
  }

  m_pixels[qGray(color0)] = numBits0;
  m_pixels[qGray(color1)] = numBits1;
}  // GrayscaleHistogram::fromMonoMSBImage

void GrayscaleHistogram::fromGrayscaleImage(const QImage& img) {
  const int w = img.width();
  const int h = img.height();
  const int bpl = img.bytesPerLine();
  const std::uint8_t* line = img.bits();

  for (int y = 0; y < h; ++y, line += bpl) {
    for (int x = 0; x < w; ++x) {
      ++m_pixels[line[x]];
    }
  }
}

void GrayscaleHistogram::fromGrayscaleImage(const QImage& img, const BinaryImage& mask) {
  const int w = img.width();
  const int h = img.height();
  const int bpl = img.bytesPerLine();
  const std::uint8_t* line = img.bits();
  const std::uint32_t* maskLine = mask.data();
  const int maskWpl = mask.wordsPerLine();
  const std::uint32_t msb = std::uint32_t{1} << kMsbShift;

  for (int y = 0; y < h; ++y, line += bpl, maskLine += maskWpl) {
    for (int x = 0; x < w; ++x) {
      const auto ux = static_cast<unsigned>(x);
      if ((maskLine[ux >> kWordShift] & (msb >> (ux & kWordMask))) != 0U) {
        ++m_pixels[line[x]];
      }
    }
  }
}

void GrayscaleHistogram::fromAnyImage(const QImage& img) {
  const int w = img.width();
  const int h = img.height();

  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      ++m_pixels[qGray(img.pixel(x, y))];
    }
  }
}

void GrayscaleHistogram::fromAnyImage(const QImage& img, const BinaryImage& mask) {
  const int w = img.width();
  const int h = img.height();
  const std::uint32_t* maskLine = mask.data();
  const int maskWpl = mask.wordsPerLine();
  const std::uint32_t msb = std::uint32_t{1} << kMsbShift;

  for (int y = 0; y < h; ++y, maskLine += maskWpl) {
    for (int x = 0; x < w; ++x) {
      const auto ux = static_cast<unsigned>(x);
      if ((maskLine[ux >> kWordShift] & (msb >> (ux & kWordMask))) != 0U) {
        ++m_pixels[qGray(img.pixel(x, y))];
      }
    }
  }
}
}  // namespace imageproc
