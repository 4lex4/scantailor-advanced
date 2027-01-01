// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ColorSegmenter.h"

#include <QImage>
#include <QRgb>
#include <QSize>
#include <Qt>
#include <QtNumeric>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <unordered_set>
#include <vector>

#include "BinaryImage.h"
#include "BinaryThreshold.h"
#include "Connectivity.h"
#include "ConnectivityMap.h"
#include "Dpi.h"
#include "GrayImage.h"
#include "ImageBits.h"
#include "ImageCombination.h"
#include "InfluenceMap.h"
#include "RasterOp.h"

namespace imageproc {
ColorSegmenter::ColorSegmenter(const Dpi& dpi,
                               const int noiseThreshold,
                               const int redThresholdAdjustment,
                               const int greenThresholdAdjustment,
                               const int blueThresholdAdjustment)
    : m_dpi(dpi),
      m_noiseThreshold(noiseThreshold),
      m_redThresholdAdjustment(redThresholdAdjustment),
      m_greenThresholdAdjustment(greenThresholdAdjustment),
      m_blueThresholdAdjustment(blueThresholdAdjustment) {}

ColorSegmenter::ColorSegmenter(const Dpi& dpi, const int noiseThreshold)
    : ColorSegmenter(dpi, noiseThreshold, 0, 0, 0) {}

namespace {
class Component {
 public:
  [[nodiscard]] uint32_t size() const { return m_size; }

  [[nodiscard]] uint32_t square() const { return m_size; }

  void increment() { ++m_size; }

 private:
  uint32_t m_size{0};
};

class BoundingBox {
 public:
  [[nodiscard]] int width() const { return m_right - m_left + 1; }

  [[nodiscard]] int height() const { return m_bottom - m_top + 1; }

  void extend(int x, int y) {
    m_top = std::min(m_top, y);
    m_left = std::min(m_left, x);
    m_bottom = std::max(m_bottom, y);
    m_right = std::max(m_right, x);
  }

 private:
  int m_top{std::numeric_limits<int>::max()};
  int m_left{std::numeric_limits<int>::max()};
  int m_bottom{std::numeric_limits<int>::min()};
  int m_right{std::numeric_limits<int>::min()};
};

class ComponentCleaner {
 public:
  explicit ComponentCleaner(const Dpi& dpi, int noiseThreshold);

  [[nodiscard]] inline bool eligibleForDelete(const Component& component, const BoundingBox& boundingBox) const;

 private:
  /**
   * Defines the minimum average width threshold.
   * When a component has lower that, it will be erased.
   */
  double m_minAverageWidthThreshold;

  /**
   * Defines the minimum square in pixels.
   * If a component has lower that, it will be erased.
   */
  uint32_t m_bigObjectThreshold;
};

ComponentCleaner::ComponentCleaner(const Dpi& dpi, const int noiseThreshold) {
  constexpr double kMinAverageWidthBase{1.5};
  const int averageDpi = (dpi.horizontal() + dpi.vertical()) / 2;
  const double dpiFactor = averageDpi / 300.0;

  m_minAverageWidthThreshold = kMinAverageWidthBase * dpiFactor;
  m_bigObjectThreshold = qRound(std::pow(noiseThreshold, std::numbers::sqrt2) * dpiFactor);
}

bool ComponentCleaner::eligibleForDelete(const Component& component, const BoundingBox& boundingBox) const {
  if (component.size() <= m_bigObjectThreshold) {
    return true;
  }

  const double squareRelation = static_cast<double>(component.square()) / (boundingBox.height() * boundingBox.width());
  const double averageWidth = std::min(boundingBox.height(), boundingBox.width()) * squareRelation;
  return (averageWidth <= m_minAverageWidthThreshold);
}

enum class RgbChannel : std::uint8_t { RED_CHANNEL, GREEN_CHANNEL, BLUE_CHANNEL };

GrayImage extractRgbChannel(const QImage& image, const RgbChannel channel) {
  if ((image.format() != QImage::Format_RGB32) && (image.format() != QImage::Format_ARGB32)) {
    throw std::invalid_argument("ColorSegmenter: wrong image format.");
  }

  GrayImage dst(image.size());
  const auto* imgLine = pixelData<uint32_t>(image);
  const int imgStride = image.bytesPerLine() / sizeof(uint32_t);
  uint8_t* dstLine = dst.data();
  const int dstStride = dst.stride();
  const int width = image.width();
  const int height = image.height();

  constexpr unsigned int kRedShift{16U};
  constexpr unsigned int kGreenShift{8U};
  constexpr uint32_t kChannelMask{0xffU};
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      switch (channel) {
        case RgbChannel::RED_CHANNEL:
          dstLine[x] = static_cast<uint8_t>((imgLine[x] >> kRedShift) & kChannelMask);
          break;
        case RgbChannel::GREEN_CHANNEL:
          dstLine[x] = static_cast<uint8_t>((imgLine[x] >> kGreenShift) & kChannelMask);
          break;
        case RgbChannel::BLUE_CHANNEL:
          dstLine[x] = static_cast<uint8_t>(imgLine[x] & kChannelMask);
          break;
      }
    }
    imgLine += imgStride;
    dstLine += dstStride;
  }
  return dst;
}

