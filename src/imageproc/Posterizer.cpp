// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "Posterizer.h"

#include <QColor>
#include <QImage>
#include <QList>
#include <QRgb>
#include <QtNumeric>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <list>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "ImageBits.h"

namespace imageproc {
namespace {
constexpr int kMaxLevel = 255;
constexpr double kMaxLevelD = 255.0;
constexpr std::size_t kMaxPaletteSize = 256;
constexpr std::uint32_t kBlackRgb = 0xFF000000U;
constexpr std::uint32_t kWhiteRgb = 0xFFFFFFFFU;
constexpr unsigned kRedShift = 16U;
constexpr unsigned kGreenShift = 8U;
constexpr double kNormThreshold = 0.0005;  // mustn't be larger than (1 / 256)
constexpr double kGrayOffset = 0.28;
constexpr double kGrayDivisor = 0.72;
constexpr double kGrayFactor = 0.1;
constexpr double kDarkLightness = 0.5;
constexpr double kLightLightness = 0.8;
}  // namespace

Posterizer::Posterizer(int level,
                       bool normalize,
                       bool forceBlackAndWhite,
                       int normalizeBlackLevel,
                       int normalizeWhiteLevel)
    : m_level(level),
      m_normalize(normalize),
      m_forceBlackAndWhite(forceBlackAndWhite),
      m_normalizeBlackLevel(normalizeBlackLevel),
      m_normalizeWhiteLevel(normalizeWhiteLevel) {
  if ((level < 2) || (level > kMaxLevel)) {
    throw std::invalid_argument("Posterizer: level must be a value between 2 and 255 inclusive");
  }
}

namespace {
QList<QRgb> paletteFromRgb(const QImage& image) {
  std::unordered_set<std::uint32_t> colorSet;

  const int width = image.width();
  const int height = image.height();

  const auto* imgLine = pixelData<std::uint32_t>(image);
  const int imgStride = image.bytesPerLine() / static_cast<int>(sizeof(std::uint32_t));

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const std::uint32_t color = imgLine[x];
      colorSet.insert(color);
    }
    imgLine += imgStride;
  }

  QList<QRgb> palette;
  palette.reserve(static_cast<QList<QRgb>::size_type>(colorSet.size()));
  std::ranges::copy(colorSet, std::back_inserter(palette));
  return palette;
}
}  // namespace

QList<QRgb> Posterizer::buildPalette(const QImage& image) {
  switch (image.format()) {
    case QImage::Format_Indexed8:
      return image.colorTable();
    case QImage::Format_RGB32:
    case QImage::Format_ARGB32:
      return paletteFromRgb(image);
    default:
      throw std::invalid_argument("Posterizer::buildPalette(): invalid image format");
  }
}

QImage Posterizer::convertToIndexed(const QImage& image) {
  if (image.format() == QImage::Format_Indexed8) {
    return image;
  }
  return convertToIndexed(image, buildPalette(image));
}

QImage Posterizer::convertToIndexed(const QImage& image, const QList<QRgb>& palette) {
  if (image.format() == QImage::Format_Indexed8) {
    return image;
  }
  if (std::cmp_greater(palette.size(), kMaxPaletteSize)) {
    return image;
  }

  QImage dst(image.size(), QImage::Format_Indexed8);
  dst.setColorTable(palette);

  const int width = image.width();
  const int height = image.height();

  const auto* imgLine = pixelData<std::uint32_t>(image);
  const int imgStride = image.bytesPerLine() / static_cast<int>(sizeof(std::uint32_t));

  std::uint8_t* dstLine = dst.bits();
  const int dstStride = dst.bytesPerLine();

  std::unordered_map<std::uint32_t, std::uint8_t> colorToIndex;
  for (int i = 0; i < palette.size(); ++i) {
    colorToIndex[palette[i]] = static_cast<std::uint8_t>(i);
  }

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      dstLine[x] = colorToIndex[imgLine[x]];
    }
    imgLine += imgStride;
    dstLine += dstStride;
  }

  dst.setDotsPerMeterX(image.dotsPerMeterX());
  dst.setDotsPerMeterY(image.dotsPerMeterY());
  return dst;
}

namespace {
std::unordered_map<std::uint32_t, int> paletteFromIndexedWithStatistics(const QImage& image) {
  std::unordered_map<std::uint32_t, int> palette;

  const int width = image.width();
  const int height = image.height();

  const std::uint8_t* imgLine = image.bits();
  const int imgStride = image.bytesPerLine();

  const QList<QRgb> colorTable = image.colorTable();

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const std::uint8_t colorIndex = imgLine[x];
      const std::uint32_t color = colorTable[colorIndex];
      ++palette[color];
    }
    imgLine += imgStride;
  }
  return palette;
}

std::unordered_map<std::uint32_t, int> paletteFromRgbWithStatistics(const QImage& image) {
  std::unordered_map<std::uint32_t, int> palette;

  const int width = image.width();
  const int height = image.height();

  const auto* imgLine = pixelData<std::uint32_t>(image);
  const int imgStride = image.bytesPerLine() / static_cast<int>(sizeof(std::uint32_t));

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const std::uint32_t color = imgLine[x];
      ++palette[color];
    }
    imgLine += imgStride;
  }
  return palette;
}

