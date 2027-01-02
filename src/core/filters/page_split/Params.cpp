// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "Params.h"

#include <QDomDocument>
#include <utility>

#include "AutoManualMode.h"
#include "Dependencies.h"
#include "PageLayout.h"

namespace page_split {
Params::Params(PageLayout layout, const Dependencies& deps, const AutoManualMode splitLineMode)
    : m_layout(std::move(layout)), m_deps(deps), m_splitLineMode(splitLineMode) {}

Params::Params(const QDomElement& el)
    : m_layout(el.namedItem("pages").toElement()),
      m_deps(el.namedItem("dependencies").toElement()),
      m_splitLineMode(el.attribute("mode") == "manual" ? AutoManualMode::MODE_MANUAL : AutoManualMode::MODE_AUTO) {}

Params::~Params() = default;

QDomElement Params::toXml(QDomDocument& doc, const QString& name) const {
  QDomElement el(doc.createElement(name));
  el.setAttribute("mode", m_splitLineMode == AutoManualMode::MODE_AUTO ? "auto" : "manual");
  el.appendChild(m_layout.toXml(doc, "pages"));
  el.appendChild(m_deps.toXml(doc, "dependencies"));
  return el;
}
}  // namespace page_split
