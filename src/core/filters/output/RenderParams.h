// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <cstdint>

#include "SplittingOptions.h"

namespace output {
class ColorParams;

class RenderParams {
 public:
  RenderParams() = default;

  explicit RenderParams(const ColorParams& colorParams, const SplittingOptions& splittingOptions);

  [[nodiscard]] bool fillOffcut() const;

  [[nodiscard]] bool fillMargins() const;

  [[nodiscard]] bool normalizeIllumination() const;

  [[nodiscard]] bool normalizeIlluminationColor() const;

  [[nodiscard]] bool needBinarization() const;

  [[nodiscard]] bool mixedOutput() const;

  [[nodiscard]] bool binaryOutput() const;

  [[nodiscard]] bool needSavitzkyGolaySmoothing() const;

  [[nodiscard]] bool needMorphologicalSmoothing() const;

  [[nodiscard]] bool splitOutput() const;

  [[nodiscard]] bool originalBackground() const;

  [[nodiscard]] bool needColorSegmentation() const;

  [[nodiscard]] bool posterize() const;

 private:
  static constexpr std::uint16_t kFillMargins{1U << 0U};
  static constexpr std::uint16_t kNormalizeIllumination{1U << 1U};
  static constexpr std::uint16_t kNeedBinarization{1U << 2U};
  static constexpr std::uint16_t kMixedOutput{1U << 3U};
  static constexpr std::uint16_t kNormalizeIlluminationColor{1U << 4U};
  static constexpr std::uint16_t kSavitzkyGolaySmoothing{1U << 5U};
  static constexpr std::uint16_t kMorphologicalSmoothing{1U << 6U};
  static constexpr std::uint16_t kSplitOutput{1U << 7U};
  static constexpr std::uint16_t kOriginalBackground{1U << 8U};
  static constexpr std::uint16_t kColorSegmentation{1U << 9U};
  static constexpr std::uint16_t kPosterize{1U << 10U};
  static constexpr std::uint16_t kFillOffcut{1U << 11U};

  std::uint16_t m_mask{0};
};


inline bool RenderParams::fillMargins() const {
  return (m_mask & kFillMargins) != 0;
}

inline bool RenderParams::normalizeIllumination() const {
  return (m_mask & kNormalizeIllumination) != 0;
}

inline bool RenderParams::normalizeIlluminationColor() const {
  return (m_mask & kNormalizeIlluminationColor) != 0;
}

inline bool RenderParams::needBinarization() const {
  return (m_mask & kNeedBinarization) != 0;
}

inline bool RenderParams::mixedOutput() const {
  return (m_mask & kMixedOutput) != 0;
}

inline bool RenderParams::binaryOutput() const {
  return needBinarization() && !mixedOutput();
}

inline bool RenderParams::needSavitzkyGolaySmoothing() const {
  return (m_mask & kSavitzkyGolaySmoothing) != 0;
}

inline bool RenderParams::needMorphologicalSmoothing() const {
  return (m_mask & kMorphologicalSmoothing) != 0;
}

inline bool RenderParams::splitOutput() const {
  return (m_mask & kSplitOutput) != 0;
}

inline bool RenderParams::originalBackground() const {
  return (m_mask & kOriginalBackground) != 0;
}

inline bool RenderParams::needColorSegmentation() const {
  return (m_mask & kColorSegmentation) != 0;
}

inline bool RenderParams::posterize() const {
  return (m_mask & kPosterize) != 0;
}

inline bool RenderParams::fillOffcut() const {
  return (m_mask & kFillOffcut) != 0;
}
}  // namespace output
