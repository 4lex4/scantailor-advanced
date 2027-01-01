// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QLineF>
#include <QPointF>

#include "SplineVertex.h"

class SplineSegment {
 public:
  SplineSegment() = default;

  SplineSegment(SplineVertex::Ptr prev, SplineVertex::Ptr next);

  [[nodiscard]] const SplineVertex::Ptr& prev() const { return m_prev; }

  [[nodiscard]] const SplineVertex::Ptr& next() const { return m_next; }

  SplineVertex::Ptr splitAt(const QPointF& pt);

  [[nodiscard]] bool isValid() const;

  bool operator==(const SplineSegment& other) const { return m_prev == other.m_prev && m_next == other.m_next; }

  [[nodiscard]] QLineF toLine() const { return {m_prev->point(), m_next->point()}; }

 private:
  SplineVertex::Ptr m_prev;
  SplineVertex::Ptr m_next;
};
