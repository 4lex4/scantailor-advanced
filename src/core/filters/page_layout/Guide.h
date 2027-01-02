// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QDomElement>
#include <QtCore>

namespace page_layout {
class Guide {
 public:
  Guide();

  Guide(Qt::Orientation orientation, double position);

  explicit Guide(const QLineF& line);

  explicit Guide(const QDomElement& el);

  QDomElement toXml(QDomDocument& doc, const QString& name) const;

  explicit operator QLineF() const;

  [[nodiscard]] Qt::Orientation getOrientation() const;

  [[nodiscard]] double getPosition() const;

  void setPosition(double position);

 private:
  static Qt::Orientation lineOrientation(const QLineF& line);

  static QString orientationToString(Qt::Orientation orientation);

  static Qt::Orientation orientationFromString(const QString& str);

  Qt::Orientation m_orientation;
  double m_position;
};


inline Qt::Orientation Guide::getOrientation() const {
  return m_orientation;
}

inline double Guide::getPosition() const {
  return m_position;
}

inline void Guide::setPosition(double position) {
  Guide::m_position = position;
}
}  // namespace page_layout