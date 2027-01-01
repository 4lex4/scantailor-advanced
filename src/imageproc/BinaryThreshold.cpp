// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "BinaryThreshold.h"

#include <QImage>
#include <QSize>

#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#ifdef DEBUG
#include <iostream>
#endif

#include "GrayImage.h"
#include "Grayscale.h"
#include "Morphology.h"

namespace imageproc {
namespace {
constexpr std::size_t kGrayLevels = 256;
constexpr int kMaxGray = 255;
constexpr int kDefaultThreshold = 128;
constexpr double kPeakDropFactor = 0.66;
constexpr double kPeakWeight = 0.75;
constexpr double kHalf = 0.5;
}  // namespace

BinaryThreshold BinaryThreshold::otsuThreshold(const QImage& image) {
  return otsuThreshold(GrayscaleHistogram(image));
}

BinaryThreshold BinaryThreshold::otsuThreshold(const GrayscaleHistogram& pixelsByColor) {
  std::array<std::int32_t, kGrayLevels> pixels_by_threshold{};
  std::array<std::int64_t, kGrayLevels> moment_by_threshold{};

  // Note that although BinaryThreshold is defined in such a way
  // that everything below the threshold is considered black,
  // this algorithm assumes that everything below *or equal* to
  // the threshold is considered black.
  // That is, pixels_by_threshold[10] holds the number of pixels
  // in the image that have a gray_level <= 10

  pixels_by_threshold[0] = pixelsByColor[0];
  moment_by_threshold[0] = 0;
  for (std::size_t i = 1; i < kGrayLevels; ++i) {
    pixels_by_threshold[i] = pixels_by_threshold[i - 1] + pixelsByColor[static_cast<int>(i)];
    moment_by_threshold[i]
        = moment_by_threshold[i - 1] + static_cast<std::int64_t>(pixelsByColor[static_cast<int>(i)]) * static_cast<std::int64_t>(i);
  }

  const int totalPixels = pixels_by_threshold[kMaxGray];
  const std::int64_t totalMoment = moment_by_threshold[kMaxGray];
  double maxVariance = 0.0;
  int firstBestThreshold = -1;
  int lastBestThreshold = -1;
  for (std::size_t i = 0; i < kGrayLevels; ++i) {
    const int pixelsBelow = pixels_by_threshold[i];
    const int pixelsAbove = totalPixels - pixelsBelow;
    if ((pixelsBelow > 0) && (pixelsAbove > 0)) {  // prevent division by zero
      const std::int64_t momentBelow = moment_by_threshold[i];
      const std::int64_t momentAbove = totalMoment - momentBelow;
      const double meanBelow = static_cast<double>(momentBelow) / pixelsBelow;
      const double meanAbove = static_cast<double>(momentAbove) / pixelsAbove;
      const double meanDiff = meanBelow - meanAbove;
      const double variance = meanDiff * meanDiff * pixelsBelow * pixelsAbove;
      if (variance > maxVariance) {
        maxVariance = variance;
        firstBestThreshold = static_cast<int>(i);
        lastBestThreshold = static_cast<int>(i);
      } else if (variance == maxVariance) {
        lastBestThreshold = static_cast<int>(i);
      }
    }
  }

  // Compensate the "< threshold" vs "<= threshold" difference.
  ++firstBestThreshold;
  ++lastBestThreshold;

  // The middle between the two.
  return BinaryThreshold((firstBestThreshold + lastBestThreshold) / 2);
}  // BinaryThreshold::otsuThreshold

BinaryThreshold BinaryThreshold::peakThreshold(const QImage& image) {
  return peakThreshold(GrayscaleHistogram(image));
}

BinaryThreshold BinaryThreshold::peakThreshold(const GrayscaleHistogram& pixelsByColor) {
  int ri = kMaxGray;
  int li = 0;
  int rightPeak = pixelsByColor[ri];
  int leftPeak = pixelsByColor[li];

  for (int i = kMaxGray - 1; i >= 0; --i) {
    if (pixelsByColor[i] <= rightPeak) {
      if (static_cast<double>(pixelsByColor[i]) < (static_cast<double>(rightPeak) * kPeakDropFactor)) {
        break;
      }
      continue;
    }
    if (pixelsByColor[i] > rightPeak) {
      rightPeak = pixelsByColor[i];
      ri = i;
    }
  }

  for (int i = 1; i <= kMaxGray; ++i) {
    if (pixelsByColor[i] <= leftPeak) {
      if (static_cast<double>(pixelsByColor[i]) < (static_cast<double>(leftPeak) * kPeakDropFactor)) {
        break;
      }
      continue;
    }
    if (pixelsByColor[i] > leftPeak) {
      leftPeak = pixelsByColor[i];
      li = i;
    }
  }

  const auto threshold = static_cast<int>(li + (ri - li) * kPeakWeight);

#ifdef DEBUG
  const int otsuThreshold = static_cast<int>(BinaryThreshold::otsuThreshold(pixelsByColor));
  std::cout << "li: " << li << " leftPeak: " << leftPeak << std::endl;
  std::cout << "ri: " << ri << " rightPeak: " << rightPeak << std::endl;
  std::cout << "threshold: " << threshold << std::endl;
  std::cout << "otsuThreshold: " << otsuThreshold << std::endl;
#endif
  return BinaryThreshold(threshold);
}  // BinaryThreshold::peakThreshold

BinaryThreshold BinaryThreshold::mokjiThreshold(const QImage& image,
                                                const unsigned maxEdgeWidth,
                                                const unsigned minEdgeMagnitude) {
  if (maxEdgeWidth < 1) {
    throw std::invalid_argument("mokjiThreshold: invalid maxEdgeWidth");
  }
  if (minEdgeMagnitude < 1) {
    throw std::invalid_argument("mokjiThreshold: invalid minEdgeMagnitude");
  }

  const GrayImage gray(image);

  const int dilateSize = static_cast<int>((maxEdgeWidth + 1U) * 2U - 1U);
  const GrayImage dilated(dilateGray(gray, Brick(QSize(dilateSize, dilateSize))));

  std::array<std::array<unsigned, kGrayLevels>, kGrayLevels> matrix{};

  const int w = image.width();
  const int h = image.height();
  const unsigned char* srcLine = gray.data();
  const int srcStride = gray.stride();
  const unsigned char* dilatedLine = dilated.data();
  const int dilatedStride = dilated.stride();

  srcLine += static_cast<std::ptrdiff_t>(maxEdgeWidth) * srcStride;
  dilatedLine += static_cast<std::ptrdiff_t>(maxEdgeWidth) * dilatedStride;
  const int edgeWidthInt = static_cast<int>(maxEdgeWidth);
  for (int y = edgeWidthInt; y < h - edgeWidthInt; ++y) {
    for (int x = edgeWidthInt; x < w - edgeWidthInt; ++x) {
      const unsigned pixel = srcLine[x];
      const unsigned darkestNeighbor = dilatedLine[x];
      assert(darkestNeighbor <= pixel);

      ++matrix[darkestNeighbor][pixel];
    }
    srcLine += srcStride;
    dilatedLine += dilatedStride;
  }

  unsigned nominator = 0;
  unsigned denominator = 0;
  constexpr auto kGrayLevelsU = static_cast<unsigned>(kGrayLevels);
  for (unsigned m = 0; m < kGrayLevelsU - minEdgeMagnitude; ++m) {
    for (unsigned n = m + minEdgeMagnitude; n < kGrayLevelsU; ++n) {
      assert(n >= m);

      const unsigned val = matrix[m][n];
      nominator += (m + n) * val;
      denominator += val;
    }
  }

  if (denominator == 0) {
    return BinaryThreshold(kDefaultThreshold);
  }

  const double threshold = kHalf * nominator / denominator;
  return BinaryThreshold(static_cast<int>(std::lround(threshold)));
}  // BinaryThreshold::mokjiThreshold
}  // namespace imageproc
