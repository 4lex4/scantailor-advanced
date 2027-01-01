// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ImageCombination.h"

#include <QImage>
#include <QList>
#include <QRgb>

#include <cstdint>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

#include "BWColor.h"
#include "BinaryImage.h"
#include "ImageBits.h"

namespace imageproc {
namespace {
constexpr unsigned kWordShift = 5U;
constexpr unsigned kWordMask = 31U;
constexpr unsigned kMsbShift = 31U;
constexpr std::uint32_t kAlphaMask = 0xFF000000U;
constexpr std::uint32_t kRgbMask = 0x00FFFFFFU;
constexpr std::uint32_t kWhitePixel = 0xFFFFFFFFU;
constexpr std::uint32_t kBlackPixel = 0x00000000U;
constexpr int kMaxPaletteSize = 256;

namespace impl {
template <typename MixedPixel>
void combineImagesMono(QImage& mixedImage, const BinaryImage& foreground) {
  auto* mixedLine = pixelData<MixedPixel>(mixedImage);
  const int mixedStride = mixedImage.bytesPerLine() / static_cast<int>(sizeof(MixedPixel));
  const std::uint32_t* foregroundLine = foreground.data();
  const int foregroundStride = foreground.wordsPerLine();
  const int width = mixedImage.width();
  const int height = mixedImage.height();
  const std::uint32_t msb = std::uint32_t{1} << kMsbShift;

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const auto ux = static_cast<unsigned>(x);
      if ((foregroundLine[ux >> kWordShift] & (msb >> (ux & kWordMask))) != 0U) {
        std::uint32_t tmp = foregroundLine[ux >> kWordShift];
        tmp >>= (kWordMask - (ux & kWordMask));
        tmp &= std::uint32_t{1};

        --tmp;
        tmp |= kAlphaMask;
        mixedLine[x] = static_cast<MixedPixel>(tmp);
      }
    }
    mixedLine += mixedStride;
    foregroundLine += foregroundStride;
  }
}

template <typename MixedPixel>
void combineImagesMono(QImage& mixedImage, const BinaryImage& foreground, const BinaryImage& mask) {
  auto* mixedLine = pixelData<MixedPixel>(mixedImage);
  const int mixedStride = mixedImage.bytesPerLine() / static_cast<int>(sizeof(MixedPixel));
  const std::uint32_t* foregroundLine = foreground.data();
  const int foregroundStride = foreground.wordsPerLine();
  const std::uint32_t* maskLine = mask.data();
  const int maskStride = mask.wordsPerLine();
  const int width = mixedImage.width();
  const int height = mixedImage.height();
  const std::uint32_t msb = std::uint32_t{1} << kMsbShift;

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const auto ux = static_cast<unsigned>(x);
      if ((maskLine[ux >> kWordShift] & (msb >> (ux & kWordMask))) != 0U) {
        std::uint32_t tmp = foregroundLine[ux >> kWordShift];
        tmp >>= (kWordMask - (ux & kWordMask));
        tmp &= std::uint32_t{1};

        --tmp;
        tmp |= kAlphaMask;
        mixedLine[x] = static_cast<MixedPixel>(tmp);
      }
    }
    mixedLine += mixedStride;
    foregroundLine += foregroundStride;
    maskLine += maskStride;
  }
}

template <typename MixedPixel>
void combineImagesColor(QImage& mixedImage, const QImage& foreground) {
  auto* mixedLine = pixelData<MixedPixel>(mixedImage);
  const int mixedStride = mixedImage.bytesPerLine() / static_cast<int>(sizeof(MixedPixel));
  const auto* foregroundLine = pixelData<MixedPixel>(foreground);
  const int foregroundStride = foreground.bytesPerLine() / static_cast<int>(sizeof(MixedPixel));
  const int width = mixedImage.width();
  const int height = mixedImage.height();

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      if ((foregroundLine[x] & kRgbMask) != kRgbMask) {
        mixedLine[x] = foregroundLine[x];
      }
    }
    mixedLine += mixedStride;
    foregroundLine += foregroundStride;
  }
}

template <typename MixedPixel, typename ForegroundPixel>
void combineImagesColor(QImage& mixedImage, const QImage& foreground);

