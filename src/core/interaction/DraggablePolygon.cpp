// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "DraggablePolygon.h"

#include <QPointF>
#include <Qt>
#include <limits>

#include "Proximity.h"

DraggablePolygon::DraggablePolygon() = default;

int DraggablePolygon::proximityPriority() const {
  return m_proximityPriority;
}

Proximity DraggablePolygon::proximity(const QPointF& mousePos) {
  const double value = polygonPosition().containsPoint(mousePos, Qt::WindingFill) ? 0 : std::numeric_limits<double>::max();
  return Proximity::fromSqDist(value);
}

void DraggablePolygon::dragInitiated(const QPointF& mousePos) {
  m_initialMousePos = mousePos;
  m_initialPolygonPos = polygonPosition();
}

void DraggablePolygon::dragContinuation(const QPointF& mousePos, [[maybe_unused]] Qt::KeyboardModifiers mask) {
  polygonMoveRequest(m_initialPolygonPos.translated(mousePos - m_initialMousePos));
}
