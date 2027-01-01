// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QColor>
#include <QObject>
#include <QtGlobal>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "BasicSplineVisualizer.h"
#include "EditableSpline.h"
#include "EditableZoneSet.h"
#include "InteractionHandler.h"
#include "InteractionState.h"
#include "PropertySet.h"
#include "ZoneContextMenuItem.h"

class ZoneInteractionContext;
class QPainter;
class QMenu;

// NOLINTNEXTLINE(misc-multiple-inheritance)
class ZoneContextMenuInteraction : public QObject, public InteractionHandler {
  Q_OBJECT
 public:
  struct StandardMenuItems {
    ZoneContextMenuItem propertiesItem;
    ZoneContextMenuItem deleteItem;
  };

  using MenuCustomizer
      = std::function<std::vector<ZoneContextMenuItem>(const EditableZoneSet::Zone&, const StandardMenuItems&)>;

  /**
   * \note This factory method will return null if there are no zones
   *       under the mouse pointer.
   */
  static ZoneContextMenuInteraction* create(ZoneInteractionContext& context, InteractionState& interaction);

  /**
   * Same as above, plus a menu customization callback.
   */
  static ZoneContextMenuInteraction* create(ZoneInteractionContext& context,
                                            InteractionState& interaction,
                                            const MenuCustomizer& menuCustomizer);

  ~ZoneContextMenuInteraction() override;

 protected:
  class Zone : public EditableZoneSet::Zone {
   public:
    explicit Zone(const EditableZoneSet::Zone& zone) : EditableZoneSet::Zone(zone) {}

    [[nodiscard]] const QColor& color() const { return m_color; }

    void setColor(const QColor& color) { m_color = color; }

   private:
    QColor m_color;
  };


  static std::vector<Zone> zonesUnderMouse(ZoneInteractionContext& context);

  ZoneContextMenuInteraction(ZoneInteractionContext& context,
                             InteractionState& interaction,
                             const MenuCustomizer& menuCustomizer,
                             std::vector<Zone>& selectableZones);

  ZoneInteractionContext& context() { return m_context; }

  void onPaint(QPainter& painter, const InteractionState& interaction) override;

 private slots:

  void menuAboutToHide();

  void highlightItem(int zoneIdx);

 private:
  class OrderByArea;

  class Visualizer : public BasicSplineVisualizer {
   public:
    ~Visualizer() override = default;

    void switchToFillMode(const QColor& color);

    void switchToStrokeMode();

    void prepareForSpline(QPainter& painter, const EditableSpline::Ptr& spline) override;

   private:
    QColor m_color;
  };


  static std::vector<ZoneContextMenuItem> defaultMenuCustomizer(const EditableZoneSet::Zone& zone,
                                                                const StandardMenuItems& stdItems);

  void menuItemTriggered(InteractionState& interaction, const ZoneContextMenuItem::Callback& callback);

  InteractionHandler* deleteRequest(const EditableZoneSet::Zone& zone);

  InteractionHandler* propertiesRequest(const EditableZoneSet::Zone& zone);

  ZoneContextMenuItem propertiesMenuItemFor(const EditableZoneSet::Zone& zone);

  ZoneContextMenuItem deleteMenuItemFor(const EditableZoneSet::Zone& zone);

  ZoneInteractionContext& m_context;
  std::vector<Zone> m_selectableZones;
  InteractionState::Captor m_interaction;
  Visualizer m_visualizer;
  std::unique_ptr<QMenu> m_menu;
  int m_highlightedZoneIdx{ -1 };
  bool m_menuItemTriggered{ false };
#ifdef Q_OS_MAC
  int m_extraDelaysDone{ 0 };
#endif
};
