// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "PropertySet.h"

#include <QDomDocument>

#include <memory>

#include "Property.h"
#include "PropertyFactory.h"

PropertySet::PropertySet(const QDomElement& el, const PropertyFactory& factory) {
  const QString propertyStr("property");
  QDomNode node(el.firstChild());

  for (; !node.isNull(); node = node.nextSibling()) {
    if (!node.isElement()) {
      continue;
    }
    if (node.nodeName() != propertyStr) {
      continue;
    }

    const QDomElement propEl(node.toElement());
    const std::shared_ptr<Property> prop = factory.construct(propEl);
    if (prop) {
      const Property& propRef = *prop;
      m_props[typeid(propRef)] = prop;
    }
  }
}

PropertySet::PropertySet(const PropertySet& other) {
  m_props.reserve(other.m_props.size());
  for (const auto& [type, prop] : other.m_props) {
    m_props[type] = prop->clone();
  }
}

PropertySet& PropertySet::operator=(const PropertySet& other) {
  PropertySet(other).swap(*this);
  return *this;
}

QDomElement PropertySet::toXml(QDomDocument& doc, const QString& name) const {
  const QString propertyStr("property");
  QDomElement propsEl(doc.createElement(name));

  for (const auto& [type, prop] : m_props) {
    propsEl.appendChild(prop->toXml(doc, propertyStr));
  }
  return propsEl;
}