template <>
void combineImagesColor<std::uint32_t, std::uint8_t>(QImage& mixedImage, const QImage& foreground) {
  auto* mixedLine = pixelData<std::uint32_t>(mixedImage);
  const int mixedStride = mixedImage.bytesPerLine() / static_cast<int>(sizeof(std::uint32_t));
  const auto* foregroundLine = foreground.bits();
  const int foregroundStride = foreground.bytesPerLine();
  const int width = mixedImage.width();
  const int height = mixedImage.height();

  const QList<QRgb> foregroundPalette = foreground.colorTable();

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const std::uint32_t color = foregroundPalette[foregroundLine[x]];
      if ((color & kRgbMask) != kRgbMask) {
        mixedLine[x] = color;
      }
    }
    mixedLine += mixedStride;
    foregroundLine += foregroundStride;
  }
}

void mergePalettes(QList<std::uint32_t>& mixedPalette, const QList<std::uint32_t>& palette) {
  std::unordered_set<std::uint32_t> mixedColors(mixedPalette.begin(), mixedPalette.end());
  for (const std::uint32_t color : palette) {
    if (!mixedColors.contains(color)) {
      mixedPalette.push_back(color);
      mixedColors.insert(color);
    }
  }
}

template <>
void combineImagesColor<std::uint8_t, std::uint8_t>(QImage& mixedImage, const QImage& foreground) {
  auto* mixedLine = mixedImage.bits();
  const int mixedStride = mixedImage.bytesPerLine();
  const auto* foregroundLine = foreground.bits();
  const int foregroundStride = foreground.bytesPerLine();
  const int width = mixedImage.width();
  const int height = mixedImage.height();

  QList<std::uint32_t> mixedPalette = mixedImage.colorTable();
  const QList<std::uint32_t> foregroundPalette = foreground.colorTable();
  if (mixedPalette.size() < kMaxPaletteSize) {
    mergePalettes(mixedPalette, foregroundPalette);
    if (mixedPalette.size() > kMaxPaletteSize) {
      mixedPalette.resize(kMaxPaletteSize);
    }
    mixedImage.setColorTable(mixedPalette);
  }

  std::unordered_map<std::uint32_t, std::uint8_t> colorToIndex;
  for (int i = 0; i < mixedPalette.size(); ++i) {
    colorToIndex[mixedPalette[i]] = static_cast<std::uint8_t>(i);
  }

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const std::uint32_t color = foregroundPalette[foregroundLine[x]];
      if ((color & kRgbMask) != kRgbMask) {
        mixedLine[x] = colorToIndex[color];
      }
    }
    mixedLine += mixedStride;
    foregroundLine += foregroundStride;
  }
}

template <typename MixedPixel>
void combineImagesColor(QImage& mixedImage, const QImage& foreground, const BinaryImage& mask) {
  auto* mixedLine = pixelData<MixedPixel>(mixedImage);
  const int mixedStride = mixedImage.bytesPerLine() / static_cast<int>(sizeof(MixedPixel));
  const auto* foregroundLine = pixelData<MixedPixel>(foreground);
  const int foregroundStride = foreground.bytesPerLine() / static_cast<int>(sizeof(MixedPixel));
  const std::uint32_t* maskLine = mask.data();
  const int maskStride = mask.wordsPerLine();
  const int width = mixedImage.width();
  const int height = mixedImage.height();
  const std::uint32_t msb = std::uint32_t{1} << kMsbShift;

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const auto ux = static_cast<unsigned>(x);
      if ((maskLine[ux >> kWordShift] & (msb >> (ux & kWordMask))) != 0U) {
        mixedLine[x] = foregroundLine[x];
      }
    }
    mixedLine += mixedStride;
    foregroundLine += foregroundStride;
    maskLine += maskStride;
  }
}

template <typename MixedPixel, typename ForegroundPixel>
void combineImagesColor(QImage& mixedImage, const QImage& foreground, const BinaryImage& mask);

