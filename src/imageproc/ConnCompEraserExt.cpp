// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ConnCompEraserExt.h"

#include <QRect>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "BinaryImage.h"
#include "ConnComp.h"
#include "Connectivity.h"
#include "RasterOp.h"

namespace imageproc {
namespace {
constexpr int kBitsPerWord = 32;
constexpr int kWordRemainder = 31;
constexpr unsigned kWordShift = 5U;
}  // namespace

ConnCompEraserExt::ConnCompEraserExt(const BinaryImage& image, const Connectivity conn)
    : m_eraser(image, conn), m_lastImage(image) {}

ConnComp ConnCompEraserExt::nextConnComp() {
  if (!m_lastCC.isNull()) {
    // Propagate the changes from m_eraser.image() to m_lastImage.
    // We could copy the whole image, but instead we copy just
    // the affected area, extending it to word boundries.
    const QRect& rect = m_lastCC.rect();
    const BinaryImage& src = m_eraser.image();
    const auto srcWpl = static_cast<std::size_t>(src.wordsPerLine());
    const auto dstWpl = static_cast<std::size_t>(m_lastImage.wordsPerLine());
    const auto firstWordIdx = static_cast<std::size_t>(rect.left() / kBitsPerWord);
    // Note: rect.right() == rect.x() + rect.width() - 1
    const auto spanLength = static_cast<std::size_t>((rect.right() + kWordRemainder) / kBitsPerWord) - firstWordIdx;
    const std::size_t srcInitialOffset = static_cast<std::size_t>(rect.top()) * srcWpl + firstWordIdx;
    const std::size_t dstInitialOffset = static_cast<std::size_t>(rect.top()) * dstWpl + firstWordIdx;
    const std::uint32_t* srcPos = src.data() + srcInitialOffset;
    std::uint32_t* dstPos = m_lastImage.data() + dstInitialOffset;
    for (int i = rect.height(); i > 0; --i) {
      std::memcpy(dstPos, srcPos, spanLength * sizeof(std::uint32_t));
      srcPos += srcWpl;
      dstPos += dstWpl;
    }
  }

  m_lastCC = m_eraser.nextConnComp();
  return m_lastCC;
}

BinaryImage ConnCompEraserExt::computeConnCompImage() const {
  if (m_lastCC.isNull()) {
    return {};
  }
  return computeDiffImage(m_lastCC.rect());
}

BinaryImage ConnCompEraserExt::computeConnCompImageAligned(QRect* rect) const {
  if (m_lastCC.isNull()) {
    return {};
  }

  QRect r(m_lastCC.rect());
  r.setX(static_cast<int>((static_cast<unsigned>(r.x()) >> kWordShift) << kWordShift));
  if (rect) {
    *rect = r;
  }
  return computeDiffImage(r);
}

BinaryImage ConnCompEraserExt::computeDiffImage(const QRect& rect) const {
  BinaryImage diff(rect.width(), rect.height());
  rasterOp<RopSrc>(diff, diff.rect(), m_eraser.image(), rect.topLeft());
  rasterOp<RopXor<RopSrc, RopDst>>(diff, diff.rect(), m_lastImage, rect.topLeft());
  return diff;
}
}  // namespace imageproc
