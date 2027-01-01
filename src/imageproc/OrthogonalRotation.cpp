// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "OrthogonalRotation.h"

#include <QRect>

#include <cstddef>
#include <cstdint>
#include <stdexcept>

#include "BWColor.h"
#include "BinaryImage.h"
#include "RasterOp.h"

namespace imageproc {
namespace {
constexpr int kBitsPerWord = 32;
constexpr unsigned kMsbShift = 31U;
constexpr int kDeg90 = 90;
constexpr int kDeg180 = 180;
constexpr int kDeg270 = 270;
constexpr int kDeg360 = 360;

inline std::uint32_t mask(int x) {
  return (std::uint32_t{1} << kMsbShift) >> static_cast<unsigned>(x % kBitsPerWord);
}

BinaryImage rotate0(const BinaryImage& src, const QRect& srcRect) {
  if (srcRect == src.rect()) {
    return src;
  }

  BinaryImage dst(srcRect.width(), srcRect.height());
  rasterOp<RopSrc>(dst, dst.rect(), src, srcRect.topLeft());
  return dst;
}

BinaryImage rotate90(const BinaryImage& src, const QRect& srcRect) {
  const int dstW = srcRect.height();
  const int dstH = srcRect.width();
  BinaryImage dst(dstW, dstH);
  dst.fill(BWColor::WHITE);
  const int srcWpl = src.wordsPerLine();
  const int dstWpl = dst.wordsPerLine();
  const std::uint32_t* const srcData = src.data() + static_cast<std::ptrdiff_t>(srcRect.bottom()) * srcWpl;
  std::uint32_t* dstLine = dst.data();

  /*
   *   dst
   *  ----->
   * ^
   * | src
   * |
   */

  for (int dstY = 0; dstY < dstH; ++dstY) {
    const int srcX = srcRect.left() + dstY;
    const std::uint32_t* srcPword = srcData + srcX / kBitsPerWord;
    const std::uint32_t srcMask = mask(srcX);

    for (int dstX = 0; dstX < dstW; ++dstX) {
      if ((*srcPword & srcMask) != 0U) {
        dstLine[dstX / kBitsPerWord] |= mask(dstX);
      }
      srcPword -= srcWpl;
    }

    dstLine += dstWpl;
  }
  return dst;
}

BinaryImage rotate180(const BinaryImage& src, const QRect& srcRect) {
  const int dstW = srcRect.width();
  const int dstH = srcRect.height();
  BinaryImage dst(dstW, dstH);
  dst.fill(BWColor::WHITE);
  const int srcWpl = src.wordsPerLine();
  const int dstWpl = dst.wordsPerLine();
  const std::uint32_t* srcLine = src.data() + static_cast<std::ptrdiff_t>(srcRect.bottom()) * srcWpl;
  std::uint32_t* dstLine = dst.data();

  /*
   *  dst
   * ----->
   * <-----
   *  src
   */

  for (int dstY = 0; dstY < dstH; ++dstY) {
    int srcX = srcRect.right();
    for (int dstX = 0; dstX < dstW; --srcX, ++dstX) {
      if ((srcLine[srcX / kBitsPerWord] & mask(srcX)) != 0U) {
        dstLine[dstX / kBitsPerWord] |= mask(dstX);
      }
    }

    srcLine -= srcWpl;
    dstLine += dstWpl;
  }
  return dst;
}

BinaryImage rotate270(const BinaryImage& src, const QRect& srcRect) {
  const int dstW = srcRect.height();
  const int dstH = srcRect.width();
  BinaryImage dst(dstW, dstH);
  dst.fill(BWColor::WHITE);
  const int srcWpl = src.wordsPerLine();
  const int dstWpl = dst.wordsPerLine();
  const std::uint32_t* const srcData = src.data() + static_cast<std::ptrdiff_t>(srcRect.top()) * srcWpl;
  std::uint32_t* dstLine = dst.data();

  /*
   *  dst
   * ----->
   *       |
   *   src |
   *       v
   */

  for (int dstY = 0; dstY < dstH; ++dstY) {
    const int srcX = srcRect.right() - dstY;
    const std::uint32_t* srcPword = srcData + srcX / kBitsPerWord;
    const std::uint32_t srcMask = mask(srcX);

    for (int dstX = 0; dstX < dstW; ++dstX) {
      if ((*srcPword & srcMask) != 0U) {
        dstLine[dstX / kBitsPerWord] |= mask(dstX);
      }
      srcPword += srcWpl;
    }

    dstLine += dstWpl;
  }
  return dst;
}
}  // namespace

BinaryImage orthogonalRotation(const BinaryImage& src, const QRect& srcRect, const int degrees) {
  if (src.isNull() || srcRect.isNull()) {
    return {};
  }

  if (srcRect.intersected(src.rect()) != srcRect) {
    throw std::invalid_argument("orthogonalRotation: invalid srcRect");
  }

  switch (degrees % kDeg360) {
    case 0:
      return rotate0(src, srcRect);
    case kDeg90:
    case -kDeg270:
      return rotate90(src, srcRect);
    case kDeg180:
    case -kDeg180:
      return rotate180(src, srcRect);
    case kDeg270:
    case -kDeg90:
      return rotate270(src, srcRect);
    default:
      throw std::invalid_argument("orthogonalRotation: invalid angle");
  }
}

BinaryImage orthogonalRotation(const BinaryImage& src, const int degrees) {
  return orthogonalRotation(src, src.rect(), degrees);
}
}  // namespace imageproc
