// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "EditableSpline.h"

#include <QPointF>
#include <QPolygonF>
#include <cassert>

#include "SerializableSpline.h"
#include "SplineSegment.h"
#include "SplineVertex.h"

EditableSpline::EditableSpline() {
  m_sentinel->init();
}

EditableSpline::EditableSpline(const SerializableSpline& spline) {
  m_sentinel->init();

  for (const QPointF& pt : spline.toPolygon()) {
    appendVertex(pt);
  }

  const SplineVertex::Ptr lastVertex(this->lastVertex());
  if (lastVertex && (firstVertex()->point() == lastVertex->point())) {
    lastVertex->remove();
  }

  setBridged(true);
}

EditableSpline::~EditableSpline() {
  m_sentinel->finalize();
}

void EditableSpline::appendVertex(const QPointF& pt) {
  m_sentinel->insertBefore(pt);
}

bool EditableSpline::hasAtLeastSegments(int num) const {
  for (SegmentIterator it(*this); num > 0 && it.hasNext(); it.next()) {
    --num;
  }
  return num == 0;
}

QPolygonF EditableSpline::toPolygon() const {
  QPolygonF poly;

  SplineVertex::Ptr vertex(firstVertex());
  for (; vertex; vertex = vertex->next(SplineVertex::Loop::NO_LOOP)) {
    poly.push_back(vertex->point());
  }

  vertex = lastVertex()->next(SplineVertex::Loop::LOOP_IF_BRIDGED);
  if (vertex) {
    poly.push_back(vertex->point());
  }
  return poly;
}

/*======================== Spline::SegmentIterator =======================*/

bool EditableSpline::SegmentIterator::hasNext() const {
  return m_nextVertex && m_nextVertex->next(SplineVertex::Loop::LOOP_IF_BRIDGED);
}

SplineSegment EditableSpline::SegmentIterator::next() {
  assert(hasNext());

  const SplineVertex::Ptr origin(m_nextVertex);
  m_nextVertex = m_nextVertex->next(SplineVertex::Loop::NO_LOOP);
  if (!m_nextVertex) {
    return {origin, origin->next(SplineVertex::Loop::LOOP_IF_BRIDGED)};
  } else {
    return {origin, m_nextVertex};
  }
}
