// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include "OutputImage.h"

namespace output {
class OutputImagePlain : public virtual OutputImage {
 public:
  OutputImagePlain() = default;

  explicit OutputImagePlain(QImage image);

  [[nodiscard]] QImage toImage() const override;

  [[nodiscard]] bool isNull() const override;

  void setDpm(const Dpm& dpm) override;

 private:
  QImage m_image;
};
}  // namespace output
