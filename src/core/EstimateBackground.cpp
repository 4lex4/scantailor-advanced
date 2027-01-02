// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "EstimateBackground.h"

#include <BWColor.h>
#include <BinaryImage.h>
#include <BitOps.h>
#include <Connectivity.h>
#include <GrayImage.h>
#include <Grayscale.h>
#include <Morphology.h>
#include <PolygonRasterizer.h>
#include <PolynomialLine.h>
#include <PolynomialSurface.h>
#include <RasterOpGeneric.h>
#include <Scale.h>
#include <SeedFill.h>
#include <Transform.h>

#include <QDebug>
#include <Qt>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

#include "DebugImages.h"
#include "TaskStatus.h"

using namespace imageproc;

namespace {
constexpr uint8_t kWhiteGray{ 0xffU };
constexpr int kOpenGrayHeight{ 20 };
constexpr int kMaxGrayLevel{ 255 };
constexpr int kDiffThreshold{ 10 };
constexpr double kPicturePixelFraction{ 0.01 };
constexpr int kDownscaledDimension{ 300 };
constexpr int kLighteningThreshold{ 30 };
constexpr int kSurfaceHorizontalDegree{ 8 };
constexpr int kSurfaceVerticalDegree{ 5 };
constexpr unsigned int kBitsPerWordShift{ 5U };
constexpr unsigned int kBitsPerWordMask{ 31U };
constexpr unsigned int kBitsPerWord{ 32U };

/**
 * The same as seedFillGrayInPlace() with a seed of two black lines
 * at top and bottom, except here colors may only spread vertically.
 */
void seedFillTopBottomInPlace(GrayImage& image) {
  uint8_t* const data = image.data();
  const int stride = image.stride();

  const int width = image.width();
  const int height = image.height();

  std::vector<uint8_t> seedLine(height, kWhiteGray);

  for (int x = 0; x < width; ++x) {
    uint8_t* p = data + x;

    uint8_t prev = 0;  // black
    for (int y = 0; y < height; ++y) {
      seedLine[y] = prev = std::max(*p, prev);
      p += stride;
    }

    prev = 0;  // black
    for (int y = height - 1; y >= 0; --y) {
      p -= stride;
      *p = prev = std::max(*p, std::min(seedLine[y], prev));
    }
  }
}

void morphologicalPreprocessingInPlace(GrayImage& image, DebugImages* dbg) {
  // We do morphological preprocessing with one of two methods.  The first
  // one is good for cases when the dark area is in the middle of the image,
  // touching at least one of the vertical edges and not touching the horizontal one.
  // The second method is good for pages that have pictures (partly) in the
  // shadow of the spine.  Most of the other cases can be handled by any of these
  // two methods.

  GrayImage method1(createFramedImage(image.size()));
  seedFillGrayInPlace(method1, image, Connectivity::CONN8);

  // This will get rid of the remnants of letters.  Note that since we know we
  // are working with at most 300x300 px images, we can just hardcode the size.
  method1 = openGray(method1, QSize(1, kOpenGrayHeight), 0x00);
  if (dbg) {
    dbg->add(static_cast<const QImage&>(method1), "preproc_method1");
  }

  seedFillTopBottomInPlace(image);
  if (dbg) {
    dbg->add(static_cast<const QImage&>(image), "preproc_method2");
  }

  // Now let's estimate, which of the methods is better for this case.

  // Take the difference between two methods.
  GrayImage diff(image);
  rasterOpGeneric(diff.data(), diff.stride(), diff.size(), method1.data(), method1.stride(),
                  [](auto& a, const auto& b) { a -= b; });
  if (dbg) {
    dbg->add(static_cast<const QImage&>(diff), "raw_diff");
  }

  // Approximate the difference using a polynomial function.
  // If it fits well into our data set, we consider the difference
  // to be caused by a shadow rather than a picture, and use method1.
  GrayImage approximated(PolynomialSurface(3, 3, diff).render(diff.size()));
  if (dbg) {
    dbg->add(static_cast<const QImage&>(approximated), "approx_diff");
  }
  // Now let's take the difference between the original difference
  // and approximated difference.
  rasterOpGeneric(diff.data(), diff.stride(), diff.size(), approximated.data(), approximated.stride(),
                  [](auto& a, const auto& b) {
                    if (a > b)
                      a -= b;
                    else
                      a = b - a;
                  });
  approximated = GrayImage();  // save memory.
  if (dbg) {
    dbg->add(static_cast<const QImage&>(diff), "raw_vs_approx_diff");
  }

  // Our final decision is like this:
  // If we have at least 1% of pixels that are greater than 10,
  // we consider that we have a picture rather than a shadow,
  // and use method2.

  int sum = 0;
  GrayscaleHistogram hist(static_cast<const QImage&>(diff));
  for (int i = kMaxGrayLevel; i > kDiffThreshold; --i) {
    sum += hist[i];
  }

  if (sum < kPicturePixelFraction * (diff.width() * diff.height())) {
    image = std::move(method1);
    if (dbg) {
      dbg->add(static_cast<const QImage&>(image), "use_method1");
    }
  } else {
    // image is already set to method2
    if (dbg) {
      dbg->add(static_cast<const QImage&>(image), "use_method2");
    }
  }
}  // morphologicalPreprocessingInPlace
}  // namespace