template <>
void combineImagesColor<std::uint32_t, std::uint8_t>(QImage& mixedImage,
                                                     const QImage& foreground,
                                                     const BinaryImage& mask) {
  auto* mixedLine = pixelData<std::uint32_t>(mixedImage);
  const int mixedStride = mixedImage.bytesPerLine() / static_cast<int>(sizeof(std::uint32_t));
  const auto* foregroundLine = foreground.bits();
  const int foregroundStride = foreground.bytesPerLine();
  const std::uint32_t* maskLine = mask.data();
  const int maskStride = mask.wordsPerLine();
  const int width = mixedImage.width();
  const int height = mixedImage.height();
  const std::uint32_t msb = std::uint32_t{1} << kMsbShift;

  const QList<QRgb> foregroundPalette = foreground.colorTable();

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const auto ux = static_cast<unsigned>(x);
      if ((maskLine[ux >> kWordShift] & (msb >> (ux & kWordMask))) != 0U) {
        const std::uint32_t color = foregroundPalette[foregroundLine[x]];
        mixedLine[x] = color;
      }
    }
    mixedLine += mixedStride;
    foregroundLine += foregroundStride;
    maskLine += maskStride;
  }
}

template <>
void combineImagesColor<std::uint8_t, std::uint8_t>(QImage& mixedImage,
                                                    const QImage& foreground,
                                                    const BinaryImage& mask) {
  auto* mixedLine = mixedImage.bits();
  const int mixedStride = mixedImage.bytesPerLine();
  const auto* foregroundLine = foreground.bits();
  const int foregroundStride = foreground.bytesPerLine();
  const std::uint32_t* maskLine = mask.data();
  const int maskStride = mask.wordsPerLine();
  const int width = mixedImage.width();
  const int height = mixedImage.height();
  const std::uint32_t msb = std::uint32_t{1} << kMsbShift;

  QList<std::uint32_t> mixedPalette = mixedImage.colorTable();
  const QList<std::uint32_t> foregroundPalette = foreground.colorTable();
  if (mixedPalette.size() < kMaxPaletteSize) {
    mergePalettes(mixedPalette, foregroundPalette);
    if (mixedPalette.size() > kMaxPaletteSize) {
      mixedPalette.resize(kMaxPaletteSize);
    }
    mixedImage.setColorTable(mixedPalette);
  }

  std::unordered_map<std::uint32_t, std::uint8_t> colorToIndex;
  for (int i = 0; i < mixedPalette.size(); ++i) {
    colorToIndex[mixedPalette[i]] = static_cast<std::uint8_t>(i);
  }

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const auto ux = static_cast<unsigned>(x);
      if ((maskLine[ux >> kWordShift] & (msb >> (ux & kWordMask))) != 0U) {
        const std::uint32_t color = foregroundPalette[foregroundLine[x]];
        mixedLine[x] = colorToIndex[color];
      }
    }
    mixedLine += mixedStride;
    foregroundLine += foregroundStride;
    maskLine += maskStride;
  }
}

template <typename MixedPixel>
void applyMask(QImage& image, const BinaryImage& bwMask, const BWColor fillingColor = BWColor::WHITE) {
  auto* imageLine = pixelData<MixedPixel>(image);
  const int imageStride = image.bytesPerLine() / static_cast<int>(sizeof(MixedPixel));
  const std::uint32_t* bwMaskLine = bwMask.data();
  const int bwMaskStride = bwMask.wordsPerLine();
  const int width = image.width();
  const int height = image.height();
  const std::uint32_t msb = std::uint32_t{1} << kMsbShift;
  const auto fillingPixel = static_cast<MixedPixel>((fillingColor == BWColor::WHITE) ? kWhitePixel : kBlackPixel);

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const auto ux = static_cast<unsigned>(x);
      if ((bwMaskLine[ux >> kWordShift] & (msb >> (ux & kWordMask))) == 0U) {
        imageLine[x] = fillingPixel;
      }
    }
    imageLine += imageStride;
    bwMaskLine += bwMaskStride;
  }
}
}  // namespace impl

inline void checkImageFormatSupported(const QImage& image) {
  if ((image.format() != QImage::Format_Indexed8) && (image.format() != QImage::Format_RGB32)
      && (image.format() != QImage::Format_ARGB32)) {
    throw std::invalid_argument("ImageCombination: wrong image format.");
  }
}

template <typename T1, typename T2>
inline void checkImagesHaveEqualSize(const T1& image1, const T2& image2) {
  if (image1.size() != image2.size()) {
    throw std::invalid_argument("ImageCombination: images size don't match.");
  }
}

