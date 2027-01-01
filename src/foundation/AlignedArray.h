// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "NonCopyable.h"

/**
 * \brief An array of elements starting at address with a specified alignment.
 *
 * The alignment is specified not in terms of bytes, but in terms of units,
 * where bytes = units * sizeof(T)
 */
template <typename T, std::size_t alignment_in_units>
class AlignedArray : private NonCopyable {
 public:
  /**
   * \brief Constructs a null array.
   */
  AlignedArray() = default;

  explicit AlignedArray(std::size_t size);

  T* data() { return m_alignedData; }

  [[nodiscard]] const T* data() const { return m_alignedData; }

  T& operator[](std::size_t idx) { return m_alignedData[idx]; }

  const T& operator[](std::size_t idx) const { return m_alignedData[idx]; }

  void swap(AlignedArray& other) noexcept;

 private:
  T* m_alignedData{nullptr};
  std::vector<T> m_storage;
};


template <typename T, std::size_t alignment_in_units>
inline void swap(AlignedArray<T, alignment_in_units>& first, AlignedArray<T, alignment_in_units>& second) noexcept {
  first.swap(second);
}

template <typename T, std::size_t alignment_in_units>
AlignedArray<T, alignment_in_units>::AlignedArray(std::size_t size) {
  constexpr std::size_t alignment{alignment_in_units > 1 ? alignment_in_units : 1};
  constexpr std::size_t alignmentMask{alignment - 1};
  m_storage.resize(size + alignmentMask);
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  const auto baseAddress = reinterpret_cast<std::uintptr_t>(m_storage.data());
  const std::size_t offset{(alignment - ((baseAddress / sizeof(T)) & alignmentMask)) & alignmentMask};
  m_alignedData = m_storage.data() + offset;
}

template <typename T, std::size_t alignment_in_units>
void AlignedArray<T, alignment_in_units>::swap(AlignedArray& other) noexcept {
  std::swap(m_alignedData, other.m_alignedData);
  m_storage.swap(other.m_storage);
}
