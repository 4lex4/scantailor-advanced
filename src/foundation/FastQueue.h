// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <cassert>
#include <cstddef>
#include <memory>
#include <utility>

template <typename T>
class FastQueue {
 public:
  FastQueue() = default;

  FastQueue(const FastQueue& other) {
    if (other.m_size == 0) {
      return;
    }
    allocateBuffer(other.m_capacity);
    for (std::size_t i{0}; i < other.m_size; ++i) {
      std::construct_at(m_buffer + i, other.m_buffer[(other.m_head + i) & other.m_mask]);
    }
    m_size = other.m_size;
  }

  FastQueue(FastQueue&& other) noexcept
      : m_buffer{std::exchange(other.m_buffer, nullptr)},
        m_capacity{std::exchange(other.m_capacity, 0)},
        m_head{std::exchange(other.m_head, 0)},
        m_size{std::exchange(other.m_size, 0)},
        m_mask{std::exchange(other.m_mask, 0)} {}

  ~FastQueue() { destroyAndDeallocate(); }

  FastQueue& operator=(const FastQueue& other) {
    if (this != &other) {
      FastQueue(other).swap(*this);
    }
    return *this;
  }

  FastQueue& operator=(FastQueue&& other) noexcept {
    if (this != &other) {
      FastQueue(std::move(other)).swap(*this);
    }
    return *this;
  }

  [[nodiscard]] bool empty() const noexcept { return m_size == 0; }

  T& front() {
    assert(!empty());
    return m_buffer[m_head];
  }

  [[nodiscard]] const T& front() const {
    assert(!empty());
    return m_buffer[m_head];
  }

  void push(const T& value) {
    if (m_size == m_capacity) {
      grow();
    }
    std::construct_at(m_buffer + ((m_head + m_size) & m_mask), value);
    ++m_size;
  }

  void push(T&& value) {
    if (m_size == m_capacity) {
      grow();
    }
    std::construct_at(m_buffer + ((m_head + m_size) & m_mask), std::move(value));
    ++m_size;
  }

  void pop() {
    assert(!empty());
    std::destroy_at(m_buffer + m_head);
    m_head = (m_head + 1) & m_mask;
    --m_size;
  }

  void swap(FastQueue& other) noexcept {
    std::swap(m_buffer, other.m_buffer);
    std::swap(m_capacity, other.m_capacity);
    std::swap(m_head, other.m_head);
    std::swap(m_size, other.m_size);
    std::swap(m_mask, other.m_mask);
  }

 private:
  static constexpr std::size_t kInitialCapacity{512};

  void allocateBuffer(std::size_t capacity) {
    std::allocator<T> allocator;
    m_buffer = std::allocator_traits<std::allocator<T>>::allocate(allocator, capacity);
    m_capacity = capacity;
    m_head = 0;
    m_size = 0;
    m_mask = capacity - 1;
  }

  void destroyAndDeallocate() noexcept {
    if (m_buffer != nullptr) {
      for (std::size_t i{0}; i < m_size; ++i) {
        std::destroy_at(m_buffer + ((m_head + i) & m_mask));
      }
      std::allocator<T> allocator;
      std::allocator_traits<std::allocator<T>>::deallocate(allocator, m_buffer, m_capacity);
      m_buffer = nullptr;
      m_capacity = 0;
      m_head = 0;
      m_size = 0;
      m_mask = 0;
    }
  }

  void grow() {
    const std::size_t newCapacity{(m_capacity == 0) ? kInitialCapacity : m_capacity * 2};
    std::allocator<T> allocator;
    T* newBuffer{std::allocator_traits<std::allocator<T>>::allocate(allocator, newCapacity)};
    for (std::size_t i{0}; i < m_size; ++i) {
      T* source{m_buffer + ((m_head + i) & m_mask)};
      std::construct_at(newBuffer + i, std::move_if_noexcept(*source));
      std::destroy_at(source);
    }
    if (m_buffer != nullptr) {
      std::allocator_traits<std::allocator<T>>::deallocate(allocator, m_buffer, m_capacity);
    }
    m_buffer = newBuffer;
    m_capacity = newCapacity;
    m_head = 0;
    m_mask = newCapacity - 1;
  }

  T* m_buffer{nullptr};
  std::size_t m_capacity{0};
  std::size_t m_head{0};
  std::size_t m_size{0};
  std::size_t m_mask{0};
};

template <typename T>
inline void swap(FastQueue<T>& first, FastQueue<T>& second) noexcept {
  first.swap(second);
}
