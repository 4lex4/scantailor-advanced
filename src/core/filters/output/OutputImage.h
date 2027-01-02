// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QImage>

class Dpm;

namespace output {
class OutputImage {
 public:
  virtual ~OutputImage() = default;

  [[nodiscard]] virtual QImage toImage() const = 0;

  [[nodiscard]] virtual bool isNull() const = 0;

  virtual void setDpm(const Dpm& dpm) = 0;

  virtual explicit operator QImage() const { return toImage(); }
};
}  // namespace output
