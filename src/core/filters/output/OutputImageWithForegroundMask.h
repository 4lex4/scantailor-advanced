// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <imageproc/BinaryImage.h>

#include <memory>

#include "ForegroundType.h"
#include "OutputImagePlain.h"
#include "OutputImageWithForeground.h"

namespace output {
class OutputImageWithForegroundMask : public OutputImagePlain, public virtual OutputImageWithForeground {
 public:
  static std::unique_ptr<OutputImageWithForegroundMask> fromPlainData(const QImage& foregroundImage,
                                                                      const QImage& backgroundImage);

  OutputImageWithForegroundMask() = default;

  OutputImageWithForegroundMask(const QImage& image, imageproc::BinaryImage mask, ForegroundType type);

  [[nodiscard]] bool isNull() const override;

  [[nodiscard]] QImage getForegroundImage() const override;

  [[nodiscard]] QImage getBackgroundImage() const override;

 protected:
  static ForegroundType getForegroundType(const QImage& foregroundImage);

 private:
  imageproc::BinaryImage m_foregroundMask;
  ForegroundType m_foregroundType = ForegroundType::COLOR;
};
}  // namespace output
