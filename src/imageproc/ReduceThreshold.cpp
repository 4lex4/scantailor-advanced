// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ReduceThreshold.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>

#include "BinaryImage.h"

namespace imageproc {
namespace {
constexpr std::size_t kLutSize = 128;
constexpr std::uint32_t kLutMask = 0x7FU;
constexpr int kBitsPerWord = 32;
constexpr int kWordRemainder = 31;
constexpr int kMaxThreshold = 4;
constexpr unsigned kShift1 = 1U;
constexpr unsigned kShift4 = 4U;
constexpr unsigned kShift8 = 8U;
constexpr unsigned kShift9 = 9U;
constexpr unsigned kShift12 = 12U;
constexpr unsigned kShift16 = 16U;
constexpr unsigned kShift17 = 17U;
constexpr unsigned kShift20 = 20U;
constexpr unsigned kShift24 = 24U;
constexpr unsigned kShift25 = 25U;
constexpr unsigned kShift28 = 28U;

/**
 * This lookup table is filled like this:
 * \code
 * for (unsigned i = 0; i < 256; i += 2) {
 *  unsigned out =
 *      ((i & (1 << 1)) >> 1) |  // bit 1 becomes bit 0
 *      ((i & (1 << 3)) >> 2) |  // bit 3 becomes bit 1
 *      ((i & (1 << 5)) >> 3) |  // bit 5 becomes bit 2
 *      ((i & (1 << 7)) >> 4);   // bit 7 becomes bit 3
 *  compressBitsLut[i >> 1] = static_cast<uint8_t>(out);
 * }
 * \endcode
 * We take every other byte because bit 0 doesn't matter here.
 */
constexpr std::array<std::uint8_t, kLutSize> compressBitsLut
    = {0x0, 0x1, 0x0, 0x1, 0x2, 0x3, 0x2, 0x3, 0x0, 0x1, 0x0, 0x1, 0x2, 0x3, 0x2, 0x3, 0x4, 0x5, 0x4, 0x5, 0x6, 0x7,
       0x6, 0x7, 0x4, 0x5, 0x4, 0x5, 0x6, 0x7, 0x6, 0x7, 0x0, 0x1, 0x0, 0x1, 0x2, 0x3, 0x2, 0x3, 0x0, 0x1, 0x0, 0x1,
       0x2, 0x3, 0x2, 0x3, 0x4, 0x5, 0x4, 0x5, 0x6, 0x7, 0x6, 0x7, 0x4, 0x5, 0x4, 0x5, 0x6, 0x7, 0x6, 0x7, 0x8, 0x9,
       0x8, 0x9, 0xa, 0xb, 0xa, 0xb, 0x8, 0x9, 0x8, 0x9, 0xa, 0xb, 0xa, 0xb, 0xc, 0xd, 0xc, 0xd, 0xe, 0xf, 0xe, 0xf,
       0xc, 0xd, 0xc, 0xd, 0xe, 0xf, 0xe, 0xf, 0x8, 0x9, 0x8, 0x9, 0xa, 0xb, 0xa, 0xb, 0x8, 0x9, 0x8, 0x9, 0xa, 0xb,
       0xa, 0xb, 0xc, 0xd, 0xc, 0xd, 0xe, 0xf, 0xe, 0xf, 0xc, 0xd, 0xc, 0xd, 0xe, 0xf, 0xe, 0xf};

/**
 * Throw away every other bit starting with bit 0 and
 * pack the remaining bits into the upper half of a word.
 */
inline std::uint32_t compressBitsUpperHalf(const std::uint32_t bits) {
  std::uint32_t r = static_cast<std::uint32_t>(compressBitsLut[bits >> kShift25]) << kShift28;
  r |= static_cast<std::uint32_t>(compressBitsLut[(bits >> kShift17) & kLutMask]) << kShift24;
  r |= static_cast<std::uint32_t>(compressBitsLut[(bits >> kShift9) & kLutMask]) << kShift20;
  r |= static_cast<std::uint32_t>(compressBitsLut[(bits >> kShift1) & kLutMask]) << kShift16;
  return r;
}

/**
 * Throw away every other bit starting with bit 0 and
 * pack the remaining bits into the lower half of a word.
 */
inline std::uint32_t compressBitsLowerHalf(const std::uint32_t bits) {
  std::uint32_t r = static_cast<std::uint32_t>(compressBitsLut[bits >> kShift25]) << kShift12;
  r |= static_cast<std::uint32_t>(compressBitsLut[(bits >> kShift17) & kLutMask]) << kShift8;
  r |= static_cast<std::uint32_t>(compressBitsLut[(bits >> kShift9) & kLutMask]) << kShift4;
  r |= static_cast<std::uint32_t>(compressBitsLut[(bits >> kShift1) & kLutMask]);
  return r;
}

inline std::uint32_t threshold1(const std::uint32_t top, const std::uint32_t bottom) {
  std::uint32_t word = top | bottom;
  word |= word << kShift1;
  return word;
}

inline std::uint32_t threshold2(const std::uint32_t top, const std::uint32_t bottom) {
  std::uint32_t word1 = top & bottom;
  word1 |= word1 << kShift1;
  std::uint32_t word2 = top | bottom;
  word2 &= word2 << kShift1;
  return word1 | word2;
}

inline std::uint32_t threshold3(const std::uint32_t top, const std::uint32_t bottom) {
  std::uint32_t word1 = top | bottom;
  word1 &= word1 << kShift1;
  std::uint32_t word2 = top & bottom;
  word2 |= word2 << kShift1;
  return word1 & word2;
}

inline std::uint32_t threshold4(const std::uint32_t top, const std::uint32_t bottom) {
  std::uint32_t word = top & bottom;
  word &= word << kShift1;
  return word;
}
}  // namespace

ReduceThreshold::ReduceThreshold(BinaryImage image) : m_image(std::move(image)) {}

ReduceThreshold& ReduceThreshold::reduce(const int threshold) {
  if ((threshold < 1) || (threshold > kMaxThreshold)) {
    throw std::invalid_argument("ReduceThreshold: invalid threshold");
  }

  const BinaryImage& src = m_image;

  if (src.isNull()) {
    return *this;
  }

  const int dstW = src.width() / 2;
  const int dstH = src.height() / 2;

  if (dstH == 0) {
    reduceHorLine(threshold);
    return *this;
  } else if (dstW == 0) {
    reduceVertLine(threshold);
    return *this;
  }

  BinaryImage dst(dstW, dstH);

  const int dstWpl = dst.wordsPerLine();
  const int srcWpl = src.wordsPerLine();
  const int stepsPerLine = (dstW * 2 + kWordRemainder) / kBitsPerWord;
  assert(stepsPerLine <= srcWpl);
  assert(stepsPerLine / 2 <= dstWpl);

  const std::uint32_t* srcLine = src.data();
  std::uint32_t* dstLine = dst.data();

  if (threshold == 1) {
    for (int i = dstH; i > 0; --i) {
      for (int j = 0; j < stepsPerLine; j += 2) {
        const std::uint32_t word = threshold1(srcLine[j], srcLine[j + srcWpl]);
        dstLine[j / 2] = compressBitsUpperHalf(word);
      }
      for (int j = 1; j < stepsPerLine; j += 2) {
        const std::uint32_t word = threshold1(srcLine[j], srcLine[j + srcWpl]);
        dstLine[j / 2] |= compressBitsLowerHalf(word);
      }
      srcLine += static_cast<std::ptrdiff_t>(srcWpl) * 2;
      dstLine += dstWpl;
    }
  } else if (threshold == 2) {
    for (int i = dstH; i > 0; --i) {
      for (int j = 0; j < stepsPerLine; j += 2) {
        const std::uint32_t word = threshold2(srcLine[j], srcLine[j + srcWpl]);
        dstLine[j / 2] = compressBitsUpperHalf(word);
      }
      for (int j = 1; j < stepsPerLine; j += 2) {
        const std::uint32_t word = threshold2(srcLine[j], srcLine[j + srcWpl]);
        dstLine[j / 2] |= compressBitsLowerHalf(word);
      }
      srcLine += static_cast<std::ptrdiff_t>(srcWpl) * 2;
      dstLine += dstWpl;
    }
  } else if (threshold == 3) {
    for (int i = dstH; i > 0; --i) {
      for (int j = 0; j < stepsPerLine; j += 2) {
        const std::uint32_t word = threshold3(srcLine[j], srcLine[j + srcWpl]);
        dstLine[j / 2] = compressBitsUpperHalf(word);
      }
      for (int j = 1; j < stepsPerLine; j += 2) {
        const std::uint32_t word = threshold3(srcLine[j], srcLine[j + srcWpl]);
        dstLine[j / 2] |= compressBitsLowerHalf(word);
      }
      srcLine += static_cast<std::ptrdiff_t>(srcWpl) * 2;
      dstLine += dstWpl;
    }
  } else if (threshold == kMaxThreshold) {
    for (int i = dstH; i > 0; --i) {
      for (int j = 0; j < stepsPerLine; j += 2) {
        const std::uint32_t word = threshold4(srcLine[j], srcLine[j + srcWpl]);
        dstLine[j / 2] = compressBitsUpperHalf(word);
      }
      for (int j = 1; j < stepsPerLine; j += 2) {
        const std::uint32_t word = threshold4(srcLine[j], srcLine[j + srcWpl]);
        dstLine[j / 2] |= compressBitsLowerHalf(word);
      }
      srcLine += static_cast<std::ptrdiff_t>(srcWpl) * 2;
      dstLine += dstWpl;
    }
  }

  m_image = std::move(dst);
  return *this;
}  // ReduceThreshold::reduce

void ReduceThreshold::reduceHorLine(const int threshold) {
  const BinaryImage& src = m_image;
  assert(src.height() == 1);

  if (src.width() == 1) {
    // 1x1 image remains the same no matter the threshold.
    return;
  }

  BinaryImage dst(src.width() / 2, 1);

  const int stepsPerLine = (dst.width() * 2 + kWordRemainder) / kBitsPerWord;
  const std::uint32_t* srcLine = src.data();
  std::uint32_t* dstLine = dst.data();
  assert(stepsPerLine <= src.wordsPerLine());
  assert(stepsPerLine / 2 <= dst.wordsPerLine());

  switch (threshold) {
    case 1:
    case 2:
      for (int j = 0; j < stepsPerLine; j += 2) {
        std::uint32_t word = srcLine[j];
        word |= word << kShift1;
        dstLine[j / 2] = compressBitsUpperHalf(word);
      }
      for (int j = 1; j < stepsPerLine; j += 2) {
        std::uint32_t word = srcLine[j];
        word |= word << kShift1;
        dstLine[j / 2] |= compressBitsLowerHalf(word);
      }
      break;
    case 3:
    case kMaxThreshold:
      for (int j = 0; j < stepsPerLine; j += 2) {
        std::uint32_t word = srcLine[j];
        word &= word << kShift1;
        dstLine[j / 2] = compressBitsUpperHalf(word);
      }
      for (int j = 1; j < stepsPerLine; j += 2) {
        std::uint32_t word = srcLine[j];
        word &= word << kShift1;
        dstLine[j / 2] |= compressBitsLowerHalf(word);
      }
      break;
    default:
      break;
  }

  m_image = std::move(dst);
}  // ReduceThreshold::reduceHorLine

void ReduceThreshold::reduceVertLine(const int threshold) {
  const BinaryImage& src = m_image;
  assert(src.width() == 1);

  if (src.height() == 1) {
    // 1x1 image remains the same no matter the threshold.
    return;
  }

  const int dstH = src.height() / 2;
  BinaryImage dst(1, dstH);

  const int srcWpl = src.wordsPerLine();
  const int dstWpl = dst.wordsPerLine();
  const std::uint32_t* srcLine = src.data();
  std::uint32_t* dstLine = dst.data();

  switch (threshold) {
    case 1:
    case 2:
      for (int i = dstH; i > 0; --i) {
        dstLine[0] = srcLine[0] | srcLine[srcWpl];
        srcLine += static_cast<std::ptrdiff_t>(srcWpl) * 2;
        dstLine += dstWpl;
      }
      break;
    case 3:
    case kMaxThreshold:
      for (int i = dstH; i > 0; --i) {
        dstLine[0] = srcLine[0] & srcLine[srcWpl];
        srcLine += static_cast<std::ptrdiff_t>(srcWpl) * 2;
        dstLine += dstWpl;
      }
      break;
    default:
      break;
  }

  m_image = std::move(dst);
}  // ReduceThreshold::reduceVertLine
}  // namespace imageproc
