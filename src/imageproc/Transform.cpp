// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "Transform.h"

#include <QLineF>
#include <QPointF>
#include <QPolygonF>
#include <QRgb>
#include <QSizeF>
#include <QtNumeric>
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <new>
#include <stdexcept>

#include "ColorMixer.h"
#include "FlagOps.h"
#include "Grayscale.h"
#include "ImageBits.h"

namespace {
using namespace enumflags;
}


namespace imageproc {
namespace {
constexpr unsigned int kSubpixelShift{5U};
constexpr unsigned int kSubpixelScale{1U << kSubpixelShift};
constexpr unsigned int kSubpixelMask{kSubpixelScale - 1U};
constexpr unsigned int kSubpixelArea{kSubpixelScale * kSubpixelScale};
constexpr int kSubpixelScaleInt{static_cast<int>(kSubpixelScale)};
constexpr double kSubpixelScaleDouble{static_cast<double>(kSubpixelScale)};

// Floor division by 32 (equivalent to arithmetic right shift by 5 for all int values).
constexpr int floorDiv32(const int value) noexcept {
  return (value >= 0) ? static_cast<int>(static_cast<unsigned int>(value) >> kSubpixelShift)
                      : -static_cast<int>(static_cast<unsigned int>(-(value + 1)) >> kSubpixelShift) - 1;
}

// Floor division by 2 (equivalent to arithmetic right shift by 1 for all int values).
constexpr int floorDiv2(const int value) noexcept {
  return (value >= 0) ? (value / 2) : -((-value + 1) / 2);
}

// Euclidean remainder modulo 32 in [0, 31] (equivalent to (value & 31) in two's complement).
constexpr unsigned int mod32(const int value) noexcept {
  return static_cast<unsigned int>(value) & kSubpixelMask;
}

struct XLess {
  bool operator()(const QPointF& lhs, const QPointF& rhs) const { return lhs.x() < rhs.x(); }
};

struct YLess {
  bool operator()(const QPointF& lhs, const QPointF& rhs) const { return lhs.y() < rhs.y(); }
};

QSizeF calcSrcUnitSize(const QTransform& xform, const QSizeF& min) {
  constexpr double kHalf{0.5};
  // Imagine a rectangle of (0, 0, 1, 1), except we take
  // centers of its edges instead of its vertices.
  QPolygonF dstPoly;
  dstPoly.push_back(QPointF(kHalf, 0.0));
  dstPoly.push_back(QPointF(1.0, kHalf));
  dstPoly.push_back(QPointF(kHalf, 1.0));
  dstPoly.push_back(QPointF(0.0, kHalf));

  QPolygonF srcPoly(xform.map(dstPoly));
  std::ranges::sort(srcPoly, XLess());
  const double width = srcPoly.back().x() - srcPoly.front().x();
  std::ranges::sort(srcPoly, YLess());
  const double height = srcPoly.back().y() - srcPoly.front().y();

  const QSizeF min32(min * kSubpixelScaleDouble);
  return {std::max(min32.width(), width), std::max(min32.height(), height)};
}

template <typename StorageUnit, typename Mixer>
void transformGeneric(const StorageUnit* const srcData,
                      const int srcStride,
                      const QSize srcSize,
                      StorageUnit* const dstData,
                      const int dstStride,
                      const QTransform& xform,
                      const QRect& dstRect,
                      const StorageUnit outsideColor,
                      OutsidePixels::Flags outsideFlags,
                      const QSizeF& minMappingArea) {
  const int sw = srcSize.width();
  const int sh = srcSize.height();
  const int dw = dstRect.width();
  const int dh = dstRect.height();

  StorageUnit* dstLine = dstData;

  QTransform invXform;
  invXform.translate(dstRect.x(), dstRect.y());
  invXform *= xform.inverted();
  invXform *= QTransform().scale(kSubpixelScaleDouble, kSubpixelScaleDouble);

  // sx32 = dx*invXform.m11() + dy*invXform.m21() + invXform.dx();
  // sy32 = dy*invXform.m22() + dx*invXform.m12() + invXform.dy();

  const QSizeF src32UnitSize(calcSrcUnitSize(invXform, minMappingArea));
  const int src32UnitW = std::max<int>(1, qRound(src32UnitSize.width()));
  const int src32UnitH = std::max<int>(1, qRound(src32UnitSize.height()));

  for (int dy = 0; dy < dh; ++dy, dstLine += dstStride) {
    const double fDyCenter = dy + 0.5;
    const double fSx32Base = fDyCenter * invXform.m21() + invXform.dx();
    const double fSy32Base = fDyCenter * invXform.m22() + invXform.dy();

    for (int dx = 0; dx < dw; ++dx) {
      const double fDxCenter = dx + 0.5;
      const double fSx32Center = fSx32Base + fDxCenter * invXform.m11();
      const double fSy32Center = fSy32Base + fDxCenter * invXform.m12();
      int src32Left = static_cast<int>(fSx32Center) - (src32UnitW / 2);
      int src32Top = static_cast<int>(fSy32Center) - (src32UnitH / 2);
      int src32Right = src32Left + src32UnitW;
      int src32Bottom = src32Top + src32UnitH;
      int srcLeft = floorDiv32(src32Left);
      int srcRight = floorDiv32(src32Right - 1);  // inclusive
      int srcTop = floorDiv32(src32Top);
      int srcBottom = floorDiv32(src32Bottom - 1);  // inclusive
      assert(srcBottom >= srcTop);
      assert(srcRight >= srcLeft);

      if ((srcBottom < 0) || (srcRight < 0) || (srcLeft >= sw) || (srcTop >= sh)) {
        // Completely outside of src image.
        if (enumflags::has_flag(outsideFlags, OutsidePixels::Flags::COLOR)) {
          dstLine[dx] = outsideColor;
        } else {
          const int srcX = std::clamp(floorDiv2(srcLeft + srcRight), 0, sw - 1);
          const int srcY = std::clamp(floorDiv2(srcTop + srcBottom), 0, sh - 1);
          dstLine[dx] = srcData[static_cast<std::ptrdiff_t>(srcY) * srcStride + srcX];
        }
        continue;
      }

      unsigned backgroundArea = 0;

      if (srcTop < 0) {
        const unsigned topFraction = kSubpixelScale - mod32(src32Top);
        const unsigned horFraction = src32Right - src32Left;
        backgroundArea += topFraction * horFraction;
        const unsigned fullPixelsVer = -1 - srcTop;
        backgroundArea += horFraction * (fullPixelsVer << kSubpixelShift);
        srcTop = 0;
        src32Top = 0;
      }
      if (srcBottom >= sh) {
        const unsigned bottomFraction = src32Bottom - (srcBottom * kSubpixelScaleInt);
        const unsigned horFraction = src32Right - src32Left;
        backgroundArea += bottomFraction * horFraction;
        const unsigned fullPixelsVer = srcBottom - sh;
        backgroundArea += horFraction * (fullPixelsVer << kSubpixelShift);
        srcBottom = sh - 1;                   // inclusive
        src32Bottom = sh * kSubpixelScaleInt;  // exclusive
      }
      if (srcLeft < 0) {
        const unsigned leftFraction = kSubpixelScale - mod32(src32Left);
        const unsigned vertFraction = src32Bottom - src32Top;
        backgroundArea += leftFraction * vertFraction;
        const unsigned fullPixelsHor = -1 - srcLeft;
        backgroundArea += vertFraction * (fullPixelsHor << kSubpixelShift);
        srcLeft = 0;
        src32Left = 0;
      }
      if (srcRight >= sw) {
        const unsigned rightFraction = src32Right - (srcRight * kSubpixelScaleInt);
        const unsigned vertFraction = src32Bottom - src32Top;
        backgroundArea += rightFraction * vertFraction;
        const unsigned fullPixelsHor = srcRight - sw;
        backgroundArea += vertFraction * (fullPixelsHor << kSubpixelShift);
        srcRight = sw - 1;                   // inclusive
        src32Right = sw * kSubpixelScaleInt;  // exclusive
      }
      assert(srcBottom >= srcTop);
      assert(srcRight >= srcLeft);

      Mixer mixer;
      if (enumflags::has_flag(outsideFlags, OutsidePixels::Flags::WEAK)) {
        backgroundArea = 0;
      } else {
        assert(enumflags::has_flag(outsideFlags, OutsidePixels::Flags::COLOR));
        mixer.add(outsideColor, backgroundArea);
      }

      const unsigned leftFraction = kSubpixelScale - mod32(src32Left);
      const unsigned topFraction = kSubpixelScale - mod32(src32Top);
      const unsigned rightFraction = src32Right - (srcRight * kSubpixelScaleInt);
      const unsigned bottomFraction = src32Bottom - (srcBottom * kSubpixelScaleInt);

      assert(leftFraction + rightFraction + (srcRight - srcLeft - 1) * kSubpixelScaleInt
             == static_cast<unsigned>(src32Right - src32Left));
      assert(topFraction + bottomFraction + (srcBottom - srcTop - 1) * kSubpixelScaleInt
             == static_cast<unsigned>(src32Bottom - src32Top));

      const unsigned srcArea = (src32Bottom - src32Top) * (src32Right - src32Left);
      if (srcArea == 0) {
        if (enumflags::has_flag(outsideFlags, OutsidePixels::Flags::COLOR)) {
          dstLine[dx] = outsideColor;
        } else {
          const int srcX = std::clamp(floorDiv2(srcLeft + srcRight), 0, sw - 1);
          const int srcY = std::clamp(floorDiv2(srcTop + srcBottom), 0, sh - 1);
          dstLine[dx] = srcData[static_cast<std::ptrdiff_t>(srcY) * srcStride + srcX];
        }
        continue;
      }

      const StorageUnit* srcLine = &srcData[static_cast<std::ptrdiff_t>(srcTop) * srcStride];

      if (srcTop == srcBottom) {
        if (srcLeft == srcRight) {
          // dst pixel maps to a single src pixel
          const StorageUnit c = srcLine[srcLeft];
          if (backgroundArea == 0) {
            // common case optimization
            dstLine[dx] = c;
            continue;
          }
          mixer.add(c, srcArea);
        } else {
          // dst pixel maps to a horizontal line of src pixels
          const unsigned vertFraction = src32Bottom - src32Top;
          const unsigned leftArea = vertFraction * leftFraction;
          const unsigned middleArea = vertFraction << kSubpixelShift;
          const unsigned rightArea = vertFraction * rightFraction;

          mixer.add(srcLine[srcLeft], leftArea);

          for (int sx = srcLeft + 1; sx < srcRight; ++sx) {
            mixer.add(srcLine[sx], middleArea);
          }

          mixer.add(srcLine[srcRight], rightArea);
        }
      } else if (srcLeft == srcRight) {
        // dst pixel maps to a vertical line of src pixels
        const unsigned horFraction = src32Right - src32Left;
        const unsigned topArea = horFraction * topFraction;
        const unsigned middleArea = horFraction << kSubpixelShift;
        const unsigned bottomArea = horFraction * bottomFraction;

        srcLine += srcLeft;
        mixer.add(*srcLine, topArea);

        srcLine += srcStride;

        for (int sy = srcTop + 1; sy < srcBottom; ++sy) {
          mixer.add(*srcLine, middleArea);
          srcLine += srcStride;
        }

        mixer.add(*srcLine, bottomArea);
      } else {
        // dst pixel maps to a block of src pixels
        const unsigned topArea = topFraction << kSubpixelShift;
        const unsigned bottomArea = bottomFraction << kSubpixelShift;
        const unsigned leftArea = leftFraction << kSubpixelShift;
        const unsigned rightArea = rightFraction << kSubpixelShift;
        const unsigned topleftArea = topFraction * leftFraction;
        const unsigned toprightArea = topFraction * rightFraction;
        const unsigned bottomleftArea = bottomFraction * leftFraction;
        const unsigned bottomrightArea = bottomFraction * rightFraction;

        // process the top-left corner
        mixer.add(srcLine[srcLeft], topleftArea);

        // process the top line (without corners)
        for (int sx = srcLeft + 1; sx < srcRight; ++sx) {
          mixer.add(srcLine[sx], topArea);
        }

        // process the top-right corner
        mixer.add(srcLine[srcRight], toprightArea);

        srcLine += srcStride;
        // process middle lines
        for (int sy = srcTop + 1; sy < srcBottom; ++sy) {
          mixer.add(srcLine[srcLeft], leftArea);

          for (int sx = srcLeft + 1; sx < srcRight; ++sx) {
            mixer.add(srcLine[sx], kSubpixelArea);
          }

          mixer.add(srcLine[srcRight], rightArea);

          srcLine += srcStride;
        }

        // process bottom-left corner
        mixer.add(srcLine[srcLeft], bottomleftArea);

        // process the bottom line (without corners)
        for (int sx = srcLeft + 1; sx < srcRight; ++sx) {
          mixer.add(srcLine[sx], bottomArea);
        }

        // process the bottom-right corner
        mixer.add(srcLine[srcRight], bottomrightArea);
      }

      dstLine[dx] = mixer.mix(srcArea + backgroundArea);
    }
  }
}  // transformGeneric

template <typename ImageT>
void fixDpiInPlace(ImageT& dst, const QImage& src, const QTransform& xform) {
  const QLineF horLine(0, 0, src.dotsPerMeterX(), 0);
  const QLineF verLine(0, 0, 0, src.dotsPerMeterY());
  dst.setDotsPerMeterX(qRound(xform.map(horLine).length()));
  dst.setDotsPerMeterY(qRound(xform.map(verLine).length()));
}
}  // namespace

QImage transform(const QImage& src,
                 const QTransform& xform,
                 const QRect& dstRect,
                 const OutsidePixels outsidePixels,
                 const QSizeF& minMappingArea) {
  if (src.isNull() || dstRect.isEmpty()) {
    return {};
  }
  if (!xform.isAffine()) {
    throw std::invalid_argument("transform: only affine transformations are supported");
  }
  if (!dstRect.isValid()) {
    throw std::invalid_argument("transform: dstRect is invalid");
  }

  constexpr int kOpaqueAlpha{0xff};
  const auto isOpaqueGray = [](QRgb rgba) {
    return qAlpha(rgba) == kOpaqueAlpha && qRed(rgba) == qBlue(rgba) && qRed(rgba) == qGreen(rgba);
  };
  const auto throwBadAllocIfNull = [](const QImage& image) {
    if (image.isNull()) {
      throw std::bad_alloc();
    }
  };
  switch (src.format()) {
    case QImage::Format_Invalid:
      return {};
    case QImage::Format_Indexed8:
    case QImage::Format_Mono:
    case QImage::Format_MonoLSB:
      if (src.allGray() && isOpaqueGray(outsidePixels.rgba())) {
        // The palette of src may be non-standard, so we create a GrayImage,
        // which is guaranteed to have a standard palette.
        GrayImage graySrc(src);
        GrayImage grayDst(dstRect.size());
        using AccumType = uint32_t;
        transformGeneric<uint8_t, GrayColorMixer<AccumType>>(
            graySrc.data(), graySrc.stride(), src.size(), grayDst.data(), grayDst.stride(), xform, dstRect,
            outsidePixels.grayLevel(), outsidePixels.flags(), minMappingArea);

        fixDpiInPlace(grayDst, src, xform);
        return static_cast<const QImage&>(grayDst);
      }
      // fall through
    default:
      if (!src.hasAlphaChannel() && (qAlpha(outsidePixels.rgba()) == kOpaqueAlpha)) {
        const QImage srcRgb32(src.convertToFormat(QImage::Format_RGB32));
        throwBadAllocIfNull(srcRgb32);
        QImage dst(dstRect.size(), QImage::Format_RGB32);
        throwBadAllocIfNull(dst);

        using AccumType = uint32_t;
        transformGeneric<uint32_t, RgbColorMixer<AccumType>>(
            pixelData<uint32_t>(srcRgb32), srcRgb32.bytesPerLine() / 4, srcRgb32.size(),
            pixelData<uint32_t>(dst), dst.bytesPerLine() / 4, xform, dstRect, outsidePixels.rgb(),
            outsidePixels.flags(), minMappingArea);

        fixDpiInPlace(dst, src, xform);
        return dst;
      } else {
        const QImage srcArgb32(src.convertToFormat(QImage::Format_ARGB32));
        throwBadAllocIfNull(srcArgb32);
        QImage dst(dstRect.size(), QImage::Format_ARGB32);
        throwBadAllocIfNull(dst);

        using AccumType = float;
        transformGeneric<uint32_t, ArgbColorMixer<AccumType>>(
            pixelData<uint32_t>(srcArgb32), srcArgb32.bytesPerLine() / 4, srcArgb32.size(),
            pixelData<uint32_t>(dst), dst.bytesPerLine() / 4, xform, dstRect, outsidePixels.rgba(),
            outsidePixels.flags(), minMappingArea);

        fixDpiInPlace(dst, src, xform);
        return dst;
      }
  }
}  // transform

GrayImage transformToGray(const QImage& src,
                          const QTransform& xform,
                          const QRect& dstRect,
                          const OutsidePixels outsidePixels,
                          const QSizeF& minMappingArea) {
  if (src.isNull() || dstRect.isEmpty()) {
    return GrayImage();
  }
  if (!xform.isAffine()) {
    throw std::invalid_argument("transformToGray: only affine transformations are supported");
  }
  if (!dstRect.isValid()) {
    throw std::invalid_argument("transformToGray: dstRect is invalid");
  }

  const GrayImage graySrc(src);
  GrayImage dst(dstRect.size());

  using AccumType = unsigned;
  transformGeneric<uint8_t, GrayColorMixer<AccumType>>(graySrc.data(), graySrc.stride(), graySrc.size(), dst.data(),
                                                       dst.stride(), xform, dstRect, outsidePixels.grayLevel(),
                                                       outsidePixels.flags(), minMappingArea);

  fixDpiInPlace(dst, src, xform);
  return dst;
}
}  // namespace imageproc