inline BinaryThreshold adjustThreshold(const BinaryThreshold threshold, const int adjustment) {
  constexpr int kMaxThreshold{255};
  return static_cast<BinaryThreshold>(std::clamp(static_cast<int>(threshold) + adjustment, 1, kMaxThreshold));
}

void reduceNoise(ConnectivityMap& segmentsMap, const Dpi& dpi, const int noiseThreshold) {
  const ComponentCleaner componentCleaner(dpi, noiseThreshold);
  std::vector<Component> components(segmentsMap.maxLabel() + 1);
  std::vector<BoundingBox> boundingBoxes(segmentsMap.maxLabel() + 1);

  const QSize size = segmentsMap.size();
  const int width = size.width();
  const int height = size.height();

  // Count the number of pixels and the bounding rect of each component.
  const uint32_t* mapLine = segmentsMap.data();
  const int mapStride = segmentsMap.stride();
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const uint32_t label = mapLine[x];
      components[label].increment();
      boundingBoxes[label].extend(x, y);
    }
    mapLine += mapStride;
  }

  // creating set of labels determining components to be removed
  std::unordered_set<uint32_t> labels;
  for (uint32_t label = 1; label <= segmentsMap.maxLabel(); ++label) {
    if (componentCleaner.eligibleForDelete(components[label], boundingBoxes[label])) {
      labels.insert(label);
    }
  }

  segmentsMap.removeComponents(labels);
}

QImage prepareToMap(const QImage& colorImage, const BinaryImage& image) {
  QImage dst = colorImage;
  applyMask(dst, image);
  return dst;
}

BinaryImage componentFromChannel(const QImage& colorImage, const RgbChannel channel, const int adjustment) {
  const GrayImage channelImage = extractRgbChannel(colorImage, channel);
  const BinaryThreshold threshold = BinaryThreshold::otsuThreshold(static_cast<const QImage&>(channelImage));
  BinaryImage component = BinaryImage(static_cast<const QImage&>(channelImage), adjustThreshold(threshold, adjustment));
  return component;
}

