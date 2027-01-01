// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "InfluenceMap.h"

#include <QColor>
#include <QImage>

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>

#include "BinaryImage.h"
#include "BitOps.h"
#include "ConnectivityMap.h"
#include "FastQueue.h"
#include "ImageBits.h"

namespace imageproc {
namespace {
constexpr unsigned kWordShift = 5U;
constexpr unsigned kWordMask = 31U;
constexpr unsigned kMsbShift = 31U;
constexpr std::uint32_t kTransparentWhite = 0x00FFFFFFU;
constexpr double kMaxHue = 0.99;
}  // namespace

InfluenceMap::InfluenceMap() = default;

InfluenceMap::InfluenceMap(const ConnectivityMap& cmap) {
  if (cmap.size().isEmpty()) {
    return;
  }

  init(cmap);
}

InfluenceMap::InfluenceMap(const ConnectivityMap& cmap, const BinaryImage& mask) {
  if (cmap.size().isEmpty()) {
    return;
  }
  if (cmap.size() != mask.size()) {
    throw std::invalid_argument("InfluenceMap: cmap and mask have different sizes");
  }

  init(cmap, &mask);
}

InfluenceMap::InfluenceMap(const InfluenceMap& other)
    : m_data(other.m_data),
      m_size(other.size()),
      m_stride(other.stride()),
      m_maxLabel(other.m_maxLabel) {
  if (!m_size.isEmpty()) {
    m_plainData = &m_data[0] + m_stride + 1;
  }
}

InfluenceMap::InfluenceMap(InfluenceMap&& other) noexcept
    : m_data(std::move(other.m_data)),
      m_plainData(other.m_plainData),
      m_size(other.m_size),
      m_stride(other.m_stride),
      m_maxLabel(other.m_maxLabel) {
  other.m_plainData = nullptr;
  other.m_size = {};
  other.m_stride = 0;
  other.m_maxLabel = 0;
}

InfluenceMap& InfluenceMap::operator=(const InfluenceMap& other) {
  if (this != &other) {
    InfluenceMap(other).swap(*this);
  }
  return *this;
}

InfluenceMap& InfluenceMap::operator=(InfluenceMap&& other) noexcept {
  if (this != &other) {
    InfluenceMap(std::move(other)).swap(*this);
  }
  return *this;
}

void InfluenceMap::swap(InfluenceMap& other) noexcept {
  m_data.swap(other.m_data);
  std::swap(m_plainData, other.m_plainData);
  std::swap(m_size, other.m_size);
  std::swap(m_stride, other.m_stride);
  std::swap(m_maxLabel, other.m_maxLabel);
}

void InfluenceMap::init(const ConnectivityMap& cmap, const BinaryImage* mask) {
  const int width = cmap.size().width() + 2;
  const int height = cmap.size().height() + 2;

  m_size = cmap.size();
  m_stride = width;
  m_data.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
  m_plainData = &m_data[0] + width + 1;
  m_maxLabel = cmap.maxLabel();

  FastQueue<Cell*> queue;

  Cell* cell = &m_data[0];
  const std::uint32_t* label = cmap.paddedData();
  for (int i = width * height; i > 0; --i) {
    assert(*label <= cmap.maxLabel());
    cell->label = *label;
    cell->distSq = 0;
    cell->vec.x = 0;
    cell->vec.y = 0;
    if (*label != 0) {
      queue.push(cell);
    }
    ++cell;
    ++label;
  }

  if (mask) {
    const std::uint32_t* maskLine = mask->data();
    const int maskStride = mask->wordsPerLine();
    cell = m_plainData;
    const std::uint32_t msb = std::uint32_t{1} << kMsbShift;
    for (int y = 0; y < height - 2; ++y) {
      for (int x = 0; x < width - 2; ++x, ++cell) {
        const auto ux = static_cast<unsigned>(x);
        if ((maskLine[ux >> kWordShift] & (msb >> (ux & kWordMask))) != 0U) {
          if (cell->label == 0) {
            cell->distSq = ~std::uint32_t{0};
          }
        }
      }
      maskLine += maskStride;
      cell += 2;
    }
  } else {
    cell = m_plainData;
    for (int y = 0; y < height - 2; ++y) {
      for (int x = 0; x < width - 2; ++x, ++cell) {
        if (cell->label == 0) {
          cell->distSq = ~std::uint32_t{0};
        }
      }
      cell += 2;
    }
  }

  while (!queue.empty()) {
    cell = queue.front();
    queue.pop();

    assert((cell - &m_data[0]) / width > 0);
    assert((cell - &m_data[0]) / width < height - 1);
    assert((cell - &m_data[0]) % width > 0);
    assert((cell - &m_data[0]) % width < width - 1);
    assert(cell->distSq != ~std::uint32_t{0});
    assert(cell->label != 0);
    assert(cell->label <= m_maxLabel);

    const std::int32_t dx2 = cell->vec.x * 2;
    const std::int32_t dy2 = cell->vec.y * 2;

    // North-western neighbor.
    Cell* nbh = cell - width - 1;
    std::uint32_t newDistSq = cell->distSq + dx2 + dy2 + 2;
    if (newDistSq < nbh->distSq) {
      nbh->label = cell->label;
      nbh->distSq = newDistSq;
      nbh->vec.x = static_cast<std::int16_t>(cell->vec.x + 1);
      nbh->vec.y = static_cast<std::int16_t>(cell->vec.y + 1);
      queue.push(nbh);
    }
    // Northern neighbor.
    ++nbh;
    newDistSq = cell->distSq + dy2 + 1;
    if (newDistSq < nbh->distSq) {
      nbh->label = cell->label;
      nbh->distSq = newDistSq;
      nbh->vec.x = cell->vec.x;
      nbh->vec.y = static_cast<std::int16_t>(cell->vec.y + 1);
      queue.push(nbh);
    }

    // North-eastern neighbor.
    ++nbh;
    newDistSq = cell->distSq - dx2 + dy2 + 2;
    if (newDistSq < nbh->distSq) {
      nbh->label = cell->label;
      nbh->distSq = newDistSq;
      nbh->vec.x = static_cast<std::int16_t>(cell->vec.x - 1);
      nbh->vec.y = static_cast<std::int16_t>(cell->vec.y + 1);
      queue.push(nbh);
    }
    // Eastern neighbor.
    nbh += width;
    newDistSq = cell->distSq - dx2 + 1;
    if (newDistSq < nbh->distSq) {
      nbh->label = cell->label;
      nbh->distSq = newDistSq;
      nbh->vec.x = static_cast<std::int16_t>(cell->vec.x - 1);
      nbh->vec.y = cell->vec.y;
      queue.push(nbh);
    }

    // South-eastern neighbor.
    nbh += width;
    newDistSq = cell->distSq - dx2 - dy2 + 2;
    if (newDistSq < nbh->distSq) {
      nbh->label = cell->label;
      nbh->distSq = newDistSq;
      nbh->vec.x = static_cast<std::int16_t>(cell->vec.x - 1);
      nbh->vec.y = static_cast<std::int16_t>(cell->vec.y - 1);
      queue.push(nbh);
    }
    // Southern neighbor.
    --nbh;
    newDistSq = cell->distSq - dy2 + 1;
    if (newDistSq < nbh->distSq) {
      nbh->label = cell->label;
      nbh->distSq = newDistSq;
      nbh->vec.x = cell->vec.x;
      nbh->vec.y = static_cast<std::int16_t>(cell->vec.y - 1);
      queue.push(nbh);
    }

    // South-western neighbor.
    --nbh;
    newDistSq = cell->distSq + dx2 - dy2 + 2;
    if (newDistSq < nbh->distSq) {
      nbh->label = cell->label;
      nbh->distSq = newDistSq;
      nbh->vec.x = static_cast<std::int16_t>(cell->vec.x + 1);
      nbh->vec.y = static_cast<std::int16_t>(cell->vec.y - 1);
      queue.push(nbh);
    }
    // Western neighbor.
    nbh -= width;
    newDistSq = cell->distSq + dx2 + 1;
    if (newDistSq < nbh->distSq) {
      nbh->label = cell->label;
      nbh->distSq = newDistSq;
      nbh->vec.x = static_cast<std::int16_t>(cell->vec.x + 1);
      nbh->vec.y = cell->vec.y;
      queue.push(nbh);
    }
  }
}  // InfluenceMap::init

QImage InfluenceMap::visualized() const {
  if (m_size.isEmpty()) {
    return {};
  }

  const int width = m_size.width();
  const int height = m_size.height();

  QImage dst(m_size, QImage::Format_ARGB32);
  dst.fill(kTransparentWhite);  // transparent white
  const Cell* srcLine = m_plainData;
  const int srcStride = m_stride;

  auto* dstLine = pixelData<std::uint32_t>(dst);
  const int dstStride = dst.bytesPerLine() / static_cast<int>(sizeof(std::uint32_t));

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const std::uint32_t val = srcLine[x].label;
      if (val == 0) {
        continue;
      }

      const auto bitsUnused = static_cast<unsigned>(countMostSignificantZeroes(val));
      const std::uint32_t reversed = reverseBits(val) >> bitsUnused;
      const std::uint32_t mask = ~std::uint32_t{0} >> bitsUnused;

      const double H = kMaxHue * (static_cast<double>(reversed) / mask);
      const double S = 1.0;
      const double V = 1.0;
      QColor color;
      color.setHsvF(static_cast<float>(H), static_cast<float>(S), static_cast<float>(V), 1.0F);

      dstLine[x] = color.rgba();
    }
    srcLine += srcStride;
    dstLine += dstStride;
  }
  return dst;
}  // InfluenceMap::visualized
}  // namespace imageproc
