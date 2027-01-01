// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ZoneContextMenuInteraction.h"

#include <QAction>
#include <QColor>
#include <QCursor>
#include <QDebug>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <Qt>
#include <QtTypes>
#include <algorithm>
#include <memory>
#include <vector>

#include "BasicSplineVisualizer.h"
#include "EditableSpline.h"
#include "ImageViewBase.h"
#include "ZoneContextMenuItem.h"
#include "ZoneInteractionContext.h"

namespace {
constexpr int kInitialHue{ 20 };
constexpr int kHueStep{ 65 };
constexpr int kMaxHueDegrees{ 360 };
constexpr int kMaxColorChannel{ 255 };
constexpr int kSaturationPercent{ 64 };
constexpr int kValuePercent{ 96 };
constexpr int kColorPercentBase{ 100 };
constexpr int kZoneFillAlpha{ 150 };
constexpr int kColorSwatchSize{ 16 };
constexpr double kPixelCenterOffset{ 0.5 };
}  // namespace

class ZoneContextMenuInteraction::OrderByArea {
 public:
  bool operator()(const EditableZoneSet::Zone& lhs, const EditableZoneSet::Zone& rhs) const {
    const QRectF lhsBbox(lhs.spline()->toPolygon().boundingRect());
    const QRectF rhsBbox(rhs.spline()->toPolygon().boundingRect());
    const qreal lhsArea = lhsBbox.width() * lhsBbox.height();
    const qreal rhsArea = rhsBbox.width() * rhsBbox.height();
    return lhsArea < rhsArea;
  }
};


ZoneContextMenuInteraction* ZoneContextMenuInteraction::create(ZoneInteractionContext& context,
                                                               InteractionState& interaction) {
  return create(context, interaction, &ZoneContextMenuInteraction::defaultMenuCustomizer);
}

ZoneContextMenuInteraction* ZoneContextMenuInteraction::create(ZoneInteractionContext& context,
                                                               InteractionState& interaction,
                                                               const MenuCustomizer& menuCustomizer) {
  std::vector<Zone> selectableZones(zonesUnderMouse(context));

  if (selectableZones.empty()) {
    return nullptr;
  } else {
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    return new ZoneContextMenuInteraction(context, interaction, menuCustomizer, selectableZones);
  }
}

std::vector<ZoneContextMenuInteraction::Zone> ZoneContextMenuInteraction::zonesUnderMouse(
    ZoneInteractionContext& context) {
  const QTransform fromScreen(context.imageView().widgetToImage());
  const QPointF imageMousePos(
      fromScreen.map(context.imageView().mapFromGlobal(QCursor::pos()) + QPointF(kPixelCenterOffset, kPixelCenterOffset)));

  // Find zones containing the mouse position.
  std::vector<Zone> selectableZones;
  for (const EditableZoneSet::Zone& zone : context.zones()) {
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    path.addPolygon(zone.spline()->toPolygon());
    if (path.contains(imageMousePos)) {
      selectableZones.emplace_back(zone);
    }
  }
  return selectableZones;
}

ZoneContextMenuInteraction::ZoneContextMenuInteraction(ZoneInteractionContext& context,
                                                       InteractionState& interaction,
                                                       const MenuCustomizer& menuCustomizer,
                                                       std::vector<Zone>& selectableZones)
    : m_context(context), m_menu(std::make_unique<QMenu>(&context.imageView())) {
  m_selectableZones.swap(selectableZones);
  std::ranges::sort(m_selectableZones, OrderByArea());

  interaction.capture(m_interaction);

  int hue{ kInitialHue };
  const int saturation{ kMaxColorChannel * kSaturationPercent / kColorPercentBase };
  const int value{ kMaxColorChannel * kValuePercent / kColorPercentBase };
  QColor color;
  QPixmap pixmap;
  auto it(m_selectableZones.begin());
  const auto end(m_selectableZones.end());
  for (int i = 0; it != end; ++it, ++i, hue = (hue + kHueStep) % kMaxHueDegrees) {
    color.setHsv(hue, saturation, value, kZoneFillAlpha);
    it->setColor(color.toRgb());

    if (m_selectableZones.size() > 1) {
      pixmap = QPixmap(kColorSwatchSize, kColorSwatchSize);
      color.setAlpha(kMaxColorChannel);
      pixmap.fill(color);
    }

    const StandardMenuItems stdItems{ .propertiesItem = propertiesMenuItemFor(*it),
                                      .deleteItem = deleteMenuItemFor(*it) };

    for (const ZoneContextMenuItem& item : menuCustomizer(*it, stdItems)) {
      const QAction* action = m_menu->addAction(pixmap, item.label());
      connect(action, &QAction::triggered, this,
              [this, &interaction, callback = item.callback()]() { menuItemTriggered(interaction, callback); });
      connect(action, &QAction::hovered, this, [this, i]() { highlightItem(i); });
    }

    m_menu->addSeparator();
  }
  // The queued connection is used to ensure it gets called *after*
  // QAction::triggered().
  connect(m_menu.get(), &QMenu::aboutToHide, this, &ZoneContextMenuInteraction::menuAboutToHide, Qt::QueuedConnection);

  highlightItem(0);
  m_menu->popup(QCursor::pos());
}

