// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "BackgroundColorCalculator.h"

#include <QColor>
#include <QImage>
#include <QPolygonF>
#include <QRectF>
#include <Qt>

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

#include "BWColor.h"
#include "BinaryImage.h"
#include "BinaryThreshold.h"
#include "Grayscale.h"
#include "ImageBits.h"
#include "PolygonRasterizer.h"
#include "RasterOp.h"


namespace imageproc {
namespace {
constexpr std::size_t kHistogramSize = BackgroundColorCalculator::kHistogramSize;
constexpr unsigned kRedShift = 16U;
constexpr unsigned kGreenShift = 8U;
constexpr std::uint32_t kChannelMask = 0xFFU;
constexpr unsigned kWordShift = 5U;
constexpr unsigned kWordMask = 31U;
constexpr unsigned kMsbShift = 31U;
constexpr int kWindowSize = 10;

class RgbHistogram {
 public:
  explicit RgbHistogram(const QImage& img);

  RgbHistogram(const QImage& img, const BinaryImage& mask);

  [[nodiscard]] const std::array<int, kHistogramSize>& redChannel() const { return m_red; }

  [[nodiscard]] const std::array<int, kHistogramSize>& greenChannel() const { return m_green; }

  [[nodiscard]] const std::array<int, kHistogramSize>& blueChannel() const { return m_blue; }

 private:
  void fromRgbImage(const QImage& img);

  void fromRgbImage(const QImage& img, const BinaryImage& mask);

  std::array<int, kHistogramSize> m_red{};
  std::array<int, kHistogramSize> m_green{};
  std::array<int, kHistogramSize> m_blue{};
};

RgbHistogram::RgbHistogram(const QImage& img) {
  if (img.isNull()) {
    return;
  }
  if (!((img.format() == QImage::Format_RGB32) || (img.format() == QImage::Format_ARGB32))) {
    throw std::invalid_argument("RgbHistogram: wrong image format");
  }

  fromRgbImage(img);
}

RgbHistogram::RgbHistogram(const QImage& img, const BinaryImage& mask) {
  if (img.isNull()) {
    return;
  }
  if (!((img.format() == QImage::Format_RGB32) || (img.format() == QImage::Format_ARGB32))) {
    throw std::invalid_argument("RgbHistogram: wrong image format");
  }
  if (img.size() != mask.size()) {
    throw std::invalid_argument("RgbHistogram: img and mask have different sizes");
  }

  fromRgbImage(img, mask);
}

void RgbHistogram::fromRgbImage(const QImage& img) {
  const auto* imgLine = pixelData<std::uint32_t>(img);
  const int imgStride = img.bytesPerLine() / static_cast<int>(sizeof(std::uint32_t));

  const int width = img.width();
  const int height = img.height();

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      ++m_red[(imgLine[x] >> kRedShift) & kChannelMask];
      ++m_green[(imgLine[x] >> kGreenShift) & kChannelMask];
      ++m_blue[imgLine[x] & kChannelMask];
    }
    imgLine += imgStride;
  }
}

void RgbHistogram::fromRgbImage(const QImage& img, const BinaryImage& mask) {
  const auto* imgLine = pixelData<std::uint32_t>(img);
  const int imgStride = img.bytesPerLine() / static_cast<int>(sizeof(std::uint32_t));
  const std::uint32_t* maskLine = mask.data();
  const int maskStride = mask.wordsPerLine();

  const int width = img.width();
  const int height = img.height();
  const std::uint32_t msb = std::uint32_t{1} << kMsbShift;

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const auto ux = static_cast<unsigned>(x);
      if ((maskLine[ux >> kWordShift] & (msb >> (ux & kWordMask))) != 0U) {
        ++m_red[(imgLine[x] >> kRedShift) & kChannelMask];
        ++m_green[(imgLine[x] >> kGreenShift) & kChannelMask];
        ++m_blue[imgLine[x] & kChannelMask];
      }
    }
    imgLine += imgStride;
    maskLine += maskStride;
  }
}

