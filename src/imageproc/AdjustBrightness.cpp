// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "AdjustBrightness.h"

#include <QImage>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>

#include "ImageBits.h"

namespace imageproc {
namespace {
constexpr std::uint32_t kRedShift = 16U;
constexpr std::uint32_t kGreenShift = 8U;
constexpr std::uint32_t kChannelMask = 0xFFU;
constexpr std::uint32_t kAlphaMask = 0xFF000000U;
constexpr long kMinChannel = 0L;
constexpr long kMaxChannel = 255L;
constexpr double kYuvWr = 0.299;
constexpr double kYuvWb = 0.114;
constexpr double kGrayWr = 11.0 / 32.0;
constexpr double kGrayWb = 5.0 / 32.0;
}  // namespace

void adjustBrightness(QImage& rgbImage, const QImage& brightness, const double wr, const double wb) {
  switch (rgbImage.format()) {
    case QImage::Format_RGB32:
    case QImage::Format_ARGB32:
      break;
    default:
      throw std::invalid_argument("adjustBrightness: not (A)RGB32");
  }

  if ((brightness.format() != QImage::Format_Indexed8) || !brightness.isGrayscale()) {
    throw std::invalid_argument("adjustBrightness: brightness not grayscale");
  }

  if (rgbImage.size() != brightness.size()) {
    throw std::invalid_argument("adjustBrightness: image and brightness have different sizes");
  }

  auto* rgbLine = pixelData<std::uint32_t>(rgbImage);
  const int rgbWpl = rgbImage.bytesPerLine() / 4;

  const std::uint8_t* brLine = brightness.bits();
  const int brBpl = brightness.bytesPerLine();

  const int width = rgbImage.width();
  const int height = rgbImage.height();

  const double wg = 1.0 - wr - wb;
  const double wu = (1.0 - wb);
  const double wv = (1.0 - wr);
  const double rWg = 1.0 / wg;
  const double rWu = 1.0 / wu;
  const double rWv = 1.0 / wv;

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      std::uint32_t RGB = rgbLine[x];
      const double R = (RGB >> kRedShift) & kChannelMask;
      const double G = (RGB >> kGreenShift) & kChannelMask;
      const double B = RGB & kChannelMask;

      const double Y = wr * R + wg * G + wb * B;
      const double U = (B - Y) * rWu;
      const double V = (R - Y) * rWv;

      const double new_Y = brLine[x];
      const double new_R = new_Y + V * wv;
      const double new_B = new_Y + U * wu;
      const double new_G = (new_Y - new_R * wr - new_B * wb) * rWg;

      RGB &= kAlphaMask;  // preserve alpha
      RGB |= static_cast<std::uint32_t>(std::clamp(std::lround(new_R), kMinChannel, kMaxChannel)) << kRedShift;
      RGB |= static_cast<std::uint32_t>(std::clamp(std::lround(new_G), kMinChannel, kMaxChannel)) << kGreenShift;
      RGB |= static_cast<std::uint32_t>(std::clamp(std::lround(new_B), kMinChannel, kMaxChannel));
      rgbLine[x] = RGB;
    }
    rgbLine += rgbWpl;
    brLine += brBpl;
  }
}  // adjustBrightness

void adjustBrightnessYUV(QImage& rgbImage, const QImage& brightness) {
  adjustBrightness(rgbImage, brightness, kYuvWr, kYuvWb);
}

void adjustBrightnessGrayscale(QImage& rgbImage, const QImage& brightness) {
  adjustBrightness(rgbImage, brightness, kGrayWr, kGrayWb);
}
}  // namespace imageproc
