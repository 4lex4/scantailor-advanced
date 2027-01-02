// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "DespeckleState.h"

#include <BWColor.h>
#include <ImageBits.h>
#include <RasterOp.h>

#include <cstdint>

#include "DebugImages.h"
#include "Despeckle.h"
#include "DespeckleVisualization.h"
#include "TaskStatus.h"

using namespace imageproc;

namespace output {
DespeckleState::DespeckleState(const QImage& output,
                               const imageproc::BinaryImage& speckles,
                               const double level,
                               const Dpi& dpi)
    : m_speckles(speckles), m_dpi(dpi), m_despeckleLevel(level) {
  m_everythingMixed = overlaySpeckles(output, speckles);
  m_everythingBW = extractBW(m_everythingMixed);
}

DespeckleVisualization DespeckleState::visualize() const {
  return {m_everythingMixed, m_speckles, m_dpi};
}

DespeckleState DespeckleState::redespeckle(const double level, const TaskStatus& status, DebugImages* dbg) const {
  DespeckleState newState(*this);

  if (level == m_despeckleLevel) {
    return newState;
  }

  newState.m_despeckleLevel = level;

  if (level == 0) {
    // Null speckles image is equivalent to a white one.
    newState.m_speckles.release();
    return newState;
  }

  newState.m_speckles = Despeckle::despeckle(m_everythingBW, m_dpi, level, status, dbg);

  status.throwIfCancelled();

  rasterOp<RopSubtract<RopSrc, RopDst>>(newState.m_speckles, m_everythingBW);
  return newState;
}  // DespeckleState::redespeckle

QImage DespeckleState::overlaySpeckles(const QImage& mixed, const imageproc::BinaryImage& speckles) {
  QImage result(mixed.convertToFormat(QImage::Format_RGB32));
  if (result.isNull() && !mixed.isNull()) {
    throw std::bad_alloc();
  }

  if (speckles.isNull()) {
    return result;
  }

  constexpr std::uint32_t kWordShift{ 5U };
  constexpr std::uint32_t kWordMask{ 31U };
  constexpr std::uint32_t kMsb{ std::uint32_t{ 1U } << 31U };
  constexpr std::uint32_t kOpaqueBlack{ 0xff000000U };

  auto* resultLine = imageproc::pixelData<std::uint32_t>(result);
  const int resultStride = result.bytesPerLine() / 4;

  const std::uint32_t* specklesLine = speckles.data();
  const int specklesStride = speckles.wordsPerLine();

  const int width = result.width();
  const int height = result.height();

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const auto pixelIndex = static_cast<std::uint32_t>(x);
      if (specklesLine[pixelIndex >> kWordShift] & (kMsb >> (pixelIndex & kWordMask))) {
        resultLine[x] = kOpaqueBlack;  // opaque black
      }
    }
    resultLine += resultStride;
    specklesLine += specklesStride;
  }
  return result;
}  // DespeckleState::overlaySpeckles

/**
 * Here we assume that B/W content have all their color components
 * set to either 0x00 or 0xff.  We enforce this convention when
 * generating output files.
 */
BinaryImage DespeckleState::extractBW(const QImage& mixed) {
  BinaryImage result(mixed.size(), BWColor::WHITE);

  constexpr std::uint32_t kWordShift{ 5U };
  constexpr std::uint32_t kWordMask{ 31U };
  constexpr std::uint32_t kMsb{ std::uint32_t{ 1U } << 31U };
  constexpr std::uint32_t kOpaqueBlack{ 0xff000000U };

  const auto* mixedLine = imageproc::pixelData<std::uint32_t>(mixed);
  const int mixedStride = mixed.bytesPerLine() / 4;

  std::uint32_t* resultLine = result.data();
  const int resultStride = result.wordsPerLine();

  const int width = result.width();
  const int height = result.height();

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      if (mixedLine[x] == kOpaqueBlack) {
        const auto pixelIndex = static_cast<std::uint32_t>(x);
        resultLine[pixelIndex >> kWordShift] |= kMsb >> (pixelIndex & kWordMask);
      }
    }
    mixedLine += mixedStride;
    resultLine += resultStride;
  }
  return result;
}
}  // namespace output
