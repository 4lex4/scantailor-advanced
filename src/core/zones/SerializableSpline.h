// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QPointF>
#include <QPolygonF>
#include <QVector>
#include <functional>

class EditableSpline;
class QTransform;
class QDomDocument;
class QDomElement;
class QString;

class SerializableSpline {
 public:
  explicit SerializableSpline(const EditableSpline& spline);

  explicit SerializableSpline(const QDomElement& el);

  explicit SerializableSpline(const QPolygonF& polygon);

  QDomElement toXml(QDomDocument& doc, const QString& name) const;

  [[nodiscard]] SerializableSpline transformed(const QTransform& xform) const;

  [[nodiscard]] SerializableSpline transformed(const std::function<QPointF(const QPointF&)>& xform) const;

  [[nodiscard]] QPolygonF toPolygon() const { return QPolygonF(m_points); }

 private:
  QVector<QPointF> m_points;
};
