// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ColorParams.h"

#include <QDomDocument>
#include <QDomElement>
#include <QString>
#include <QStringLiteral>

namespace output {
ColorParams::ColorParams(const QDomElement& el)
    : m_colorMode(parseColorMode(el.attribute("colorMode"))),
      m_colorCommonOptions(el.namedItem("color-or-grayscale").toElement()),
      m_bwOptions(el.namedItem("bw").toElement()) {}

QDomElement ColorParams::toXml(QDomDocument& doc, const QString& name) const {
  QDomElement el(doc.createElement(name));
  el.setAttribute("colorMode", formatColorMode(m_colorMode));
  el.appendChild(m_colorCommonOptions.toXml(doc, "color-or-grayscale"));
  el.appendChild(m_bwOptions.toXml(doc, "bw"));
  return el;
}

ColorMode ColorParams::parseColorMode(const QString& str) {
  if (str == "colorOrGray") {
    return ColorMode::COLOR_GRAYSCALE;
  } else if (str == "mixed") {
    return ColorMode::MIXED;
  } else {
    return ColorMode::BLACK_AND_WHITE;
  }
}

QString ColorParams::formatColorMode(const ColorMode mode) {
  switch (mode) {
    case ColorMode::BLACK_AND_WHITE:
      return QStringLiteral("bw");
    case ColorMode::COLOR_GRAYSCALE:
      return QStringLiteral("colorOrGray");
    case ColorMode::MIXED:
      return QStringLiteral("mixed");
  }
  return {};
}
}  // namespace output
