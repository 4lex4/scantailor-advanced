// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "Scale.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

#include "GrayImage.h"

namespace imageproc {
namespace {
constexpr unsigned int kSubpixelShift{5U};
constexpr unsigned int kSubpixelScale{1U << kSubpixelShift};
constexpr unsigned int kSubpixelMask{kSubpixelScale - 1U};
constexpr unsigned int kSubpixelAreaShift{kSubpixelShift * 2U};

/**
 * This is an optimized implementation for the case when every destination
 * pixel maps exactly to a M x N block of source pixels.
 */
GrayImage scaleDownIntGrayToGray(const GrayImage& src, const QSize& dstSize) {
  const int sw = src.width();
  const int sh = src.height();
  const int dw = dstSize.width();
  const int dh = dstSize.height();

  const int xscale = sw / dw;
  const int yscale = sh / dh;
  const auto totalArea = static_cast<unsigned int>(xscale * yscale);

  GrayImage dst(dstSize);

  const uint8_t* srcLine = src.data();
  uint8_t* dstLine = dst.data();
  const int srcStride = src.stride();
  const int srcStrideScaled = srcStride * yscale;
  const int dstStride = dst.stride();

  int sy = 0;
  int dy = 0;
  for (; dy < dh; ++dy, sy += yscale) {
    int sx = 0;
    int dx = 0;
    for (; dx < dw; ++dx, sx += xscale) {
      unsigned grayLevel = 0;
      const uint8_t* psrc = srcLine + sx;

      for (int i = 0; i < yscale; ++i, psrc += srcStride) {
        for (int j = 0; j < xscale; ++j) {
          grayLevel += psrc[j];
        }
      }

      const unsigned pixValue = (grayLevel + (totalArea >> 1U)) / totalArea;
      assert(pixValue < 256);
      dstLine[dx] = static_cast<uint8_t>(pixValue);
    }

    srcLine += srcStrideScaled;
    dstLine += dstStride;
  }
  return dst;
}  // scaleDownIntGrayToGray

/**
 * This is an optimized implementation for the case when every destination
 * pixel maps to a single source pixel (possibly to a part of it).
 */
GrayImage scaleUpIntGrayToGray(const GrayImage& src, const QSize& dstSize) {
  const int sw = src.width();
  const int sh = src.height();
  const int dw = dstSize.width();
  const int dh = dstSize.height();

  const int xscale = dw / sw;
  const int yscale = dh / sh;

  GrayImage dst(dstSize);

  const uint8_t* srcLine = src.data();
  uint8_t* dstLine = dst.data();
  const int srcStride = src.stride();
  const int dstStride = dst.stride();
  const int dstStrideScaled = dstStride * yscale;

  int sy = 0;
  int dy = 0;
  for (; dy < dh; ++sy, dy += xscale) {
    int sx = 0;
    int dx = 0;

    for (; dx < dw; ++sx, dx += xscale) {
      uint8_t* pdst = dstLine + dx;

      for (int i = 0; i < yscale; ++i, pdst += dstStride) {
        for (int j = 0; j < xscale; ++j) {
          pdst[j] = srcLine[sx];
        }
      }
    }

    srcLine += srcStride;
    dstLine += dstStrideScaled;
  }
  return dst;
}  // scaleUpIntGrayToGray

/**
 * This function is used to calculate the ratio for going
 * from \p dst to \p src multiplied by 32, so that
 * \code
 * int(ratio * (dst_limit - 1)) / 32 < src_limit - 1
 * \endcode
 */
double calc32xRatio1(const int dst, const int src) {
  assert(dst > 0);
  assert(src > 0);

  constexpr int kScale{static_cast<int>(kSubpixelScale)};
  int src32 = src * kScale;
  double ratio = static_cast<double>(src32) / dst;
  while (static_cast<int>(ratio * (dst - 1)) >= (src - 1) * kScale) {
    --src32;
    ratio = static_cast<double>(src32) / dst;
  }
  return ratio;
}

/**
 * This is an optimized implementation for the case when
 * the destination image is larger than the source image both
 * horizontally and vertically.
 */
GrayImage scaleUpGrayToGray(const GrayImage& src, const QSize& dstSize) {
  const int sw = src.width();
  const int sh = src.height();
  const int dw = dstSize.width();
  const int dh = dstSize.height();

  const double dx2sx32 = calc32xRatio1(dw, sw);
  const double dy2sy32 = calc32xRatio1(dh, sh);

  GrayImage dst(dstSize);

  const uint8_t* const srcData = src.data();
  uint8_t* dstLine = dst.data();
  const int srcStride = src.stride();
  const int dstStride = dst.stride();

  for (int dy = 0; dy < dh; ++dy, dstLine += dstStride) {
    const auto sy32 = static_cast<unsigned int>(dy * dy2sy32);
    const int sy = static_cast<int>(sy32 >> kSubpixelShift);
    const unsigned topFraction = kSubpixelScale - (sy32 & kSubpixelMask);
    const unsigned bottomFraction = sy32 & kSubpixelMask;
    assert(sy + 1 < sh);  // calc32xRatio1() ensures that.
    const uint8_t* srcLine = srcData + static_cast<std::ptrdiff_t>(sy) * srcStride;

    for (int dx = 0; dx < dw; ++dx) {
      const auto sx32 = static_cast<unsigned int>(dx * dx2sx32);
      const int sx = static_cast<int>(sx32 >> kSubpixelShift);
      const unsigned leftFraction = kSubpixelScale - (sx32 & kSubpixelMask);
      const unsigned rightFraction = sx32 & kSubpixelMask;
      assert(sx + 1 < sw);  // calc32xRatio1() ensures that.
      unsigned grayLevel = 0;

      const uint8_t* psrc = srcLine + sx;
      grayLevel += *psrc * leftFraction * topFraction;
      ++psrc;
      grayLevel += *psrc * rightFraction * topFraction;
      psrc += srcStride;
      grayLevel += *psrc * rightFraction * bottomFraction;
      --psrc;
      grayLevel += *psrc * leftFraction * bottomFraction;

      constexpr unsigned totalArea{kSubpixelScale * kSubpixelScale};
      const unsigned pixValue = (grayLevel + (totalArea >> 1U)) / totalArea;
      assert(pixValue < 256);
      dstLine[dx] = static_cast<uint8_t>(pixValue);
    }
  }
  return dst;
}  // scaleUpGrayToGray

/**
 * This function is used to calculate the ratio for going
 * from \p dst to \p src multiplied by 32, so that
 * \code
 * (int(ratio * dst_limit) - 1) / 32 < src_limit
 * \endcode
 */
double calc32xRatio2(const int dst, const int src) {
  assert(dst > 0);
  assert(src > 0);

  constexpr int kScale{static_cast<int>(kSubpixelScale)};
  int src32 = src * kScale;
  double ratio = static_cast<double>(src32) / dst;
  while (static_cast<int>(ratio * dst) - 1 >= src * kScale) {
    --src32;
    ratio = static_cast<double>(src32) / dst;
  }
  return ratio;
}

/**
 * This is a generic implementation of the scaling algorithm.
 */
GrayImage scaleGrayToGray(const GrayImage& src, const QSize& dstSize) {
  const int sw = src.width();
  const int sh = src.height();
  const int dw = dstSize.width();
  const int dh = dstSize.height();

  // Try versions optimized for a particular case.
  if ((sw == dw) && (sh == dh)) {
    return src;
  } else if ((sw % dw == 0) && (sh % dh == 0)) {
    return scaleDownIntGrayToGray(src, dstSize);
  } else if ((dw % sw == 0) && (dh % sh == 0)) {
    return scaleUpIntGrayToGray(src, dstSize);
  } else if ((dw > sw) && (dh > sh)) {
    return scaleUpGrayToGray(src, dstSize);
  }

  const double dx2sx32 = calc32xRatio2(dw, sw);
  const double dy2sy32 = calc32xRatio2(dh, sh);

  GrayImage dst(dstSize);

  const uint8_t* const srcData = src.data();
  uint8_t* dstLine = dst.data();
  const int srcStride = src.stride();
  const int dstStride = dst.stride();

  unsigned int sy32bottom{0};
  for (int dy1 = 1; dy1 <= dh; ++dy1, dstLine += dstStride) {
    const unsigned int sy32top = sy32bottom;
    sy32bottom = static_cast<unsigned int>(dy1 * dy2sy32);
    const int sytop = static_cast<int>(sy32top >> kSubpixelShift);
    const int sybottom = static_cast<int>((sy32bottom - 1U) >> kSubpixelShift);
    const unsigned topFraction = kSubpixelScale - (sy32top & kSubpixelMask);
    const unsigned bottomFraction = sy32bottom - (static_cast<unsigned int>(sybottom) << kSubpixelShift);
    assert(sybottom < sh);  // calc32xRatio2() ensures that.
    const unsigned topArea = topFraction << kSubpixelShift;
    const unsigned bottomArea = bottomFraction << kSubpixelShift;

    const uint8_t* const srcLineConst = srcData + static_cast<std::ptrdiff_t>(sytop) * srcStride;

    unsigned int sx32right{0};
    for (int dx = 0; dx < dw; ++dx) {
      const unsigned int sx32left = sx32right;
      sx32right = static_cast<unsigned int>((dx + 1) * dx2sx32);
      const int sxleft = static_cast<int>(sx32left >> kSubpixelShift);
      const int sxright = static_cast<int>((sx32right - 1U) >> kSubpixelShift);
      const unsigned leftFraction = kSubpixelScale - (sx32left & kSubpixelMask);
      const unsigned rightFraction = sx32right - (static_cast<unsigned int>(sxright) << kSubpixelShift);
      assert(sxright < sw);  // calc32xRatio2() ensures that.
      const uint8_t* srcLine = srcLineConst;
      unsigned grayLevel = 0;

      if (sytop == sybottom) {
        if (sxleft == sxright) {
          // dst pixel maps to a single src pixel
          dstLine[dx] = srcLine[sxleft];
          continue;
        } else {
          // dst pixel maps to a horizontal line of src pixels
          const unsigned vertFraction = sy32bottom - sy32top;
          const unsigned leftArea = vertFraction * leftFraction;
          const unsigned middleArea = vertFraction << kSubpixelShift;
          const unsigned rightArea = vertFraction * rightFraction;

          grayLevel += srcLine[sxleft] * leftArea;

          for (int sx = sxleft + 1; sx < sxright; ++sx) {
            grayLevel += srcLine[sx] * middleArea;
          }

          grayLevel += srcLine[sxright] * rightArea;
        }
      } else if (sxleft == sxright) {
        // dst pixel maps to a vertical line of src pixels
        const unsigned horFraction = sx32right - sx32left;
        const unsigned topArea = horFraction * topFraction;
        const unsigned middleArea = horFraction << kSubpixelShift;
        const unsigned bottomArea = horFraction * bottomFraction;

        grayLevel += srcLine[sxleft] * topArea;

        srcLine += srcStride;

        for (int sy = sytop + 1; sy < sybottom; ++sy) {
          grayLevel += srcLine[sxleft] * middleArea;
          srcLine += srcStride;
        }

        grayLevel += srcLine[sxleft] * bottomArea;
      } else {
        // dst pixel maps to a block of src pixels
        const unsigned leftArea = leftFraction << kSubpixelShift;
        const unsigned rightArea = rightFraction << kSubpixelShift;
        const unsigned topleftArea = topFraction * leftFraction;
        const unsigned toprightArea = topFraction * rightFraction;
        const unsigned bottomleftArea = bottomFraction * leftFraction;
        const unsigned bottomrightArea = bottomFraction * rightFraction;

        // process the top-left corner
        grayLevel += srcLine[sxleft] * topleftArea;

        // process the top line (without corners)
        for (int sx = sxleft + 1; sx < sxright; ++sx) {
          grayLevel += srcLine[sx] * topArea;
        }

        // process the top-right corner
        grayLevel += srcLine[sxright] * toprightArea;

        srcLine += srcStride;
        // process middle lines
        for (int sy = sytop + 1; sy < sybottom; ++sy) {
          grayLevel += srcLine[sxleft] * leftArea;

          for (int sx = sxleft + 1; sx < sxright; ++sx) {
            grayLevel += static_cast<unsigned int>(srcLine[sx]) << kSubpixelAreaShift;
          }

          grayLevel += srcLine[sxright] * rightArea;

          srcLine += srcStride;
        }

        // process bottom-left corner
        grayLevel += srcLine[sxleft] * bottomleftArea;

        // process the bottom line (without corners)
        for (int sx = sxleft + 1; sx < sxright; ++sx) {
          grayLevel += srcLine[sx] * bottomArea;
        }
        // process the bottom-right corner
        grayLevel += srcLine[sxright] * bottomrightArea;
      }

      const unsigned totalArea = (sy32bottom - sy32top) * (sx32right - sx32left);
      const unsigned pixValue = (grayLevel + (totalArea >> 1U)) / totalArea;
      assert(pixValue < 256);
      dstLine[dx] = static_cast<uint8_t>(pixValue);
    }
  }
  return dst;
}  // scaleGrayToGray
}  // anonymous namespace

GrayImage scaleToGray(const GrayImage& src, const QSize& dstSize) {
  if (src.isNull()) {
    return src;
  }

  if (!dstSize.isValid()) {
    throw std::invalid_argument("scaleToGray: dstSize is invalid");
  }

  if (dstSize.isEmpty()) {
    return GrayImage();
  }
  return scaleGrayToGray(src, dstSize);
}
}  // namespace imageproc