// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <cstdint>
#include <memory>

#include "Property.h"

class PropertyFactory;
class QDomDocument;
class QDomElement;
class QString;

namespace output {
class ZoneCategoryProperty : public Property {
 public:
  enum class ZoneCategory : std::uint8_t { MANUAL, AUTO };

  explicit ZoneCategoryProperty(ZoneCategory zoneCategory = ZoneCategory::MANUAL);

  explicit ZoneCategoryProperty(const QDomElement& el);

  static void registerIn(PropertyFactory& factory);

  [[nodiscard]] std::shared_ptr<Property> clone() const override;

  QDomElement toXml(QDomDocument& doc, const QString& name) const override;

  [[nodiscard]] ZoneCategory zoneCategory() const;

  void setZoneCategory(ZoneCategory zoneCategory);

 private:
  static std::shared_ptr<Property> construct(const QDomElement& el);

  static ZoneCategory zoneCategoryFromString(const QString& str);

  static QString zoneCategoryToString(ZoneCategory zoneCategory);


  static constexpr const char* m_propertyName{"ZoneCategoryProperty"};
  ZoneCategory m_zoneCategory;
};


inline ZoneCategoryProperty::ZoneCategory ZoneCategoryProperty::zoneCategory() const {
  return m_zoneCategory;
}

inline void ZoneCategoryProperty::setZoneCategory(ZoneCategoryProperty::ZoneCategory zoneCategory) {
  m_zoneCategory = zoneCategory;
}
}  // namespace output
