// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "Params.h"

#include <QDomDocument>

#include "AutoManualMode.h"
#include "Dependencies.h"
#include "foundation/Utils.h"

using namespace foundation;

namespace deskew {
Params::Params(const double deskewAngleDeg, const Dependencies& deps, const AutoManualMode mode)
    : m_deskewAngleDeg(deskewAngleDeg), m_deps(deps), m_mode(mode) {}

Params::Params(const QDomElement& deskewEl)
    : m_deskewAngleDeg(deskewEl.attribute("angle").toDouble()),
      m_deps(deskewEl.namedItem("dependencies").toElement()),
      m_mode(deskewEl.attribute("mode") == "manual" ? AutoManualMode::MODE_MANUAL : AutoManualMode::MODE_AUTO) {}

Params::~Params() = default;

QDomElement Params::toXml(QDomDocument& doc, const QString& name) const {
  QDomElement el(doc.createElement(name));
  el.setAttribute("mode", m_mode == AutoManualMode::MODE_AUTO ? "auto" : "manual");
  el.setAttribute("angle", Utils::doubleToString(m_deskewAngleDeg));
  el.appendChild(m_deps.toXml(doc, "dependencies"));
  return el;
}
}  // namespace deskew
