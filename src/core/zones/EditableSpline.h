// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QPolygonF>
#include <memory>

#include "SplineSegment.h"
#include "SplineVertex.h"

class SerializableSpline;

class EditableSpline {
 public:
  using Ptr = std::shared_ptr<EditableSpline>;

  class SegmentIterator {
   public:
    explicit SegmentIterator(const EditableSpline& spline) : m_nextVertex(spline.firstVertex()) {}

    [[nodiscard]] bool hasNext() const;

    SplineSegment next();

   private:
    SplineVertex::Ptr m_nextVertex;
  };

  EditableSpline();

  explicit EditableSpline(const SerializableSpline& spline);

  EditableSpline(const EditableSpline&) = delete;
  EditableSpline& operator=(const EditableSpline&) = delete;
  EditableSpline(EditableSpline&&) = delete;
  EditableSpline& operator=(EditableSpline&&) = delete;

  virtual ~EditableSpline();

  void appendVertex(const QPointF& pt);

  [[nodiscard]] SplineVertex::Ptr firstVertex() const { return m_sentinel->firstVertex(); }

  [[nodiscard]] SplineVertex::Ptr lastVertex() const { return m_sentinel->lastVertex(); }

  [[nodiscard]] bool hasAtLeastSegments(int num) const;

  [[nodiscard]] bool bridged() const { return m_sentinel->bridged(); }

  void setBridged(bool bridged) { m_sentinel->setBridged(bridged); }

  [[nodiscard]] QPolygonF toPolygon() const;

 private:
  std::shared_ptr<SentinelSplineVertex> m_sentinel = std::make_shared<SentinelSplineVertex>();
};