ConnectivityMap buildMapFromRgb(const BinaryImage& image,
                                const QImage& colorImage,
                                const Dpi& dpi,
                                const int noiseThreshold,
                                const int redThresholdAdjustment,
                                const int greenThresholdAdjustment,
                                const int blueThresholdAdjustment) {
  const QImage imageToMap = prepareToMap(colorImage, image);

  BinaryImage redComponent = componentFromChannel(imageToMap, RgbChannel::RED_CHANNEL, redThresholdAdjustment);
  BinaryImage greenComponent = componentFromChannel(imageToMap, RgbChannel::GREEN_CHANNEL, greenThresholdAdjustment);
  BinaryImage blueComponent = componentFromChannel(imageToMap, RgbChannel::BLUE_CHANNEL, blueThresholdAdjustment);

  BinaryImage yellowComponent(redComponent);
  rasterOp<RopAnd<RopSrc, RopDst>>(yellowComponent, greenComponent);
  BinaryImage magentaComponent(redComponent);
  rasterOp<RopAnd<RopSrc, RopDst>>(magentaComponent, blueComponent);
  BinaryImage cyanComponent(greenComponent);
  rasterOp<RopAnd<RopSrc, RopDst>>(cyanComponent, blueComponent);

  BinaryImage blackComponent(blueComponent);
  rasterOp<RopAnd<RopSrc, RopDst>>(blackComponent, yellowComponent);

  rasterOp<RopSubtract<RopDst, RopSrc>>(redComponent, blackComponent);
  rasterOp<RopSubtract<RopDst, RopSrc>>(greenComponent, blackComponent);
  rasterOp<RopSubtract<RopDst, RopSrc>>(blueComponent, blackComponent);
  rasterOp<RopSubtract<RopDst, RopSrc>>(yellowComponent, blackComponent);
  rasterOp<RopSubtract<RopDst, RopSrc>>(magentaComponent, blackComponent);
  rasterOp<RopSubtract<RopDst, RopSrc>>(cyanComponent, blackComponent);

  rasterOp<RopSubtract<RopDst, RopSrc>>(redComponent, yellowComponent);
  rasterOp<RopSubtract<RopDst, RopSrc>>(redComponent, magentaComponent);
  rasterOp<RopSubtract<RopDst, RopSrc>>(greenComponent, yellowComponent);
  rasterOp<RopSubtract<RopDst, RopSrc>>(greenComponent, cyanComponent);
  rasterOp<RopSubtract<RopDst, RopSrc>>(blueComponent, magentaComponent);
  rasterOp<RopSubtract<RopDst, RopSrc>>(blueComponent, cyanComponent);

  ConnectivityMap segmentsMap = ConnectivityMap(blackComponent, Connectivity::CONN8);
  segmentsMap.addComponents(yellowComponent, Connectivity::CONN8);
  segmentsMap.addComponents(magentaComponent, Connectivity::CONN8);
  segmentsMap.addComponents(cyanComponent, Connectivity::CONN8);
  segmentsMap.addComponents(redComponent, Connectivity::CONN8);
  segmentsMap.addComponents(greenComponent, Connectivity::CONN8);
  segmentsMap.addComponents(blueComponent, Connectivity::CONN8);

  reduceNoise(segmentsMap, dpi, noiseThreshold);

  // Extend the map to cover unlabeled components.
  segmentsMap = InfluenceMap(segmentsMap, image);

  BinaryImage remainingComponents(image);
  rasterOp<RopSubtract<RopDst, RopSrc>>(remainingComponents, segmentsMap.getBinaryMask());
  segmentsMap.addComponents(remainingComponents, Connectivity::CONN8);
  return segmentsMap;
}

ConnectivityMap buildMapFromGrayscale(const BinaryImage& image) {
  return {image, Connectivity::CONN8};
}

class ComponentColor {
 public:
  inline void addPixelColor(uint32_t color) {
    m_red += qRed(color);
    m_green += qGreen(color);
    m_blue += qBlue(color);
    ++m_size;
  }

  inline uint32_t getColor() {
    return qRgb(getAverage(m_red, m_size), getAverage(m_green, m_size), getAverage(m_blue, m_size));
  }

 private:
  static inline int getAverage(uint64_t sum, uint32_t size) {
    int average = sum / size;
    const uint32_t reminder = sum % size;
    if (reminder >= (size - reminder)) {
      average++;
    }
    return average;
  }

  uint32_t m_size = 0;
  uint64_t m_red = 0;
  uint64_t m_green = 0;
  uint64_t m_blue = 0;
};

