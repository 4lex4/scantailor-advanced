// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "Proximity.h"

#include <QLineF>
#include <QPointF>

#include <algorithm>
#include <array>
#include <cstddef>

Proximity::Proximity(const QPointF& p1, const QPointF& p2) {
  const double dx = p1.x() - p2.x();
  const double dy = p1.y() - p2.y();
  m_sqDist = dx * dx + dy * dy;  // dx * dy;
}

Proximity Proximity::pointAndLineSegment(const QPointF& pt, const QLineF& segment, QPointF* pointOnSegment) {
  if (segment.p1() == segment.p2()) {
    // Line segment is zero length.
    if (pointOnSegment) {
      *pointOnSegment = segment.p1();
    }
    return {pt, segment.p1()};
  }

  QLineF perpendicular(segment.normalVector());

  // Make the perpendicular pass through pt.
  perpendicular.translate(-perpendicular.p1());
  perpendicular.translate(pt);
  // Calculate intersection.
  QPointF intersection;
  segment.intersects(perpendicular, &intersection);

  const double dx1 = segment.p1().x() - intersection.x();
  const double dy1 = segment.p1().y() - intersection.y();
  const double dx2 = segment.p2().x() - intersection.x();
  const double dy2 = segment.p2().y() - intersection.y();
  const double dx12 = dx1 * dx2;
  const double dy12 = dy1 * dy2;
  if ((dx12 < 0.0) || (dy12 < 0.0) || ((dx12 == 0.0) && (dy12 == 0.0))) {
    // Intersection is on the segment.
    if (pointOnSegment) {
      *pointOnSegment = intersection;
    }
    return {intersection, pt};
  }

  const std::array<Proximity, 2> prx = {Proximity(segment.p1(), pt), Proximity(segment.p2(), pt)};
  const std::array<QPointF, 2> pts = {segment.p1(), segment.p2()};

  const auto* const minPrx = std::ranges::min_element(prx);
  if (pointOnSegment) {
    *pointOnSegment = pts[static_cast<std::size_t>(minPrx - prx.begin())];
  }
  return *minPrx;
}  // Proximity::pointAndLineSegment
