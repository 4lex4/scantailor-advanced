// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "UnitsConverter.h"

#include <QTransform>

#include "Dpm.h"
#include "Units.h"

namespace {
constexpr double kMillimetresPerMeter{ 1000.0 };
constexpr double kCentimetresPerMeter{ 100.0 };
constexpr double kMillimetresPerCentimetre{ 10.0 };
}  // namespace

UnitsConverter::UnitsConverter(const Dpi& dpi) : m_dpi(dpi) {}

void UnitsConverter::convert(double& horizontalValue, double& verticalValue, Units fromUnits, Units toUnits) const {
  if (m_dpi.isNull() || (fromUnits == toUnits)) {
    return;
  }

  const auto dpm = Dpm(m_dpi);
  switch (fromUnits) {
    case Units::PIXELS:
      switch (toUnits) {
        case Units::MILLIMETRES:
          horizontalValue = horizontalValue / dpm.horizontal() * kMillimetresPerMeter;
          verticalValue = verticalValue / dpm.vertical() * kMillimetresPerMeter;
          break;
        case Units::CENTIMETRES:
          horizontalValue = horizontalValue / dpm.horizontal() * kCentimetresPerMeter;
          verticalValue = verticalValue / dpm.vertical() * kCentimetresPerMeter;
          break;
        case Units::INCHES:
          horizontalValue /= m_dpi.horizontal();
          verticalValue /= m_dpi.vertical();
          break;
        default:
          break;
      }
      break;
    case Units::MILLIMETRES:
      switch (toUnits) {
        case Units::PIXELS:
          horizontalValue = horizontalValue / kMillimetresPerMeter * dpm.horizontal();
          verticalValue = verticalValue / kMillimetresPerMeter * dpm.vertical();
          break;
        case Units::CENTIMETRES:
          horizontalValue = horizontalValue / kMillimetresPerCentimetre;
          verticalValue = verticalValue / kMillimetresPerCentimetre;
          break;
        case Units::INCHES:
          horizontalValue = horizontalValue / kMillimetresPerMeter * dpm.horizontal() / m_dpi.horizontal();
          verticalValue = verticalValue / kMillimetresPerMeter * dpm.vertical() / m_dpi.vertical();
          break;
        default:
          break;
      }
      break;
    case Units::CENTIMETRES:
      switch (toUnits) {
        case Units::PIXELS:
          horizontalValue = horizontalValue / kCentimetresPerMeter * dpm.horizontal();
          verticalValue = verticalValue / kCentimetresPerMeter * dpm.vertical();
          break;
        case Units::MILLIMETRES:
          horizontalValue = horizontalValue * kMillimetresPerCentimetre;
          verticalValue = verticalValue * kMillimetresPerCentimetre;
          break;
        case Units::INCHES:
          horizontalValue = horizontalValue / kCentimetresPerMeter * dpm.horizontal() / m_dpi.horizontal();
          verticalValue = verticalValue / kCentimetresPerMeter * dpm.vertical() / m_dpi.vertical();
          break;
        default:
          break;
      }
      break;
    case Units::INCHES:
      switch (toUnits) {
        case Units::PIXELS:
          horizontalValue *= m_dpi.horizontal();
          verticalValue *= m_dpi.vertical();
          break;
        case Units::MILLIMETRES:
          horizontalValue = horizontalValue * m_dpi.horizontal() / dpm.horizontal() * kMillimetresPerMeter;
          verticalValue = verticalValue * m_dpi.vertical() / dpm.vertical() * kMillimetresPerMeter;
          break;
        case Units::CENTIMETRES:
          horizontalValue = horizontalValue * m_dpi.horizontal() / dpm.horizontal() * kCentimetresPerMeter;
          verticalValue = verticalValue * m_dpi.vertical() / dpm.vertical() * kCentimetresPerMeter;
          break;
        default:
          break;
      }
      break;
  }
}

QTransform UnitsConverter::transform(Units fromUnits, Units toUnits) const {
  double xScaleFactor = 1.0;
  double yScaleFactor = 1.0;
  convert(xScaleFactor, yScaleFactor, fromUnits, toUnits);
  return QTransform().scale(xScaleFactor, yScaleFactor);
}
