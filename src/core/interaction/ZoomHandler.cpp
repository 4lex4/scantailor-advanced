// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ZoomHandler.h"

#include <QObject>
#include <QPointF>
#include <QWheelEvent>
#include <Qt>
#include <QtGui/QShortcut>
#include <cmath>
#include <functional>
#include <memory>

#include "ImageViewBase.h"
#include "InteractionHandler.h"
#include "InteractionState.h"

namespace {
constexpr double kPixelCenterOffset{0.5};
}

ZoomHandler::ZoomHandler(ImageViewBase& imageView)
    : ZoomHandler(imageView, &InteractionHandler::defaultInteractionPermitter) {}

ZoomHandler::ZoomHandler(ImageViewBase& imageView,
                         const std::function<bool(const InteractionState&)>& explicitInteractionPermitter)
    : m_imageView(imageView), m_interactionPermitter(explicitInteractionPermitter) {
  constexpr double kZoomBase{2.0};
  constexpr double kStepsPerDoubling{6.0};
  const double magnifyFactor = std::pow(kZoomBase, 1.0 / kStepsPerDoubling);
  const double diminishFactor = std::pow(kZoomBase, -1.0 / kStepsPerDoubling);

  m_magnifyShortcut = std::make_unique<QShortcut>(Qt::Key_Plus, &m_imageView);
  m_diminishShortcut = std::make_unique<QShortcut>(Qt::Key_Minus, &m_imageView);
  QObject::connect(m_magnifyShortcut.get(), &QShortcut::activated, &m_imageView,
                   [this, magnifyFactor]() { zoom(magnifyFactor); });
  QObject::connect(m_diminishShortcut.get(), &QShortcut::activated, &m_imageView,
                   [this, diminishFactor]() { zoom(diminishFactor); });
}

ZoomHandler::~ZoomHandler() = default;

void ZoomHandler::onWheelEvent(QWheelEvent* event, InteractionState& interaction) {
  if (event->angleDelta().y() == 0) {
    return;
  }

  if (!m_interactionPermitter(interaction)) {
    return;
  }

  event->accept();

  double zoom = m_imageView.zoomLevel();
  if ((zoom == 1.0) && (event->angleDelta().y() < 0)) {
    // Already zoomed out and trying to zoom out more.
    // Scroll amount in terms of typical mouse wheel "clicks".
    constexpr double kWheelUnitsPerClick{120.0};
    constexpr double kPixelsPerClick{30.0};
    const double deltaClicks = static_cast<double>(event->angleDelta().y()) / kWheelUnitsPerClick;
    const double dist = -deltaClicks * kPixelsPerClick;  // 30px per "click"
    m_imageView.moveTowardsIdealPosition(dist);
    return;
  }
  constexpr double kZoomBase{2.0};
  constexpr double kDegreesPerDoubling{60.0};
  const double degrees = event->angleDelta().y() / 8.0;
  zoom *= std::pow(kZoomBase, degrees / kDegreesPerDoubling);  // 2 times zoom for every 60 degrees
  if (zoom < 1.0) {
    zoom = 1.0;
  }

  QPointF focusPoint;
  switch (m_focus) {
    case Focus::CENTER:
      focusPoint = QRectF(m_imageView.rect()).center();
      break;
    case Focus::CURSOR:
      focusPoint = event->position() + QPointF(kPixelCenterOffset, kPixelCenterOffset);
      break;
  }
  m_imageView.setWidgetFocalPointWithoutMoving(focusPoint);
  m_imageView.setZoomLevel(zoom);  // this will call update()
}  // ZoomHandler::onWheelEvent

void ZoomHandler::zoom(double factor) {
  if (!m_interactionPermitter(m_imageView.interactionState())) {
    return;
  }

  double zoom = m_imageView.zoomLevel();
  if ((zoom == 1.0) && (factor < 1)) {
    // Already zoomed out and trying to zoom out more.
    constexpr double kShortcutZoomOutStepPx{20.0};
    m_imageView.moveTowardsIdealPosition(kShortcutZoomOutStepPx);
    return;
  }
  zoom *= factor;
  if (zoom < 1.0)
    zoom = 1.0;

  QPointF focusPoint;
  switch (m_focus) {
    case Focus::CENTER:
      focusPoint = QRectF(m_imageView.rect()).center();
      break;
    case Focus::CURSOR:
      focusPoint = m_virtualMousePos;
      break;
  }
  m_imageView.setWidgetFocalPointWithoutMoving(focusPoint);
  m_imageView.setZoomLevel(zoom);  // this will call update()
}

void ZoomHandler::onMouseMoveEvent(QMouseEvent* event, InteractionState&) {
  m_virtualMousePos = event->pos() + QPointF(kPixelCenterOffset, kPixelCenterOffset);
}
