// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "Utils.h"

namespace foundation {
QString Utils::doubleToString(double val) {
  constexpr int kDoublePrecision = 16;
  return QString::number(val, 'g', kDoublePrecision);
}
}  // namespace foundation
