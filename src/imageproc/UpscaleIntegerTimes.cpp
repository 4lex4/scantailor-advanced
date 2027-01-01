// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "UpscaleIntegerTimes.h"

#include <QRect>
#include <QSize>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>

#include "BWColor.h"
#include "BinaryImage.h"

namespace imageproc {
namespace {
constexpr int kBitsPerWord = 32;
constexpr unsigned kWordShift = 5U;
constexpr unsigned kWordMask = 31U;

inline std::uint32_t multiplyBit(std::uint32_t bit, int times) {
  return (std::uint32_t{0} - bit) >> static_cast<unsigned>(kBitsPerWord - times);
}

void expandImpl(BinaryImage& dst, const BinaryImage& src, const int xscale, const int yscale) {
  const int sw = src.width();
  const int sh = src.height();

  const int srcWpl = src.wordsPerLine();
  const int dstWpl = dst.wordsPerLine();

  const std::uint32_t* srcLine = src.data();
  std::uint32_t* dstLine = dst.data();

  for (int sy = 0; sy < sh; ++sy, srcLine += srcWpl) {
    std::uint32_t dstWord = 0;
    int dstBitsRemaining = kBitsPerWord;
    int di = 0;

    for (int sx = 0; sx < sw; ++sx) {
      const auto usx = static_cast<unsigned>(sx);
      const std::uint32_t srcWord = srcLine[usx >> kWordShift];
      const unsigned srcBit = kWordMask - (usx & kWordMask);
      const std::uint32_t bit = (srcWord >> srcBit) & std::uint32_t{1};
      int todo = xscale;

      while (dstBitsRemaining <= todo) {
        dstWord |= multiplyBit(bit, dstBitsRemaining);
        dstLine[di++] = dstWord;
        todo -= dstBitsRemaining;
        dstBitsRemaining = kBitsPerWord;
        dstWord = 0;
      }
      if (todo > 0) {
        dstBitsRemaining -= todo;
        dstWord |= multiplyBit(bit, todo) << static_cast<unsigned>(dstBitsRemaining);
      }
    }

    if (dstBitsRemaining != kBitsPerWord) {
      dstLine[di] = dstWord;
    }

    const std::uint32_t* firstDstLine = dstLine;
    dstLine += dstWpl;
    for (int line = 1; line < yscale; ++line, dstLine += dstWpl) {
      std::memcpy(dstLine, firstDstLine, static_cast<std::size_t>(dstWpl) * sizeof(std::uint32_t));
    }
  }
}  // expandImpl
}  // namespace

BinaryImage upscaleIntegerTimes(const BinaryImage& src, const int xscale, const int yscale) {
  if (src.isNull() || ((xscale == 1) && (yscale == 1))) {
    return src;
  }

  if ((xscale < 0) || (yscale < 0)) {
    throw std::runtime_error("upscaleIntegerTimes: scaling factors can't be negative");
  }

  BinaryImage dst(src.width() * xscale, src.height() * yscale);
  expandImpl(dst, src, xscale, yscale);
  return dst;
}

BinaryImage upscaleIntegerTimes(const BinaryImage& src, const QSize& dstSize, const BWColor padding) {
  if (src.isNull()) {
    BinaryImage dst(dstSize);
    dst.fill(padding);
    return dst;
  }

  const int xscale = dstSize.width() / src.width();
  const int yscale = dstSize.height() / src.height();
  if ((xscale < 1) || (yscale < 1)) {
    throw std::invalid_argument("upscaleIntegerTimes: bad dstSize");
  }

  BinaryImage dst(dstSize);
  expandImpl(dst, src, xscale, yscale);
  const QRect rect(0, 0, src.width() * xscale, src.height() * yscale);
  dst.fillExcept(rect, padding);
  return dst;
}
}  // namespace imageproc
