// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "Binarize.h"

#include <QImage>
#include <QRect>
#include <QSize>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "BinaryImage.h"
#include "BinaryThreshold.h"
#include "Grayscale.h"
#include "IntegralImage.h"

namespace imageproc {
namespace {
constexpr double kSauvolaDynamicRange{128.0};
constexpr std::uint32_t kMaxGrayLevel{255U};
constexpr unsigned int kBitsPerWordShift{5U};
constexpr unsigned int kBitsPerWordMask{31U};
}  // namespace

BinaryImage binarizeOtsu(const QImage& src) {
  return BinaryImage(src, BinaryThreshold::otsuThreshold(src));
}

BinaryImage binarizeMokji(const QImage& src, const unsigned maxEdgeWidth, const unsigned minEdgeMagnitude) {
  const BinaryThreshold threshold(BinaryThreshold::mokjiThreshold(src, maxEdgeWidth, minEdgeMagnitude));
  return BinaryImage(src, threshold);
}

BinaryImage binarizeSauvola(const QImage& src, const QSize windowSize, const double k) {
  if (windowSize.isEmpty()) {
    throw std::invalid_argument("binarizeSauvola: invalid windowSize");
  }

  if (src.isNull()) {
    return {};
  }

  const QImage gray(toGrayscale(src));
  const int w = gray.width();
  const int h = gray.height();

  IntegralImage<std::uint32_t> integralImage(w, h);
  IntegralImage<std::uint64_t> integralSqimage(w, h);

  const std::uint8_t* grayLine = gray.bits();
  const int grayBpl = gray.bytesPerLine();

  for (int y = 0; y < h; ++y, grayLine += grayBpl) {
    integralImage.beginRow();
    integralSqimage.beginRow();
    for (int x = 0; x < w; ++x) {
      const std::uint32_t pixel = grayLine[x];
      integralImage.push(pixel);
      integralSqimage.push(static_cast<std::uint64_t>(pixel) * pixel);
    }
  }

  const int windowLowerHalf = windowSize.height() / 2;
  const int windowUpperHalf = windowSize.height() - windowLowerHalf;
  const int windowLeftHalf = windowSize.width() / 2;
  const int windowRightHalf = windowSize.width() - windowLeftHalf;

  BinaryImage bwImg(w, h);
  std::uint32_t* bwLine = bwImg.data();
  const int bwWpl = bwImg.wordsPerLine();

  grayLine = gray.bits();
  for (int y = 0; y < h; ++y) {
    const int top = std::max(0, y - windowLowerHalf);
    const int bottom = std::min(h, y + windowUpperHalf);  // exclusive
    for (int x = 0; x < w; ++x) {
      const int left = std::max(0, x - windowLeftHalf);
      const int right = std::min(w, x + windowRightHalf);  // exclusive
      const int area = (bottom - top) * (right - left);
      assert(area > 0);  // because windowSize > 0 and w > 0 and h > 0
      const QRect rect(left, top, right - left, bottom - top);
      const double windowSum = integralImage.sum(rect);
      const auto windowSqsum = static_cast<double>(integralSqimage.sum(rect));

      const double rArea = 1.0 / area;
      const double mean = windowSum * rArea;
      const double sqmean = windowSqsum * rArea;

      const double variance = sqmean - mean * mean;
      const double deviation = std::sqrt(std::fabs(variance));

      const double threshold = mean * (1.0 + k * (deviation / kSauvolaDynamicRange - 1.0));

      const auto ux = static_cast<unsigned>(x);
      const std::uint32_t msb = std::uint32_t{1} << kBitsPerWordMask;
      const std::uint32_t mask = msb >> (ux & kBitsPerWordMask);
      if (static_cast<int>(grayLine[x]) < threshold) {
        // black
        bwLine[ux >> kBitsPerWordShift] |= mask;
      } else {
        // white
        bwLine[ux >> kBitsPerWordShift] &= ~mask;
      }
    }

    grayLine += grayBpl;
    bwLine += bwWpl;
  }
  return bwImg;
}  // binarizeSauvola

BinaryImage binarizeWolf(const QImage& src,
                         const QSize windowSize,
                         const unsigned char lowerBound,
                         const unsigned char upperBound,
                         const double k) {
  if (windowSize.isEmpty()) {
    throw std::invalid_argument("binarizeWolf: invalid windowSize");
  }

  if (src.isNull()) {
    return {};
  }

  const QImage gray(toGrayscale(src));
  const int w = gray.width();
  const int h = gray.height();

  IntegralImage<std::uint32_t> integralImage(w, h);
  IntegralImage<std::uint64_t> integralSqimage(w, h);

  const std::uint8_t* grayLine = gray.bits();
  const int grayBpl = gray.bytesPerLine();

  std::uint32_t minGrayLevel = kMaxGrayLevel;

  for (int y = 0; y < h; ++y, grayLine += grayBpl) {
    integralImage.beginRow();
    integralSqimage.beginRow();
    for (int x = 0; x < w; ++x) {
      const std::uint32_t pixel = grayLine[x];
      integralImage.push(pixel);
      integralSqimage.push(static_cast<std::uint64_t>(pixel) * pixel);
      minGrayLevel = std::min(minGrayLevel, pixel);
    }
  }

  const int windowLowerHalf = windowSize.height() / 2;
  const int windowUpperHalf = windowSize.height() - windowLowerHalf;
  const int windowLeftHalf = windowSize.width() / 2;
  const int windowRightHalf = windowSize.width() - windowLeftHalf;

  const auto numPixels = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
  std::vector<float> means(numPixels, 0.0F);
  std::vector<float> deviations(numPixels, 0.0F);

  double maxDeviation = 0;

  for (int y = 0; y < h; ++y) {
    const int top = std::max(0, y - windowLowerHalf);
    const int bottom = std::min(h, y + windowUpperHalf);  // exclusive
    for (int x = 0; x < w; ++x) {
      const int left = std::max(0, x - windowLeftHalf);
      const int right = std::min(w, x + windowRightHalf);  // exclusive
      const int area = (bottom - top) * (right - left);
      assert(area > 0);  // because windowSize > 0 and w > 0 and h > 0
      const QRect rect(left, top, right - left, bottom - top);
      const double windowSum = integralImage.sum(rect);
      const auto windowSqsum = static_cast<double>(integralSqimage.sum(rect));

      const double rArea = 1.0 / area;
      const double mean = windowSum * rArea;
      const double sqmean = windowSqsum * rArea;

      const double variance = sqmean - mean * mean;
      const double deviation = std::sqrt(std::fabs(variance));
      maxDeviation = std::max(maxDeviation, deviation);
      const auto idx = static_cast<std::size_t>(w) * static_cast<std::size_t>(y) + static_cast<std::size_t>(x);
      means[idx] = static_cast<float>(mean);
      deviations[idx] = static_cast<float>(deviation);
    }
  }

  // TODO: integral images can be disposed at this point.

  BinaryImage bwImg(w, h);
  std::uint32_t* bwLine = bwImg.data();
  const int bwWpl = bwImg.wordsPerLine();

  grayLine = gray.bits();
  for (int y = 0; y < h; ++y, grayLine += grayBpl, bwLine += bwWpl) {
    for (int x = 0; x < w; ++x) {
      const auto idx = static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x);
      const float mean = means[idx];
      const float deviation = deviations[idx];
      const double a = 1.0 - deviation / maxDeviation;
      const double threshold = mean - k * a * (mean - minGrayLevel);

      const auto ux = static_cast<unsigned>(x);
      const std::uint32_t msb = std::uint32_t{1} << kBitsPerWordMask;
      const std::uint32_t mask = msb >> (ux & kBitsPerWordMask);
      if ((grayLine[x] < lowerBound) || ((grayLine[x] <= upperBound) && (static_cast<int>(grayLine[x]) < threshold))) {
        // black
        bwLine[ux >> kBitsPerWordShift] |= mask;
      } else {
        // white
        bwLine[ux >> kBitsPerWordShift] &= ~mask;
      }
    }
  }
  return bwImg;
}  // binarizeWolf

BinaryImage peakThreshold(const QImage& image) {
  return BinaryImage(image, BinaryThreshold::peakThreshold(image));
}
}  // namespace imageproc
