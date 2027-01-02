// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "DepthPerception.h"

#include <foundation/Utils.h>

#include <algorithm>

using namespace foundation;

namespace output {
DepthPerception::DepthPerception() : m_value(defaultValue()) {}

DepthPerception::DepthPerception(double value) : m_value(std::clamp(value, minValue(), maxValue())) {}

DepthPerception::DepthPerception(const QString& fromString) {
  bool ok = false;
  m_value = fromString.toDouble(&ok);
  if (!ok) {
    m_value = defaultValue();
  } else {
    m_value = std::clamp(m_value, minValue(), maxValue());
  }
}

QString DepthPerception::toString() const {
  return Utils::doubleToString(m_value);
}

void DepthPerception::setValue(double value) {
  m_value = std::clamp(value, minValue(), maxValue());
}
}  // namespace output