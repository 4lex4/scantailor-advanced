// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "RenderParams.h"

#include "BlackWhiteOptions.h"
#include "ColorCommonOptions.h"
#include "ColorParams.h"
#include "SplittingOptions.h"

namespace output {
RenderParams::RenderParams(const ColorParams& colorParams, const SplittingOptions& splittingOptions) {
  const BlackWhiteOptions& blackWhiteOptions = colorParams.blackWhiteOptions();
  const ColorCommonOptions& colorCommonOptions = colorParams.colorCommonOptions();
  const ColorMode colorMode = colorParams.colorMode();

  if ((colorMode == ColorMode::BLACK_AND_WHITE) || (colorMode == ColorMode::MIXED)) {
    m_mask |= kNeedBinarization;
    if (colorMode == ColorMode::MIXED) {
      m_mask |= kMixedOutput;
    }
    if (mixedOutput() && splittingOptions.isSplitOutput()) {
      m_mask |= kSplitOutput;
      if (splittingOptions.getSplittingMode() == SplittingMode::COLOR_FOREGROUND) {
        m_mask ^= kNeedBinarization;
      }
      if (needBinarization() && splittingOptions.isOriginalBackgroundEnabled()) {
        m_mask |= kOriginalBackground;
      }
    }
  }
  if (needBinarization()) {
    if (blackWhiteOptions.isSavitzkyGolaySmoothingEnabled()) {
      m_mask |= kSavitzkyGolaySmoothing;
    }
    if (blackWhiteOptions.isMorphologicalSmoothingEnabled()) {
      m_mask |= kMorphologicalSmoothing;
    }
    if (blackWhiteOptions.normalizeIllumination()) {
      m_mask |= kNormalizeIllumination;
    }
    if (blackWhiteOptions.getColorSegmenterOptions().isEnabled()) {
      m_mask |= kColorSegmentation;
      if (colorCommonOptions.getPosterizationOptions().isEnabled()) {
        m_mask |= kPosterize;
      }
    }
  } else {
    if (colorCommonOptions.normalizeIllumination()) {
      m_mask |= kNormalizeIllumination;
    }
    if (colorCommonOptions.getPosterizationOptions().isEnabled()) {
      m_mask |= kPosterize;
    }
  }
  if (colorCommonOptions.fillMargins()) {
    m_mask |= kFillMargins;
  }
  if (colorCommonOptions.fillOffcut()) {
    m_mask |= kFillOffcut;
  }
  if (colorCommonOptions.normalizeIllumination()) {
    m_mask |= kNormalizeIlluminationColor;
  }
}
}  // namespace output
