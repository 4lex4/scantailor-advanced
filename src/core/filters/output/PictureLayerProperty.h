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
class PictureLayerProperty : public Property {
 public:
  enum class Layer : std::uint8_t { NO_OP, ERASER1, PAINTER2, ERASER3 };

  explicit PictureLayerProperty(Layer layer = Layer::NO_OP);

  explicit PictureLayerProperty(const QDomElement& el);

  static void registerIn(PropertyFactory& factory);

  [[nodiscard]] std::shared_ptr<Property> clone() const override;

  QDomElement toXml(QDomDocument& doc, const QString& name) const override;

  [[nodiscard]] Layer layer() const;

  void setLayer(Layer layer);

 private:
  static std::shared_ptr<Property> construct(const QDomElement& el);

  static Layer layerFromString(const QString& str);

  static QString layerToString(Layer layer);


  static constexpr const char* m_propertyName{"PictureZoneProperty"};
  Layer m_layer;
};


inline PictureLayerProperty::Layer PictureLayerProperty::layer() const {
  return m_layer;
}

inline void PictureLayerProperty::setLayer(PictureLayerProperty::Layer layer) {
  m_layer = layer;
}
}  // namespace output
