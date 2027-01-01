// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "SplineSegment.h"

#include <QPointF>
#include <cassert>
#include <utility>

#include "SplineVertex.h"

SplineSegment::SplineSegment(SplineVertex::Ptr prev, SplineVertex::Ptr next)
    : m_prev(std::move(prev)), m_next(std::move(next)) {}

SplineVertex::Ptr SplineSegment::splitAt(const QPointF& pt) {
  assert(isValid());
  return m_prev->insertAfter(pt);
}

bool SplineSegment::isValid() const {
  return m_prev && m_next && m_prev->next(SplineVertex::Loop::LOOP_IF_BRIDGED) == m_next;
}
