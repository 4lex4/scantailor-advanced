// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ZoneInteractionContext.h"

#include "EditableSpline.h"
#include "SplineVertex.h"
#include "ZoneContextMenuInteraction.h"
#include "ZoneCreationInteraction.h"
#include "ZoneDefaultInteraction.h"
#include "ZoneDragInteraction.h"
#include "ZoneVertexDragInteraction.h"

ZoneInteractionContext::ZoneInteractionContext(ImageViewBase& imageView, EditableZoneSet& zones)
    : m_imageView(&imageView),
      m_zones(&zones),
      m_defaultInteractionCreator([this]() { return createStdDefaultInteraction(); }),
      m_zoneCreationInteractionCreator([this](auto& context) { return createStdZoneCreationInteraction(context); }),
      m_vertexDragInteractionCreator(
          [this](auto& context, auto& vertex, auto& handle) { return createStdVertexDragInteraction(context, vertex, handle); }),
      m_zoneDragInteractionCreator([this](auto& context, auto& zone) { return createStdZoneDragInteraction(context, zone); }),
      m_contextMenuInteractionCreator([this](auto& context) { return createStdContextMenuInteraction(context); }),
      m_showPropertiesCommand(&ZoneInteractionContext::showPropertiesStub) {}

ZoneInteractionContext::~ZoneInteractionContext() = default;

InteractionHandler* ZoneInteractionContext::createStdDefaultInteraction() {
  // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
  return new ZoneDefaultInteraction(*this);
}

InteractionHandler* ZoneInteractionContext::createStdZoneCreationInteraction(InteractionState& interaction) {
  // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
  return new ZoneCreationInteraction(*this, interaction);
}

InteractionHandler* ZoneInteractionContext::createStdVertexDragInteraction(InteractionState& interaction,
                                                                           const EditableSpline::Ptr& spline,
                                                                           const SplineVertex::Ptr& vertex) {
  // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
  return new ZoneVertexDragInteraction(*this, interaction, spline, vertex);
}

InteractionHandler* ZoneInteractionContext::createStdZoneDragInteraction(InteractionState& interaction,
                                                                         const EditableSpline::Ptr& spline) {
  // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
  return new ZoneDragInteraction(*this, interaction, spline);
}

InteractionHandler* ZoneInteractionContext::createStdContextMenuInteraction(InteractionState& interaction) {
  return ZoneContextMenuInteraction::create(*this, interaction);
}
