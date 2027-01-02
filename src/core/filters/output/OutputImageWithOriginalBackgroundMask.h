// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <memory>

#include "OutputImageWithForegroundMask.h"
#include "OutputImageWithOriginalBackground.h"

namespace output {
class OutputImageWithOriginalBackgroundMask : public OutputImageWithForegroundMask,
                                              public virtual OutputImageWithOriginalBackground {
 public:
  static std::unique_ptr<OutputImageWithOriginalBackgroundMask> fromPlainData(const QImage& foregroundImage,
                                                                              const QImage& backgroundImage,
                                                                              const QImage& originalBackground);

  OutputImageWithOriginalBackgroundMask() = default;

  OutputImageWithOriginalBackgroundMask(const QImage& image,
                                        const imageproc::BinaryImage& foregroundMask,
                                        ForegroundType foregroundType,
                                        imageproc::BinaryImage backgroundMask);

  [[nodiscard]] bool isNull() const override;

  [[nodiscard]] QImage getBackgroundImage() const override;

  [[nodiscard]] QImage getOriginalBackgroundImage() const override;

 private:
  imageproc::BinaryImage m_backgroundMask;
};
}  // namespace output
