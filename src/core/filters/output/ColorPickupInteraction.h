// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QCoreApplication>
#include <QRect>
#include <array>
#include <cstdint>
#include <memory>

#include "EditableZoneSet.h"
#include "FillColorProperty.h"
#include "InteractionHandler.h"
#include "InteractionState.h"

class ZoneInteractionContext;
class QShortcut;

namespace output {
class ColorPickupInteraction : public InteractionHandler {
  Q_DECLARE_TR_FUNCTIONS(ColorPickupInteraction)
 public:
  ColorPickupInteraction(EditableZoneSet& zones, ZoneInteractionContext& context);

  ~ColorPickupInteraction() override;

  void startInteraction(const EditableZoneSet::Zone& zone, InteractionState& interaction);

  [[nodiscard]] bool isActive(const InteractionState& interaction) const;

 protected:
  void onPaint(QPainter& painter, const InteractionState& interaction) override;

  void onMousePressEvent(QMouseEvent* event, InteractionState& interaction) override;

  void onMouseMoveEvent(QMouseEvent* event, InteractionState& interaction) override;

 private:
  void takeColor();

  [[nodiscard]] QRect targetBoundingRect() const;

  void switchToDefaultInteraction();

  static uint32_t bitMixColor(uint32_t color);

  static uint32_t bitUnmixColor(uint32_t mixed);

  EditableZoneSet& m_zones;
  ZoneInteractionContext& m_context;
  InteractionState::Captor m_interaction;
  std::shared_ptr<FillColorProperty> m_fillColorProp;
  int m_dontDrawCircle{ 0 };
  std::unique_ptr<QShortcut> m_cancelShortcut;

  static const std::array<std::array<std::uint32_t, 256>, 3> m_sBitMixingLUT;
  static const std::array<std::array<std::uint32_t, 256>, 3> m_sBitUnmixingLUT;
};
}  // namespace output
