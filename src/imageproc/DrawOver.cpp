// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "DrawOver.h"

#include <QImage>
#include <QRect>

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>

#include "BinaryImage.h"
#include "RasterOp.h"

namespace imageproc {
void drawOver(QImage& dst, const QRect& dstRect, const QImage& src, const QRect& srcRect) {
  constexpr int kBitsPerByte = 8;

  if (srcRect.size() != dstRect.size()) {
    throw std::invalid_argument("drawOver: source and destination areas have different sizes");
  }
  if (dst.format() != src.format()) {
    throw std::invalid_argument("drawOver: source and destination have different formats");
  }
  if (dstRect.intersected(dst.rect()) != dstRect) {
    throw std::invalid_argument("drawOver: destination area exceeds the image");
  }
  if (srcRect.intersected(src.rect()) != srcRect) {
    throw std::invalid_argument("drawOver: source area exceeds the image");
  }

  std::uint8_t* dstLine = dst.bits();
  const int dstBpl = dst.bytesPerLine();

  const std::uint8_t* srcLine = src.bits();
  const int srcBpl = src.bytesPerLine();

  const int depth = src.depth();
  assert(dst.depth() == depth);

  if (depth == 1) {
    // Slow but simple.
    BinaryImage dstBin(dst);
    const BinaryImage srcBin(src);
    rasterOp<RopSrc>(dstBin, dstRect, srcBin, srcRect.topLeft());
    dst = dstBin.toQImage().convertToFormat(dst.format());
    return;
  }

  const int stripeBytes = srcRect.width() * depth / kBitsPerByte;
  dstLine += static_cast<std::ptrdiff_t>(dstBpl) * dstRect.top()
             + static_cast<std::ptrdiff_t>(dstRect.left()) * depth / kBitsPerByte;
  srcLine += static_cast<std::ptrdiff_t>(srcBpl) * srcRect.top()
             + static_cast<std::ptrdiff_t>(srcRect.left()) * depth / kBitsPerByte;

  for (int i = srcRect.height(); i > 0; --i) {
    std::memcpy(dstLine, srcLine, static_cast<std::size_t>(stripeBytes));
    dstLine += dstBpl;
    srcLine += srcBpl;
  }
}  // drawOver
}  // namespace imageproc
