// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

/* The code is based on Paul Heckbert's stack-based seed fill algorithm
 * from "Graphic Gems", ed. Andrew Glassner, Academic Press, 1990.
 * This version is optimized to elliminate all multiplications. */

#include "ConnCompEraser.h"

#include <QPoint>
#include <QRect>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "BinaryImage.h"
#include "BitOps.h"
#include "Connectivity.h"

namespace imageproc {
namespace {
constexpr unsigned kWordShift = 5U;
constexpr unsigned kWordMask = 31U;
constexpr unsigned kMsbShift = 31U;
}  // namespace

struct ConnCompEraser::BBox {
 public:
  BBox(int x, int y) : m_xmin(x), m_xmax(x), m_ymin(y), m_ymax(y) {}

  void extend(int xleft, int xright, int y) {
    m_xmin = std::min(m_xmin, xleft);
    m_xmax = std::max(m_xmax, xright);
    m_ymin = std::min(m_ymin, y);
    m_ymax = std::max(m_ymax, y);
  }

  [[nodiscard]] QRect toRect() const { return {m_xmin, m_ymin, m_xmax - m_xmin + 1, m_ymax - m_ymin + 1}; }

 private:
  int m_xmin;
  int m_xmax;
  int m_ymin;
  int m_ymax;
};


inline std::uint32_t ConnCompEraser::getBit(const std::uint32_t* const line, const int x) {
  const auto ux = static_cast<unsigned>(x);
  const std::uint32_t mask = (std::uint32_t{1} << kMsbShift) >> (ux & kWordMask);
  return line[ux >> kWordShift] & mask;
}

inline void ConnCompEraser::clearBit(std::uint32_t* const line, const int x) {
  const auto ux = static_cast<unsigned>(x);
  const std::uint32_t mask = (std::uint32_t{1} << kMsbShift) >> (ux & kWordMask);
  line[ux >> kWordShift] &= ~mask;
}

ConnCompEraser::ConnCompEraser(BinaryImage image, Connectivity conn)
    : m_image(std::move(image)),
      m_width(m_image.width()),
      m_height(m_image.height()),
      m_wpl(m_image.wordsPerLine()),
      m_connectivity(conn) {
  // By initializing m_line with 0 instead of m_image.data(),
  // we avoid copy-on-write, provided that the caller used image.release().
}

ConnComp ConnCompEraser::nextConnComp() {
  if (!moveToNextBlackPixel()) {
    return {};
  }

  if (m_connectivity == Connectivity::CONN4) {
    return eraseConnComp4();
  } else {
    return eraseConnComp8();
  }
}

void ConnCompEraser::pushSegSameDir(const Segment& seg, int xleft, int xright, BBox& bbox) {
  bbox.extend(xleft, xright, seg.y);

  const int newDy = seg.dy;
  const int newDyWpl = seg.dyWpl;
  const int newY = seg.y + newDy;
  if ((newY >= 0) && (newY < m_height)) {
    Segment new_seg{};
    new_seg.line = seg.line + newDyWpl;
    new_seg.xleft = xleft;
    new_seg.xright = xright;
    new_seg.y = newY;
    new_seg.dy = newDy;
    new_seg.dyWpl = newDyWpl;
    m_segStack.push(new_seg);
  }
}

void ConnCompEraser::pushSegInvDir(const Segment& seg, int xleft, int xright, BBox& bbox) {
  bbox.extend(xleft, xright, seg.y);

  const int newDy = -seg.dy;
  const int newDyWpl = -seg.dyWpl;
  const int newY = seg.y + newDy;
  if ((newY >= 0) && (newY < m_height)) {
    Segment new_seg{};
    new_seg.line = seg.line + newDyWpl;
    new_seg.xleft = xleft;
    new_seg.xright = xright;
    new_seg.y = newY;
    new_seg.dy = newDy;
    new_seg.dyWpl = newDyWpl;
    m_segStack.push(new_seg);
  }
}

void ConnCompEraser::pushInitialSegments() {
  assert(m_x >= 0 && m_x < m_width);
  assert(m_y >= 0 && m_y < m_height);

  if (m_y + 1 < m_height) {
    Segment seg1{};
    seg1.line = m_line + m_wpl;
    seg1.xleft = m_x;
    seg1.xright = m_x;
    seg1.y = m_y + 1;
    seg1.dy = 1;
    seg1.dyWpl = m_wpl;
    m_segStack.push(seg1);
  }

  Segment seg2{};
  seg2.line = m_line;
  seg2.xleft = m_x;
  seg2.xright = m_x;
  seg2.y = m_y;
  seg2.dy = -1;
  seg2.dyWpl = -m_wpl;
  m_segStack.push(seg2);
}

bool ConnCompEraser::moveToNextBlackPixel() {
  if (m_image.isNull()) {
    return false;
  }

  if (!m_line) {
    // By initializing m_line with 0 instead of m_image.data(),
    // we allow the caller to delete his copy of the image
    // to avoid copy-on-write.
    // We could also try to avoid copy-on-write in the case of
    // a completely white image, but I don't think it's worth it.
    m_line = m_image.data();
  }

  std::uint32_t* line = m_line;
  const auto ux = static_cast<unsigned>(m_x);
  const std::uint32_t* pword = line + (ux >> kWordShift);

  // Stop word is a last word in line that holds data.
  const auto lastBitIdx = static_cast<unsigned>(m_width - 1);
  const std::uint32_t* pStopWord = line + (lastBitIdx >> kWordShift);
  const std::uint32_t stopWordMask = ~std::uint32_t{0} << (kWordMask - (lastBitIdx & kWordMask));

  std::uint32_t word = *pword;
  if (pword == pStopWord) {
    word &= stopWordMask;
  }
  word <<= (ux & kWordMask);
  if (word != 0U) {
    const int shift = countMostSignificantZeroes(word);
    m_x += shift;
    assert(m_x < m_width);
    return true;
  }

  int y = m_y;
  if (pword != pStopWord) {
    ++pword;
  } else {
    ++y;
    line += m_wpl;
    pStopWord += m_wpl;
    pword = line;
  }

  for (; y < m_height; ++y) {
    for (; pword != pStopWord; ++pword) {
      word = *pword;
      if (word != 0U) {
        const int shift = countMostSignificantZeroes(word);
        m_x = static_cast<int>((static_cast<std::size_t>(pword - line) << kWordShift) + static_cast<std::size_t>(shift));
        assert(m_x < m_width);
        m_y = y;
        m_line = line;
        return true;
      }
    }
    // Handle the stop word (some bits need to be ignored).
    assert(pword == pStopWord);
    word = *pword & stopWordMask;
    if (word != 0U) {
      const int shift = countMostSignificantZeroes(word);
      m_x = static_cast<int>((static_cast<std::size_t>(pword - line) << kWordShift) + static_cast<std::size_t>(shift));
      assert(m_x < m_width);
      m_y = y;
      m_line = line;
      return true;
    }

    line += m_wpl;
    pStopWord += m_wpl;
    pword = line;
  }
  return false;
}  // ConnCompEraser::moveToNextBlackPixel

ConnComp ConnCompEraser::eraseConnComp4() {
  pushInitialSegments();

  BBox bbox(m_x, m_y);
  int pixCount = 0;

  while (!m_segStack.empty()) {
    // Pop a segment off the stack.
    const Segment seg(m_segStack.top());
    m_segStack.pop();

    const int xmax = std::min(seg.xright, m_width - 1);

    int x = seg.xleft;
    for (; x >= 0 && (getBit(seg.line, x) != 0U); --x) {
      clearBit(seg.line, x);
      ++pixCount;
    }

    int xstart = x + 1;
    bool skipFirst = (x >= seg.xleft);
    if (!skipFirst) {
      if (xstart < seg.xleft - 1) {
        // Leak on left.
        pushSegInvDir(seg, xstart, seg.xleft - 1, bbox);
      }
      x = seg.xleft + 1;
    }

    while (true) {
      if (!skipFirst) {
        for (; x < m_width && (getBit(seg.line, x) != 0U); ++x) {
          clearBit(seg.line, x);
          ++pixCount;
        }
        pushSegSameDir(seg, xstart, x - 1, bbox);
        if (x > seg.xright + 1) {
          // Leak on right.
          pushSegInvDir(seg, seg.xright + 1, x - 1, bbox);
        }
      }
      skipFirst = false;

      for (++x; x <= xmax && (getBit(seg.line, x) == 0U); ++x) {
        // Skip white pixels.
      }
      xstart = x;
      if (x > xmax) {
        break;
      }
    }
  }

  return {QPoint(m_x, m_y), bbox.toRect(), pixCount};
}  // ConnCompEraser::eraseConnComp4

ConnComp ConnCompEraser::eraseConnComp8() {
  pushInitialSegments();

  BBox bbox(m_x, m_y);
  int pixCount = 0;

  while (!m_segStack.empty()) {
    // Pop a segment off the stack.
    const Segment seg(m_segStack.top());
    m_segStack.pop();

    const int xmax = std::min(seg.xright + 1, m_width - 1);

    int x = seg.xleft - 1;
    for (; x >= 0 && (getBit(seg.line, x) != 0U); --x) {
      clearBit(seg.line, x);
      ++pixCount;
    }

    int xstart = x + 1;
    bool skipFirst = (x >= seg.xleft - 1);
    if (!skipFirst) {
      if (xstart < seg.xleft) {
        // Leak on left.
        pushSegInvDir(seg, xstart, seg.xleft - 1, bbox);
      }
      x = seg.xleft;
    }

    while (true) {
      if (!skipFirst) {
        for (; x < m_width && (getBit(seg.line, x) != 0U); ++x) {
          clearBit(seg.line, x);
          ++pixCount;
        }
        pushSegSameDir(seg, xstart, x - 1, bbox);
        if (x > seg.xright) {
          // Leak on right.
          pushSegInvDir(seg, seg.xright + 1, x - 1, bbox);
        }
      }
      skipFirst = false;

      for (++x; x <= xmax && (getBit(seg.line, x) == 0U); ++x) {
        // Skip white pixels.
      }
      xstart = x;
      if (x > xmax) {
        break;
      }
    }
  }

  return {QPoint(m_x, m_y), bbox.toRect(), pixCount};
}  // ConnCompEraser::eraseConnComp8
}  // namespace imageproc