void remapColorsInIndexedImage(QImage& image, const std::unordered_map<std::uint32_t, std::uint32_t>& colorMap) {
  std::unordered_map<std::uint32_t, std::uint8_t> colorToIndexMap;
  std::uint8_t index = 0;
  for (const auto& srcAndDstColors : colorMap) {
    if (!colorToIndexMap.contains(srcAndDstColors.second)) {
      colorToIndexMap[srcAndDstColors.second] = index++;
    }
  }

  {
    const int width = image.width();
    const int height = image.height();

    std::uint8_t* imgLine = image.bits();
    const int imgStride = image.bytesPerLine();

    const QList<QRgb> colorTable = image.colorTable();

    for (int y = 0; y < height; ++y) {
      for (int x = 0; x < width; ++x) {
        const std::uint32_t color = colorTable[imgLine[x]];
        const std::uint32_t newColor = colorMap.at(color);
        imgLine[x] = colorToIndexMap[newColor];
      }
      imgLine += imgStride;
    }
  }

  QList<QRgb> newColorTable(static_cast<QList<QRgb>::size_type>(colorToIndexMap.size()));
  for (const auto& colorAndIndex : colorToIndexMap) {
    newColorTable[colorAndIndex.second] = colorAndIndex.first;
  }

  image.setColorTable(newColorTable);
}

void remapColorsInRgbImage(QImage& image, const std::unordered_map<std::uint32_t, std::uint32_t>& colorMap) {
  const int width = image.width();
  const int height = image.height();

  auto* imgLine = pixelData<std::uint32_t>(image);
  const int imgStride = image.bytesPerLine() / static_cast<int>(sizeof(std::uint32_t));

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const std::uint32_t color = imgLine[x];
      imgLine[x] = colorMap.at(color);
    }
    imgLine += imgStride;
  }
}

QList<QRgb> paletteFromColorMap(const std::unordered_map<std::uint32_t, std::uint32_t>& colorMap) {
  std::unordered_set<std::uint32_t> colorSet;
  for (const auto& srcAndDstColors : colorMap) {
    colorSet.insert(srcAndDstColors.second);
  }

  QList<QRgb> palette;
  palette.reserve(static_cast<QList<QRgb>::size_type>(colorSet.size()));
  std::ranges::copy(colorSet, std::back_inserter(palette));
  return palette;
}

std::unordered_map<std::uint32_t, std::uint32_t> normalizePalette(
    const QImage& image,
    const std::unordered_map<std::uint32_t, int>& palette,
    const int normalizeBlackLevel = 0,
    const int normalizeWhiteLevel = kMaxLevel) {
  const int pixelCount = image.width() * image.height();

  int minLevel = kMaxLevel;
  int maxLevel = 0;
  {
    // Build RGB histogram from colors with statistics
    std::array<int, kMaxPaletteSize> red_hist{};
    std::array<int, kMaxPaletteSize> green_hist{};
    std::array<int, kMaxPaletteSize> blue_hist{};
    for (const auto& colorAndStat : palette) {
      const std::uint32_t color = colorAndStat.first;
      const int statistics = colorAndStat.second;

      if (color == kBlackRgb) {
        red_hist[normalizeBlackLevel] += statistics;
        green_hist[normalizeBlackLevel] += statistics;
        blue_hist[normalizeBlackLevel] += statistics;
        continue;
      }
      if (color == kWhiteRgb) {
        red_hist[normalizeWhiteLevel] += statistics;
        green_hist[normalizeWhiteLevel] += statistics;
        blue_hist[normalizeWhiteLevel] += statistics;
        continue;
      }

      red_hist[qRed(color)] += statistics;
      green_hist[qGreen(color)] += statistics;
      blue_hist[qBlue(color)] += statistics;
    }

    // Find the max and min levels discarding a noise
    for (int level = 0; std::cmp_less(level, kMaxPaletteSize); ++level) {
      if (((static_cast<double>(red_hist[level]) / pixelCount) >= kNormThreshold)
          || ((static_cast<double>(green_hist[level]) / pixelCount) >= kNormThreshold)
          || ((static_cast<double>(blue_hist[level]) / pixelCount) >= kNormThreshold)) {
        minLevel = std::min(minLevel, level);
        maxLevel = std::max(maxLevel, level);
      }
    }

    assert(maxLevel >= minLevel);
  }

  std::unordered_map<std::uint32_t, std::uint32_t> colorToNormalizedMap;
  for (const auto& colorAndStat : palette) {
    const std::uint32_t color = colorAndStat.first;
    if (color == kBlackRgb) {
      colorToNormalizedMap[kBlackRgb] = kBlackRgb;
      continue;
    }
    if (color == kWhiteRgb) {
      colorToNormalizedMap[kWhiteRgb] = kWhiteRgb;
      continue;
    }

    int normalizedRed = qRound((static_cast<double>(qRed(color) - minLevel) / (maxLevel - minLevel)) * kMaxLevel);
    int normalizedGreen = qRound((static_cast<double>(qGreen(color) - minLevel) / (maxLevel - minLevel)) * kMaxLevel);
    int normalizedBlue = qRound((static_cast<double>(qBlue(color) - minLevel) / (maxLevel - minLevel)) * kMaxLevel);
    normalizedRed = std::clamp(normalizedRed, 0, kMaxLevel);
    normalizedGreen = std::clamp(normalizedGreen, 0, kMaxLevel);
    normalizedBlue = std::clamp(normalizedBlue, 0, kMaxLevel);

    colorToNormalizedMap[color] = qRgb(normalizedRed, normalizedGreen, normalizedBlue);
  }
  return colorToNormalizedMap;
}

