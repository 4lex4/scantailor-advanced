// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ColorInterpolation.h"

#include <QColor>

#include <algorithm>

namespace imageproc {
QColor colorInterpolation(const QColor& from, const QColor& to, double dist) {
  dist = std::clamp(dist, 0.0, 1.0);

  float r1 = 0.0F;
  float g1 = 0.0F;
  float b1 = 0.0F;
  float a1 = 0.0F;
  float r2 = 0.0F;
  float g2 = 0.0F;
  float b2 = 0.0F;
  float a2 = 0.0F;
  from.getRgbF(&r1, &g1, &b1, &a1);
  to.getRgbF(&r2, &g2, &b2, &a2);

  const float r = r1 + (r2 - r1) * static_cast<float>(dist);
  const float g = g1 + (g2 - g1) * static_cast<float>(dist);
  const float b = b1 + (b2 - b1) * static_cast<float>(dist);
  const float a = a1 + (a2 - a1) * static_cast<float>(dist);
  return QColor::fromRgbF(r, g, b, a);
}
}  // namespace imageproc