QImage buildRgbImage(const ConnectivityMap& segmentsMap, const QImage& colorImage) {
  const int width = colorImage.width();
  const int height = colorImage.height();

  std::vector<ComponentColor> compColorMap(segmentsMap.maxLabel() + 1);
  {
    const uint32_t* mapLine = segmentsMap.data();
    const int mapStride = segmentsMap.stride();

    const auto* imgLine = pixelData<uint32_t>(colorImage);
    const int imgStride = colorImage.bytesPerLine() / sizeof(uint32_t);

    for (int y = 0; y < height; ++y) {
      for (int x = 0; x < width; ++x) {
        const uint32_t label = mapLine[x];
        if (label == 0) {
          continue;
        }
        compColorMap[label].addPixelColor(imgLine[x]);
      }
      mapLine += mapStride;
      imgLine += imgStride;
    }
  }

  QImage dst(colorImage.size(), QImage::Format_RGB32);
  dst.fill(Qt::white);

  auto* dstLine = pixelData<uint32_t>(dst);
  const int dstStride = dst.bytesPerLine() / sizeof(uint32_t);

  const uint32_t* mapLine = segmentsMap.data();
  const int mapStride = segmentsMap.stride();

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const uint32_t label = mapLine[x];
      if (label == 0) {
        continue;
      }
      dstLine[x] = compColorMap[label].getColor();
    }
    mapLine += mapStride;
    dstLine += dstStride;
  }
  return dst;
}

GrayImage buildGrayImage(const ConnectivityMap& segmentsMap, const GrayImage& grayImage) {
  const int width = grayImage.width();
  const int height = grayImage.height();

  std::vector<uint8_t> colorMap(segmentsMap.maxLabel() + 1, 0);

  {
    const uint32_t* mapLine = segmentsMap.data();
    const int mapStride = segmentsMap.stride();

    const auto* imgLine = grayImage.data();
    const int imgStride = grayImage.stride();

    std::vector<Component> components(segmentsMap.maxLabel() + 1);
    std::vector<uint32_t> graySumMap(segmentsMap.maxLabel() + 1, 0);
    for (int y = 0; y < height; ++y) {
      for (int x = 0; x < width; ++x) {
        const uint32_t label = mapLine[x];
        if (label == 0) {
          continue;
        }

        components[label].increment();
        graySumMap[label] += imgLine[x];
      }
      mapLine += mapStride;
      imgLine += imgStride;
    }

    for (uint32_t label = 1; label <= segmentsMap.maxLabel(); label++) {
      colorMap[label] =
          static_cast<uint8_t>(std::round(static_cast<double>(graySumMap[label]) / components[label].size()));
    }
  }

  constexpr uint8_t kWhiteGray{0xffU};
  GrayImage dst(grayImage.size());
  dst.fill(kWhiteGray);

  uint8_t* dstLine = dst.data();
  const int dstStride = dst.stride();

  const uint32_t* mapLine = segmentsMap.data();
  const int mapStride = segmentsMap.stride();

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const uint32_t label = mapLine[x];
      if (label == 0) {
        continue;
      }

      dstLine[x] = colorMap[label];
    }
    mapLine += mapStride;
    dstLine += dstStride;
  }
  return dst;
}
}  // namespace

QImage ColorSegmenter::segment(const BinaryImage& image, const QImage& colorImage) const {
  if (image.size() != colorImage.size()) {
    throw std::invalid_argument("ColorSegmenter: images size doesn't match.");
  }
  if ((colorImage.format() == QImage::Format_Indexed8) && colorImage.isGrayscale()) {
    return static_cast<const QImage&>(segment(image, GrayImage(colorImage)));
  }
  if ((colorImage.format() != QImage::Format_RGB32) && (colorImage.format() != QImage::Format_ARGB32)) {
    throw std::invalid_argument("ColorSegmenter: wrong image format.");
  }

  const ConnectivityMap segmentsMap = buildMapFromRgb(image, colorImage, m_dpi, m_noiseThreshold,
                                                      m_redThresholdAdjustment, m_greenThresholdAdjustment,
                                                      m_blueThresholdAdjustment);
  return buildRgbImage(segmentsMap, colorImage);
}

GrayImage ColorSegmenter::segment(const BinaryImage& image, const GrayImage& grayImage) const {
  if (image.size() != grayImage.size()) {
    throw std::invalid_argument("ColorSegmenter: images size doesn't match.");
  }

  const ConnectivityMap segmentsMap = buildMapFromGrayscale(image);
  return buildGrayImage(segmentsMap, grayImage);
}
}  // namespace imageproc
