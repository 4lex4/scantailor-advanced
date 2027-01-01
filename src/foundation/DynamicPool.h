// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <boost/intrusive/list.hpp>

#include <cstddef>
#include <vector>
#include "NonCopyable.h"

/**
 * \brief Allocates objects from the heap.
 *
 * There is no way of freeing the allocated objects
 * besides destroying the whole pool.
 */
template <typename T>
class DynamicPool {
// NOLINTBEGIN(misc-non-private-member-variables-in-classes)
 public:
  static constexpr size_t OVERALLOCATION_FACTOR { 3 };
  static constexpr size_t OVERALLOCATION_LIMIT { 256 };

  DynamicPool() = default;
  ~DynamicPool();

  DynamicPool(const DynamicPool&) = delete;
  DynamicPool& operator=(const DynamicPool&) = delete;

  DynamicPool(DynamicPool&&) = delete;
  DynamicPool& operator=(DynamicPool&&) = delete;

  /**
   * \brief Allocates a sequence of objects.
   *
   * If T is a POD type, the returned objects are uninitialized,
   * otherwise they are default-constructed.
   */
  T* alloc(size_t numElements);

 private:
  struct Chunk : public boost::intrusive::list_base_hook<> {
    std::vector<T> storage;
    T* pData{ nullptr };
    size_t remainingElements{0};

    Chunk() = default;

    void init(std::vector<T>& dataVec, size_t size) {
      dataVec.swap(storage);
      pData = storage.data();
      remainingElements = size;
    }
  };

  struct DeleteDisposer {
    // NOLINTBEGIN(cppcoreguidelines-owning-memory)
    void operator()(Chunk* chunk) { delete chunk; }
    // NOLINTEND(cppcoreguidelines-owning-memory)
  };

  using ChunkList = boost::intrusive::list<Chunk, boost::intrusive::constant_time_size<false>>;

  static size_t adviseChunkSize(size_t numElements);

  ChunkList m_chunkList;
  // NOLINTEND(misc-non-private-member-variables-in-classes)
};


template <typename T>
DynamicPool<T>::~DynamicPool() {
  m_chunkList.clear_and_dispose(DeleteDisposer());
}

template <typename T>
T* DynamicPool<T>::alloc(size_t numElements) {
  Chunk* chunk = nullptr;

  if (!m_chunkList.empty()) {
    chunk = &m_chunkList.back();
    if (chunk->remainingElements < numElements) {
      chunk = nullptr;
    }
  }

  if (!chunk) {
    // Create a new chunk.
    const size_t chunkSize = adviseChunkSize(numElements);
    std::vector<T> data(chunkSize);
    chunk = &*m_chunkList.insert(m_chunkList.end(), *new Chunk);
    chunk->init(data, chunkSize);
  }

  // Allocate from chunk.
  T* data = chunk->pData;
  chunk->pData += numElements;
  chunk->remainingElements -= numElements;
  return data;
}

template <typename T>
size_t DynamicPool<T>::adviseChunkSize(size_t numElements) {
  if (numElements == 0) {
    return OVERALLOCATION_LIMIT;
  }
  size_t factor = OVERALLOCATION_LIMIT / numElements;
  if (factor > OVERALLOCATION_FACTOR) {
    factor = OVERALLOCATION_FACTOR;
  }
  return numElements * (factor + 1);
}
