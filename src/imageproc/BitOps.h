// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <array>
#include <cstddef>
#include <type_traits>

namespace imageproc {
namespace detail {
inline constexpr unsigned kBitsPerByte = 8U;
inline constexpr std::size_t kByteValues = 256;

extern const std::array<unsigned char, kByteValues> bitCounts;
extern const std::array<unsigned char, kByteValues> reversedBits;

template <typename T, std::size_t BytesRemaining>
class NonZeroBits {
 public:
  static unsigned char count(T val) {
    return bitCounts[static_cast<unsigned char>(val)] + NonZeroBits<T, BytesRemaining - 1>::count(val >> kBitsPerByte);
  }
};


template <typename T>
class NonZeroBits<T, 1> {
 public:
  static unsigned char count(T val) { return bitCounts[static_cast<unsigned char>(val)]; }
};


template <typename T, std::size_t TotalBytes, std::size_t Offset, bool Done = false>
struct ReverseBytes {
  static T result(const T val) {
    const unsigned leftShift = static_cast<unsigned>(TotalBytes - Offset - 1) * kBitsPerByte;
    const unsigned rightShift = static_cast<unsigned>(Offset) * kBitsPerByte;

    using Byte = unsigned char;
    const Byte leftByte = static_cast<Byte>(val >> leftShift);
    const Byte rightByte = static_cast<Byte>(val >> rightShift);

    T res(ReverseBytes<T, TotalBytes, Offset + 1, Offset == TotalBytes / 2>::result(val));
    res |= static_cast<T>(reversedBits[leftByte]) << rightShift;
    res |= static_cast<T>(reversedBits[rightByte]) << leftShift;
    return res;
  }
};

template <typename T, std::size_t TotalBytes, std::size_t Offset>
struct ReverseBytes<T, TotalBytes, Offset, true> {
  static T result(T) { return T(); }
};

template <typename T>
struct ReverseBytes<T, 1, 0, false> {
  static T result(const T val) {
    using Byte = unsigned char;
    return static_cast<T>(reversedBits[static_cast<Byte>(val)]);
  }
};


template <typename T, unsigned STRIPE_LEN, unsigned BITS_DONE = 0U, bool HAVE_MORE_BITS = true>
struct StripedMaskMSB1 {
  static const T value
      = (((static_cast<T>(1) << STRIPE_LEN) - 1) << (BITS_DONE + STRIPE_LEN))
        | StripedMaskMSB1<T, STRIPE_LEN, BITS_DONE + STRIPE_LEN * 2U,
                          BITS_DONE + STRIPE_LEN * 2U < sizeof(T) * kBitsPerByte>::value;
};

template <typename T, unsigned STRIPE_LEN, unsigned BITS_DONE>
struct StripedMaskMSB1<T, STRIPE_LEN, BITS_DONE, false> {
  static const T value = 0;
};


template <typename T, unsigned STRIPE_LEN, unsigned BITS_DONE = 0U, bool HAVE_MORE_BITS = true>
struct StripedMaskLSB1 {
  static const T value
      = (((static_cast<T>(1) << STRIPE_LEN) - 1) << BITS_DONE)
        | StripedMaskLSB1<T, STRIPE_LEN, BITS_DONE + STRIPE_LEN * 2U,
                          BITS_DONE + STRIPE_LEN * 2U < sizeof(T) * kBitsPerByte>::value;
};

template <typename T, unsigned STRIPE_LEN, unsigned BITS_DONE>
struct StripedMaskLSB1<T, STRIPE_LEN, BITS_DONE, false> {
  static const T value = 0;
};


template <typename T, unsigned STRIPE_LEN>
struct MostSignificantZeroes {
  static int reduce(T val, int count) {
    if (T tmp = val & StripedMaskMSB1<T, STRIPE_LEN>::value) {
      val = tmp;
      count -= static_cast<int>(STRIPE_LEN);
    }
    return MostSignificantZeroes<T, STRIPE_LEN / 2U>::reduce(val, count);
  }
};

template <typename T>
struct MostSignificantZeroes<T, 0U> {
  static int reduce([[maybe_unused]] T val, int count) { return count - 1; }
};


template <typename T, unsigned STRIPE_LEN>
struct LeastSignificantZeroes {
  static int reduce(T val, int count) {
    if (T tmp = val & StripedMaskLSB1<T, STRIPE_LEN>::value) {
      val = tmp;
      count -= static_cast<int>(STRIPE_LEN);
    }
    return LeastSignificantZeroes<T, STRIPE_LEN / 2U>::reduce(val, count);
  }
};

template <typename T>
struct LeastSignificantZeroes<T, 0U> {
  static int reduce([[maybe_unused]] T val, int count) { return count - 1; }
};
}  // namespace detail

template <typename T>
int countNonZeroBits(const T val) {
  using UnsignedT = std::make_unsigned_t<T>;
  return detail::NonZeroBits<UnsignedT, sizeof(T)>::count(static_cast<UnsignedT>(val));
}

template <typename T>
T reverseBits(const T val) {
  return detail::ReverseBytes<T, sizeof(T), 0>::result(val);
}

template <typename T>
int countMostSignificantZeroes(const T val) {
  constexpr unsigned totalBits = static_cast<unsigned>(sizeof(T)) * detail::kBitsPerByte;
  int zeroes = static_cast<int>(totalBits);

  if (val) {
    zeroes = detail::MostSignificantZeroes<T, totalBits / 2U>::reduce(val, zeroes);
  }
  return zeroes;
}

template <typename T>
int countLeastSignificantZeroes(const T val) {
  constexpr unsigned totalBits = static_cast<unsigned>(sizeof(T)) * detail::kBitsPerByte;
  int zeroes = static_cast<int>(totalBits);

  if (val) {
    zeroes = detail::LeastSignificantZeroes<T, totalBits / 2U>::reduce(val, zeroes);
  }
  return zeroes;
}
}  // namespace imageproc