bool isGray(const QColor& color) {
  const double saturation = color.saturationF();
  const double value = color.valueF();

  const double coefficient = std::max(0.0, ((std::max(saturation, value) - kGrayOffset) / kGrayDivisor)) + 1.0;
  return (saturation * value) < (kGrayFactor * coefficient);
}

void makeGrayBlackOrWhiteInPlace(QRgb& rgb, const QRgb& normalized) {
  const QColor color = QColor(normalized).toHsv();

  if (isGray(color)) {
    const int grayLevel = qGray(normalized);
    const QColor grayColor = QColor(grayLevel, grayLevel, grayLevel).toHsl();
    if (grayColor.lightnessF() <= kDarkLightness) {
      rgb = kBlackRgb;
    } else if (grayColor.lightnessF() >= kLightLightness) {
      rgb = kWhiteRgb;
    }
  }
}
}  // namespace

QImage Posterizer::posterize(const QImage& image) const {
  if ((m_level == kMaxLevel) && !m_normalize && !m_forceBlackAndWhite) {
    return image;
  }

  std::unordered_map<std::uint32_t, std::uint32_t> oldToNewColorMap;
  std::size_t newColorTableSize = 0;

  {
    // Get the palette with statistics.
    std::unordered_map<std::uint32_t, int> paletteStatMap;
    switch (image.format()) {
      case QImage::Format_Indexed8:
        paletteStatMap = paletteFromIndexedWithStatistics(image);
        break;
      case QImage::Format_RGB32:
      case QImage::Format_ARGB32:
        paletteStatMap = paletteFromRgbWithStatistics(image);
        break;
      default:
        throw std::invalid_argument("Posterizer: invalid image format");
    }

    // We have to normalize palette in order posterization to work with pale images.
    std::unordered_map<std::uint32_t, std::uint32_t> colorToNormalizedMap
        = normalizePalette(image, paletteStatMap, m_normalizeBlackLevel, m_normalizeWhiteLevel);

    // Build color groups resulted from splitting RGB space
    std::unordered_map<std::uint32_t, std::list<std::uint32_t>> groupMap;
    const double levelStride = kMaxLevelD / m_level;
    for (const auto& colorAndStat : paletteStatMap) {
      const std::uint32_t color = colorAndStat.first;
      const std::uint32_t normalizedColor = colorToNormalizedMap[color];

      const auto redGroupIdx = static_cast<std::uint32_t>(qRed(normalizedColor) / levelStride);
      const auto blueGroupIdx = static_cast<std::uint32_t>(qGreen(normalizedColor) / levelStride);
      const auto greenGroupIdx = static_cast<std::uint32_t>(qBlue(normalizedColor) / levelStride);

      const std::uint32_t group = (redGroupIdx << kRedShift) | (greenGroupIdx << kGreenShift) | blueGroupIdx;

      groupMap[group].push_back(color);
    }

    // Find the most often occurring color in the group and map the other colors in the group to that.
    for (const auto& groupAndColors : groupMap) {
      const std::list<std::uint32_t>& colors = groupAndColors.second;
      assert(!colors.empty());

      std::uint32_t mostOftenColorInGroup = *colors.begin();
      for (auto it = ++colors.begin(); it != colors.end(); ++it) {
        if (paletteStatMap[*it] > paletteStatMap[mostOftenColorInGroup]) {
          mostOftenColorInGroup = *it;
        }
      }

      if (m_forceBlackAndWhite) {
        if (m_normalize) {
          colorToNormalizedMap[kBlackRgb] = kBlackRgb;
          colorToNormalizedMap[kWhiteRgb] = kWhiteRgb;
        }
        makeGrayBlackOrWhiteInPlace(mostOftenColorInGroup, colorToNormalizedMap[mostOftenColorInGroup]);
      }

      for (const std::uint32_t& color : colors) {
        oldToNewColorMap[color] = m_normalize ? colorToNormalizedMap[mostOftenColorInGroup] : mostOftenColorInGroup;
      }
    }

    newColorTableSize = groupMap.size();
  }

  QImage dst(image);
  if (dst.format() == QImage::Format_Indexed8) {
    remapColorsInIndexedImage(dst, oldToNewColorMap);
  } else {
    remapColorsInRgbImage(dst, oldToNewColorMap);
    if (newColorTableSize <= kMaxPaletteSize) {
      return Posterizer::convertToIndexed(dst, paletteFromColorMap(oldToNewColorMap));
    }
  }
  return dst;
}
}  // namespace imageproc
