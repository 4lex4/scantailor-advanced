// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "SlicedHistogram.h"

#include <QRect>

#include <cstddef>
#include <cstdint>
#include <stdexcept>

#include "BinaryImage.h"
#include "BitOps.h"

namespace imageproc {
namespace {
constexpr unsigned kWordShift = 5U;
constexpr unsigned kWordMask = 31U;
}  // namespace

SlicedHistogram::SlicedHistogram() = default;

SlicedHistogram::SlicedHistogram(const BinaryImage& image, const Type type) {
  switch (type) {
    case Type::ROWS:
      processHorizontalLines(image, image.rect());
      break;
    case Type::COLS:
      processVerticalLines(image, image.rect());
      break;
  }
}

SlicedHistogram::SlicedHistogram(const BinaryImage& image, const QRect& area, const Type type) {
  if (!image.rect().contains(area)) {
    throw std::invalid_argument("SlicedHistogram: area exceeds the image");
  }

  switch (type) {
    case Type::ROWS:
      processHorizontalLines(image, area);
      break;
    case Type::COLS:
      processVerticalLines(image, area);
      break;
  }
}

void SlicedHistogram::processHorizontalLines(const BinaryImage& image, const QRect& area) {
  m_data.reserve(static_cast<std::size_t>(area.height()));

  const int top = area.top();
  const int bottom = area.bottom();
  const int wpl = image.wordsPerLine();
  const auto uLeft = static_cast<unsigned>(area.left());
  const auto uRight = static_cast<unsigned>(area.right());
  const int firstWordIdx = static_cast<int>(uLeft >> kWordShift);
  const int lastWordIdx = static_cast<int>(uRight >> kWordShift);  // area.right() is within area
  const std::uint32_t firstWordMask = ~std::uint32_t{0} >> (uLeft & kWordMask);
  const unsigned lastWordUnusedBits = ((static_cast<unsigned>(lastWordIdx) << kWordShift) + kWordMask) - uRight;
  const std::uint32_t lastWordMask = ~std::uint32_t{0} << lastWordUnusedBits;
  const std::uint32_t* line = image.data() + static_cast<std::ptrdiff_t>(top) * wpl;

  if (firstWordIdx == lastWordIdx) {
    const std::uint32_t mask = firstWordMask & lastWordMask;
    for (int y = top; y <= bottom; ++y, line += wpl) {
      const int count = countNonZeroBits(line[firstWordIdx] & mask);
      m_data.push_back(count);
    }
  } else {
    for (int y = top; y <= bottom; ++y, line += wpl) {
      int idx = firstWordIdx;
      int count = countNonZeroBits(line[idx] & firstWordMask);
      for (++idx; idx != lastWordIdx; ++idx) {
        count += countNonZeroBits(line[idx]);
      }
      count += countNonZeroBits(line[idx] & lastWordMask);
      m_data.push_back(count);
    }
  }
}  // SlicedHistogram::processHorizontalLines

void SlicedHistogram::processVerticalLines(const BinaryImage& image, const QRect& area) {
  m_data.reserve(static_cast<std::size_t>(area.width()));

  const int right = area.right();
  const int height = area.height();
  const int wpl = image.wordsPerLine();
  const std::uint32_t* const topLine = image.data() + static_cast<std::ptrdiff_t>(area.top()) * wpl;

  for (int x = area.left(); x <= right; ++x) {
    const auto ux = static_cast<unsigned>(x);
    const std::uint32_t* pword = topLine + (ux >> kWordShift);
    const unsigned leastSignificantZeroes = kWordMask - (ux & kWordMask);
    int count = 0;
    for (int i = 0; i < height; ++i, pword += wpl) {
      count += static_cast<int>((*pword >> leastSignificantZeroes) & 1U);
    }
    m_data.push_back(count);
  }
}
}  // namespace imageproc