imageproc::PolynomialSurface estimateBackground(const GrayImage& input,
                                                const QPolygonF& areaToConsider,
                                                const TaskStatus& status,
                                                DebugImages* dbg) {
  QSize reducedSize(input.size());
  reducedSize.scale(kDownscaledDimension, kDownscaledDimension, Qt::KeepAspectRatio);
  GrayImage background(scaleToGray(GrayImage(input), reducedSize));
  if (dbg) {
    dbg->add(static_cast<const QImage&>(background), "downscaled");
  }

  status.throwIfCancelled();

  morphologicalPreprocessingInPlace(background, dbg);

  status.throwIfCancelled();

  const int width = background.width();
  const int height = background.height();

  const uint8_t* const bgData = background.data();
  const int bgStride = background.stride();

  BinaryImage mask(background.size(), BWColor::BLACK);

  if (!areaToConsider.isEmpty()) {
    QTransform xform;
    xform.scale(static_cast<double>(reducedSize.width()) / input.width(),
                static_cast<double>(reducedSize.height()) / input.height());
    PolygonRasterizer::fillExcept(mask, BWColor::WHITE, xform.map(areaToConsider), Qt::WindingFill);
  }

  if (dbg) {
    dbg->add(mask, "areaToConsider");
  }

  uint32_t* maskData = mask.data();
  int maskStride = mask.wordsPerLine();

  std::vector<uint8_t> line(std::max(width, height), 0);
  const uint32_t msb = uint32_t{ 1 } << kBitsPerWordMask;

  status.throwIfCancelled();

  // Smooth every horizontal line with a polynomial,
  // then mask pixels that became significantly lighter.
  for (int x = 0; x < width; ++x) {
    const auto ux = static_cast<unsigned int>(x);
    const uint32_t pixelMask = ~(msb >> (ux & kBitsPerWordMask));

    const int degree = 2;
    const PolynomialLine pl(degree, bgData + x, height, bgStride);
    pl.output(&line[0], height, 1);

    const uint8_t* pBg = bgData + x;
    uint32_t* pMask = maskData + (ux >> kBitsPerWordShift);
    for (int y = 0; y < height; ++y) {
      if (*pBg + kLighteningThreshold < line[y]) {
        *pMask &= pixelMask;
      }
      pBg += bgStride;
      pMask += maskStride;
    }
  }

  status.throwIfCancelled();
  // Smooth every vertical line with a polynomial,
  // then mask pixels that became significantly lighter.
  const uint8_t* bgLine = bgData;
  uint32_t* maskLine = maskData;
  for (int y = 0; y < height; ++y) {
    const int degree = 4;
    const PolynomialLine pl(degree, bgLine, width, 1);
    pl.output(&line[0], width, 1);

    for (int x = 0; x < width; ++x) {
      if (bgLine[x] + kLighteningThreshold < line[x]) {
        const auto ux = static_cast<unsigned int>(x);
        maskLine[ux >> kBitsPerWordShift] &= ~(msb >> (ux & kBitsPerWordMask));
      }
    }

    bgLine += bgStride;
    maskLine += maskStride;
  }

  if (dbg) {
    dbg->add(mask, "mask");
  }

  status.throwIfCancelled();

  mask = erodeBrick(mask, Brick(QSize(3, 3)));
  if (dbg) {
    dbg->add(mask, "eroded");
  }

  status.throwIfCancelled();

  // Update those because mask was overwritten.
  maskData = mask.data();
  maskStride = mask.wordsPerLine();
  // Check each horizontal line.  If it's mostly
  // white (ignored), then make it completely white.
  const auto uWidth = static_cast<unsigned int>(width);
  const unsigned int lastWordIdx = (uWidth - 1U) >> kBitsPerWordShift;
  const uint32_t lastWordMask = ~uint32_t{ 0 } << (kBitsPerWord - uWidth - (lastWordIdx << kBitsPerWordShift));
  maskLine = maskData;
  for (int y = 0; y < height; ++y, maskLine += maskStride) {
    int blackCount = 0;
    unsigned int i = 0;

    // Complete words.
    for (; i < lastWordIdx; ++i) {
      blackCount += countNonZeroBits(maskLine[i]);
    }

    // The last (possible incomplete) word.
    blackCount += countNonZeroBits(maskLine[i] & lastWordMask);

    if (blackCount < width / 4) {
      std::memset(maskLine, 0, (lastWordIdx + 1U) * sizeof(*maskLine));
    }
  }

  status.throwIfCancelled();
  // Check each vertical line.  If it's mostly
  // white (ignored), then make it completely white.
  for (int x = 0; x < width; ++x) {
    const auto ux = static_cast<unsigned int>(x);
    const uint32_t pixelMask = msb >> (ux & kBitsPerWordMask);
    uint32_t* pMask = maskData + (ux >> kBitsPerWordShift);
    int blackCount = 0;
    for (int y = 0; y < height; ++y) {
      if (*pMask & pixelMask) {
        ++blackCount;
      }
      pMask += maskStride;
    }
    if (blackCount < height / 4) {
      for (int y = height - 1; y >= 0; --y) {
        pMask -= maskStride;
        *pMask &= ~pixelMask;
      }
    }
  }

  if (dbg) {
    dbg->add(mask, "lines_extended");
  }

  status.throwIfCancelled();
  return { kSurfaceHorizontalDegree, kSurfaceVerticalDegree, background, mask };
}  // estimateBackground
