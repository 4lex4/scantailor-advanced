// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "PictureZonePropDialog.h"

#include <QDialog>
#include <QObject>
#include <QRadioButton>
#include <QWidget>
#include <memory>
#include <qtmetamacros.h>
#include <utility>

#include "PictureLayerProperty.h"
#include "PropertySet.h"

namespace output {
PictureZonePropDialog::PictureZonePropDialog(std::shared_ptr<PropertySet> props, QWidget* parent)
    : QDialog(parent), m_props(std::move(props)) {
  ui.setupUi(this);

  switch (m_props->locateOrDefault<PictureLayerProperty>()->layer()) {
    case PictureLayerProperty::Layer::NO_OP:
      break;
    case PictureLayerProperty::Layer::ERASER1:
      ui.eraser1->setChecked(true);
      break;
    case PictureLayerProperty::Layer::PAINTER2:
      ui.painter2->setChecked(true);
      break;
    case PictureLayerProperty::Layer::ERASER3:
      ui.eraser3->setChecked(true);
      break;
  }

  connect(ui.eraser1, &QRadioButton::toggled, this, &PictureZonePropDialog::itemToggled);
  connect(ui.painter2, &QRadioButton::toggled, this, &PictureZonePropDialog::itemToggled);
  connect(ui.eraser3, &QRadioButton::toggled, this, &PictureZonePropDialog::itemToggled);
}

void PictureZonePropDialog::itemToggled([[maybe_unused]] bool selected) {
  PictureLayerProperty::Layer layer = PictureLayerProperty::Layer::NO_OP;

  const QObject* const obj = sender();
  if (obj == ui.eraser1) {
    layer = PictureLayerProperty::Layer::ERASER1;
  } else if (obj == ui.painter2) {
    layer = PictureLayerProperty::Layer::PAINTER2;
  } else if (obj == ui.eraser3) {
    layer = PictureLayerProperty::Layer::ERASER3;
  }

  m_props->locateOrCreate<PictureLayerProperty>()->setLayer(layer);

  emit updated();
}
}  // namespace output