// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QColor>
#include <QPen>

#include "EditableSpline.h"

class EditableZoneSet;
class QPainter;
class QTransform;

class BasicSplineVisualizer {
 public:
  static constexpr QRgb kDefaultSolidColor{0xcc1420U};
  static constexpr QRgb kDefaultHighlightBrightColor{0xfffe00U};
  static constexpr QRgb kDefaultHighlightDarkColor{0xffa90eU};

  BasicSplineVisualizer();

  virtual ~BasicSplineVisualizer() = default;

  [[nodiscard]] QRgb solidColor() const { return m_solidColor; }

  [[nodiscard]] QRgb highlightBrightColor() const { return m_highlightBrightColor; }

  [[nodiscard]] QRgb highlightDarkColor() const { return m_highlightDarkColor; }

  void drawVertex(QPainter& painter, const QPointF& pt, const QColor& color);

  void drawSplines(QPainter& painter, const QTransform& toScreen, const EditableZoneSet& zones);

  virtual void drawSpline(QPainter& painter, const QTransform& toScreen, const EditableSpline::Ptr& spline);

  virtual void prepareForSpline(QPainter& painter, const EditableSpline::Ptr& spline);

 private:
  QRgb m_solidColor{kDefaultSolidColor};
  QRgb m_highlightBrightColor{kDefaultHighlightBrightColor};
  QRgb m_highlightDarkColor{kDefaultHighlightDarkColor};
  QPen m_pen;
};
