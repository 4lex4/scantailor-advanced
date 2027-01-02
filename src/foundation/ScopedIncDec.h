// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

template <class T>
class ScopedIncDec {
 public:
  explicit ScopedIncDec(T& counter) : m_counter(&counter) { ++(*m_counter); }

  ScopedIncDec(const ScopedIncDec&) = delete;
  ScopedIncDec& operator=(const ScopedIncDec&) = delete;
  ScopedIncDec(ScopedIncDec&&) = delete;
  ScopedIncDec& operator=(ScopedIncDec&&) = delete;

  ~ScopedIncDec() { --(*m_counter); }

 private:
  T* m_counter;
};
