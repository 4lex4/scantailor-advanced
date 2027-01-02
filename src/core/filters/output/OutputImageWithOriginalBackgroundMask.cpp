// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "OutputImageWithOriginalBackgroundMask.h"

#include <imageproc/BWColor.h>
#include <imageproc/BinaryThreshold.h>
#include <imageproc/Dpm.h>
#include <imageproc/ImageCombination.h>

#include <memory>
#include <utility>

#include "ForegroundType.h"
#include "OutputImageWithForegroundMask.h"

using namespace imageproc;

namespace output {
namespace {
constexpr int kMaxWhiteThreshold{255};
}  // namespace

OutputImageWithOriginalBackgroundMask::OutputImageWithOriginalBackgroundMask(const QImage& image,
                                                                             const BinaryImage& foregroundMask,
                                                                             ForegroundType foregroundType,
                                                                             BinaryImage backgroundMask)
    : OutputImageWithForegroundMask(image, foregroundMask, foregroundType),
      m_backgroundMask(std::move(backgroundMask)) {}

bool OutputImageWithOriginalBackgroundMask::isNull() const {
  return OutputImageWithForegroundMask::isNull() || m_backgroundMask.isNull();
}

QImage OutputImageWithOriginalBackgroundMask::getBackgroundImage() const {
  QImage background = OutputImageWithForegroundMask::getBackgroundImage();
  applyMask(background, m_backgroundMask);
  return background;
}

QImage OutputImageWithOriginalBackgroundMask::getOriginalBackgroundImage() const {
  QImage originalBackground = OutputImageWithForegroundMask::getBackgroundImage();
  applyMask(originalBackground, m_backgroundMask.inverted(), BWColor::BLACK);
  return originalBackground;
}

std::unique_ptr<OutputImageWithOriginalBackgroundMask> OutputImageWithOriginalBackgroundMask::fromPlainData(
    const QImage& foregroundImage,
    const QImage& backgroundImage,
    const QImage& originalBackground) {
  if (foregroundImage.isNull() || backgroundImage.isNull() || originalBackground.isNull()) {
    return std::make_unique<OutputImageWithOriginalBackgroundMask>();
  }

  const BinaryImage foregroundMask = BinaryImage(originalBackground, BinaryThreshold(kMaxWhiteThreshold)).inverted();
  const BinaryImage backgroundMask = BinaryImage(originalBackground, BinaryThreshold(1));

  QImage image(originalBackground);
  combineImages(image, foregroundImage, foregroundMask);
  combineImages(image, backgroundImage, backgroundMask);
  return std::make_unique<OutputImageWithOriginalBackgroundMask>(image, foregroundMask,
                                                                 getForegroundType(foregroundImage), backgroundMask);
}
}  // namespace output
