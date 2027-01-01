// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <type_traits>

template <typename Res, typename... ArgTypes>
class VirtualFunction {
 public:
  virtual ~VirtualFunction() = default;

  virtual Res operator()(ArgTypes... args) const = 0;
};


template <typename Delegate, typename Res, typename... ArgTypes>
class ProxyFunction : public VirtualFunction<Res, ArgTypes...> {
 public:
  explicit ProxyFunction(Delegate delegate) : m_delegate(delegate) {}

  Res operator()(ArgTypes... args) const override { return m_delegate(args...); }

 private:
  std::remove_const_t<Delegate> m_delegate;
};