std::array<int, kHistogramSize> grayHistToArray(const GrayscaleHistogram& hist) {
  std::array<int, kHistogramSize> rawHist{};
  for (std::size_t i = 0; i < kHistogramSize; ++i) {
    rawHist[i] = hist[static_cast<int>(i)];
  }
  return rawHist;
}

void checkImageIsValid(const QImage& img) {
  if (!((img.format() == QImage::Format_RGB32) || (img.format() == QImage::Format_ARGB32)
        || ((img.format() == QImage::Format_Indexed8) && img.isGrayscale()))) {
    throw std::invalid_argument("BackgroundColorCalculator: wrong image format");
  }
  if (img.isNull()) {
    throw std::invalid_argument("BackgroundColorCalculator: image is null.");
  }
}
}  // namespace

uint8_t BackgroundColorCalculator::calcDominantLevel(const std::array<int, kHistogramSize>& hist) {
  std::array<int, kHistogramSize> integral_hist{};
  integral_hist[0] = hist[0];
  for (std::size_t i = 1; i < kHistogramSize; ++i) {
    integral_hist[i] = hist[i] + integral_hist[i - 1];
  }

  const int numColors = static_cast<int>(kHistogramSize);

  int bestPos = 0;
  int bestSum = integral_hist[kWindowSize - 1];
  for (int i = 1; i <= numColors - kWindowSize; ++i) {
    const int sum = integral_hist[i + kWindowSize - 1] - integral_hist[i - 1];
    if (sum > bestSum) {
      bestSum = sum;
      bestPos = i;
    }
  }

  int halfSum = 0;
  for (int i = bestPos; i < bestPos + kWindowSize; ++i) {
    halfSum += hist[i];
    if (halfSum >= bestSum / 2) {
      return static_cast<uint8_t>(i);
    }
  }

  assert(!"Unreachable");
  return 0;
}  // BackgroundColorCalculator::calcDominantLevel

QColor BackgroundColorCalculator::calcDominantBackgroundColor(const QImage& img) {
  checkImageIsValid(img);

  BinaryImage backgroundMask(img, BinaryThreshold::otsuThreshold(img));
  backgroundMask.invert();
  return calcDominantColor(img, backgroundMask);
}

QColor BackgroundColorCalculator::calcDominantBackgroundColor(const QImage& img, const BinaryImage& mask) {
  checkImageIsValid(img);
  if (img.size() != mask.size()) {
    throw std::invalid_argument("BackgroundColorCalculator: img and mask have different sizes");
  }

  BinaryImage backgroundMask(img, BinaryThreshold::otsuThreshold(GrayscaleHistogram(img, mask)));
  backgroundMask.invert();
  rasterOp<RopAnd<RopSrc, RopDst>>(backgroundMask, mask);
  return calcDominantColor(img, backgroundMask);
}

QColor BackgroundColorCalculator::calcDominantBackgroundColor(const QImage& img, const QPolygonF& cropArea) {
  checkImageIsValid(img);
  if (cropArea.intersected(QRectF(img.rect())).isEmpty()) {
    throw std::invalid_argument("BackgroundColorCalculator: the cropping area is wrong.");
  }

  BinaryImage mask(img.size(), BWColor::BLACK);
  PolygonRasterizer::fillExcept(mask, BWColor::WHITE, cropArea, Qt::WindingFill);
  return calcDominantBackgroundColor(img, mask);
}

QColor BackgroundColorCalculator::calcDominantColor(const QImage& img, const BinaryImage& backgroundMask) {
  if ((img.format() == QImage::Format_Indexed8) && img.isGrayscale()) {
    const GrayscaleHistogram hist(img, backgroundMask);
    const auto rawHist = grayHistToArray(hist);
    const uint8_t dominantGray = calcDominantLevel(rawHist);
    return {dominantGray, dominantGray, dominantGray};
  } else {
    const RgbHistogram hist(img, backgroundMask);
    const uint8_t dominantRed = calcDominantLevel(hist.redChannel());
    const uint8_t dominantGreen = calcDominantLevel(hist.greenChannel());
    const uint8_t dominantBlue = calcDominantLevel(hist.blueChannel());
    return {dominantRed, dominantGreen, dominantBlue};
  }
}
}  // namespace imageproc