ZoneContextMenuInteraction::~ZoneContextMenuInteraction() = default;

void ZoneContextMenuInteraction::onPaint(QPainter& painter, const InteractionState&) {
  painter.setWorldMatrixEnabled(false);
  painter.setRenderHint(QPainter::Antialiasing);

  if (m_highlightedZoneIdx >= 0) {
    const QTransform toScreen(m_context.imageView().imageToWidget());
    const Zone& zone = m_selectableZones[m_highlightedZoneIdx];
    m_visualizer.drawSpline(painter, toScreen, zone.spline());
  }
}

void ZoneContextMenuInteraction::menuAboutToHide() {
  if (m_menuItemTriggered) {
    return;
  }

#ifdef Q_OS_MAC
  // On OSX, QAction::triggered() is emitted significantly (like 150ms)
  // later than QMenu::aboutToHide().  This makes it generally not possible
  // to tell whether the menu was just dismissed or a menu item was clicked.
  // The only way to tell is to check back later, which we do here.
  if (m_extraDelaysDone++ < 1) {
    QTimer::singleShot(200, this, SLOT(menuAboutToHide()));
    return;
  }
#endif

  InteractionHandler* nextHandler = m_context.createDefaultInteraction();
  if (nextHandler) {
    makePeerPreceeder(*nextHandler);
  }

  unlink();
  m_context.imageView().update();
  deleteLater();
}

void ZoneContextMenuInteraction::menuItemTriggered(InteractionState& interaction,
                                                   const ZoneContextMenuItem::Callback& callback) {
  m_menuItemTriggered = true;
  m_visualizer.switchToStrokeMode();

  InteractionHandler* nextHandler = callback(interaction);
  if (nextHandler) {
    makePeerPreceeder(*nextHandler);
  }

  unlink();
  m_context.imageView().update();
  deleteLater();
}

InteractionHandler* ZoneContextMenuInteraction::propertiesRequest(const EditableZoneSet::Zone& zone) {
  m_context.showPropertiesCommand(zone);
  return m_context.createDefaultInteraction();
}

InteractionHandler* ZoneContextMenuInteraction::deleteRequest(const EditableZoneSet::Zone& zone) {
  m_context.zones().removeZone(zone.spline());
  m_context.zones().commit();
  return m_context.createDefaultInteraction();
}

ZoneContextMenuItem ZoneContextMenuInteraction::deleteMenuItemFor(const EditableZoneSet::Zone& zone) {
  return { tr("Delete"), [this, zone](InteractionState&) { return deleteRequest(zone); } };
}

ZoneContextMenuItem ZoneContextMenuInteraction::propertiesMenuItemFor(const EditableZoneSet::Zone& zone) {
  return { tr("Properties"), [this, zone](InteractionState&) { return propertiesRequest(zone); } };
}

void ZoneContextMenuInteraction::highlightItem(const int zoneIdx) {
  if (m_selectableZones.size() > 1) {
    m_visualizer.switchToFillMode(m_selectableZones[zoneIdx].color());
  } else {
    m_visualizer.switchToStrokeMode();
  }
  m_highlightedZoneIdx = zoneIdx;
  m_context.imageView().update();
}

std::vector<ZoneContextMenuItem> ZoneContextMenuInteraction::defaultMenuCustomizer([[maybe_unused]] const EditableZoneSet::Zone& zone,
                                                                                   const StandardMenuItems& stdItems) {
  std::vector<ZoneContextMenuItem> items;
  items.reserve(2);
  items.push_back(stdItems.propertiesItem);
  items.push_back(stdItems.deleteItem);
  return items;
}

/*============================= Visualizer ============================*/

void ZoneContextMenuInteraction::Visualizer::switchToFillMode(const QColor& color) {
  m_color = color;
}

void ZoneContextMenuInteraction::Visualizer::switchToStrokeMode() {
  m_color = QColor();
}

void ZoneContextMenuInteraction::Visualizer::prepareForSpline(QPainter& painter, const EditableSpline::Ptr& spline) {
  BasicSplineVisualizer::prepareForSpline(painter, spline);
  if (m_color.isValid()) {
    painter.setBrush(m_color);
  }
}