namespace impl {
void combineImagesMono(QImage& mixedImage, const BinaryImage& foreground) {
  if (mixedImage.format() == QImage::Format_Indexed8) {
    combineImagesMono<std::uint8_t>(mixedImage, foreground);
  } else {
    combineImagesMono<std::uint32_t>(mixedImage, foreground);
  }
}

void combineImagesMono(QImage& mixedImage, const BinaryImage& foreground, const BinaryImage& mask) {
  if (mixedImage.format() == QImage::Format_Indexed8) {
    combineImagesMono<std::uint8_t>(mixedImage, foreground, mask);
  } else {
    combineImagesMono<std::uint32_t>(mixedImage, foreground, mask);
  }
}

void combineImagesColor(QImage& mixedImage, const QImage& foreground) {
  if (mixedImage.format() == QImage::Format_Indexed8) {
    if (mixedImage.isGrayscale() && foreground.isGrayscale()) {
      combineImagesColor<std::uint8_t>(mixedImage, foreground);
    } else {
      combineImagesColor<std::uint8_t, std::uint8_t>(mixedImage, foreground);
    }
  } else {
    if ((foreground.format() == QImage::Format_RGB32) || (foreground.format() == QImage::Format_ARGB32)) {
      combineImagesColor<std::uint32_t>(mixedImage, foreground);
    } else {
      combineImagesColor<std::uint32_t, std::uint8_t>(mixedImage, foreground);
    }
  }
}

void combineImagesColor(QImage& mixedImage, const QImage& foreground, const BinaryImage& mask) {
  if (mixedImage.format() == QImage::Format_Indexed8) {
    if (mixedImage.isGrayscale() && foreground.isGrayscale()) {
      combineImagesColor<std::uint8_t>(mixedImage, foreground, mask);
    } else {
      combineImagesColor<std::uint8_t, std::uint8_t>(mixedImage, foreground, mask);
    }
  } else {
    if ((foreground.format() == QImage::Format_RGB32) || (foreground.format() == QImage::Format_ARGB32)) {
      combineImagesColor<std::uint32_t>(mixedImage, foreground, mask);
    } else {
      combineImagesColor<std::uint32_t, std::uint8_t>(mixedImage, foreground, mask);
    }
  }
}

void applyMask(QImage& image, const BinaryImage& bwMask, const BWColor fillingColor) {
  if (image.format() == QImage::Format_Indexed8) {
    applyMask<std::uint8_t>(image, bwMask, fillingColor);
  } else {
    applyMask<std::uint32_t>(image, bwMask, fillingColor);
  }
}
}  // namespace impl
}  // namespace

void combineImages(QImage& mixedImage, const BinaryImage& foreground) {
  checkImageFormatSupported(mixedImage);
  checkImagesHaveEqualSize(mixedImage, foreground);

  impl::combineImagesMono(mixedImage, foreground);
}

void combineImages(QImage& mixedImage, const BinaryImage& foreground, const BinaryImage& mask) {
  checkImageFormatSupported(mixedImage);
  checkImagesHaveEqualSize(mixedImage, foreground);

  impl::combineImagesMono(mixedImage, foreground, mask);
}

void combineImages(QImage& mixedImage, const QImage& foreground) {
  checkImageFormatSupported(mixedImage);
  checkImagesHaveEqualSize(mixedImage, foreground);

  if ((foreground.format() == QImage::Format_Mono) || (foreground.format() == QImage::Format_MonoLSB)) {
    impl::combineImagesMono(mixedImage, BinaryImage(foreground));
  } else {
    impl::combineImagesColor(mixedImage, foreground);
  }
}

void combineImages(QImage& mixedImage, const QImage& foreground, const BinaryImage& mask) {
  checkImageFormatSupported(mixedImage);
  checkImagesHaveEqualSize(mixedImage, foreground);

  if ((foreground.format() == QImage::Format_Mono) || (foreground.format() == QImage::Format_MonoLSB)) {
    impl::combineImagesMono(mixedImage, BinaryImage(foreground), mask);
  } else {
    impl::combineImagesColor(mixedImage, foreground, mask);
  }
}

void applyMask(QImage& image, const BinaryImage& bwMask, const BWColor fillingColor) {
  checkImageFormatSupported(image);
  checkImagesHaveEqualSize(image, bwMask);

  impl::applyMask(image, bwMask, fillingColor);
}
}  // namespace imageproc
