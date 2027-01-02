// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "OrthogonalRotation.h"

#include <QDomDocument>
#include <QDomElement>
#include <QPointF>
#include <QSize>
#include <QString>
#include <QTransform>
#include <cassert>

namespace {
constexpr int kQuarterTurnDegrees{ 90 };
constexpr int kHalfTurnDegrees{ 180 };
constexpr int kThreeQuarterTurnDegrees{ 270 };
constexpr int kFullTurnDegrees{ 360 };
}  // namespace

OrthogonalRotation::OrthogonalRotation() : m_degrees(0) {}

OrthogonalRotation::OrthogonalRotation(const QDomElement& el) : m_degrees(el.attribute("degrees").toInt()) {}

int OrthogonalRotation::toDegrees() const {
  return m_degrees;
}

void OrthogonalRotation::nextClockwiseDirection() {
  m_degrees += kQuarterTurnDegrees;
  if (m_degrees == kFullTurnDegrees) {
    m_degrees = 0;
  }
}

void OrthogonalRotation::prevClockwiseDirection() {
  m_degrees -= kQuarterTurnDegrees;
  if (m_degrees == -kQuarterTurnDegrees) {
    m_degrees = kThreeQuarterTurnDegrees;
  }
}

QSize OrthogonalRotation::rotate(const QSize& dimensions) const {
  if ((m_degrees == kQuarterTurnDegrees) || (m_degrees == kThreeQuarterTurnDegrees)) {
    return { dimensions.height(), dimensions.width() };
  } else {
    return dimensions;
  }
}

QSize OrthogonalRotation::unrotate(const QSize& dimensions) const {
  return rotate(dimensions);
}

QSizeF OrthogonalRotation::rotate(const QSizeF& dimensions) const {
  if ((m_degrees == kQuarterTurnDegrees) || (m_degrees == kThreeQuarterTurnDegrees)) {
    return { dimensions.height(), dimensions.width() };
  } else {
    return dimensions;
  }
}

QSizeF OrthogonalRotation::unrotate(const QSizeF& dimensions) const {
  return rotate(dimensions);
}

QPointF OrthogonalRotation::rotate(const QPointF& point, const double xmax, const double ymax) const {
  QPointF rotated;

  switch (m_degrees) {
    case 0:
      rotated = point;
      break;
    case kQuarterTurnDegrees:
      rotated.setX(ymax - point.y());
      rotated.setY(point.x());
      break;
    case kHalfTurnDegrees:
      rotated.setX(xmax - point.x());
      rotated.setY(ymax - point.y());
      break;
    case kThreeQuarterTurnDegrees:
      rotated.setX(point.y());
      rotated.setY(xmax - point.x());
      break;
    default:
      assert(!"Unreachable");
  }
  return rotated;
}

QPointF OrthogonalRotation::unrotate(const QPointF& point, const double xmax, const double ymax) const {
  QPointF unrotated;

  switch (m_degrees) {
    case 0:
      unrotated = point;
      break;
    case kQuarterTurnDegrees:
      unrotated.setX(point.y());
      unrotated.setY(xmax - point.x());
      break;
    case kHalfTurnDegrees:
      unrotated.setX(xmax - point.x());
      unrotated.setY(ymax - point.y());
      break;
    case kThreeQuarterTurnDegrees:
      unrotated.setX(ymax - point.y());
      unrotated.setY(point.x());
      break;
    default:
      assert(!"Unreachable");
  }
  return unrotated;
}

QTransform OrthogonalRotation::transform(const QSizeF& dimensions) const {
  QTransform t;

  switch (m_degrees) {
    case 0:
      return t;
    case kQuarterTurnDegrees:
      t.translate(dimensions.height(), 0);
      break;
    case kHalfTurnDegrees:
      t.translate(dimensions.width(), dimensions.height());
      break;
    case kThreeQuarterTurnDegrees:
      t.translate(0, dimensions.width());
      break;
    default:
      assert(!"Unreachable");
  }

  t.rotate(m_degrees);
  return t;
}

QDomElement OrthogonalRotation::toXml(QDomDocument& doc, const QString& name) const {
  QDomElement el(doc.createElement(name));
  el.setAttribute("degrees", m_degrees);
  return el;
}

bool OrthogonalRotation::operator==(const OrthogonalRotation& other) const {
  return m_degrees == other.m_degrees;
}

bool OrthogonalRotation::operator!=(const OrthogonalRotation& other) const {
  return !(*this == other);
}
