// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ZoneDragInteraction.h"

#include <QCursor>
#include <QMouseEvent>
#include <QPainter>
#include <QPointF>
#include <QPolygonF>
#include <Qt>

#include "EditableSpline.h"
#include "ImageViewBase.h"
#include "SplineVertex.h"
#include "ZoneInteractionContext.h"

namespace {
constexpr double kPixelCenterOffset{ 0.5 };
}  // namespace

ZoneDragInteraction::ZoneDragInteraction(ZoneInteractionContext& context,
                                         InteractionState& interaction,
                                         const EditableSpline::Ptr& spline)
    : m_context(context), m_spline(spline) {
  m_initialMousePos
      = m_context.imageView().mapFromGlobal(QCursor::pos()) + QPointF(kPixelCenterOffset, kPixelCenterOffset);

  const QTransform toScreen(m_context.imageView().imageToWidget());
  m_initialSplineFirstVertexPos = toScreen.map(spline->firstVertex()->point());

  m_interaction.setInteractionStatusTip(tr("Release left mouse button to finish dragging."));
  m_interaction.setInteractionCursor(Qt::DragMoveCursor);
  interaction.capture(m_interaction);
}

void ZoneDragInteraction::onPaint(QPainter& painter, [[maybe_unused]] const InteractionState& interaction) {
  painter.setWorldMatrixEnabled(false);
  painter.setRenderHint(QPainter::Antialiasing);

  const QTransform toScreen(m_context.imageView().imageToWidget());

  for (const EditableZoneSet::Zone& zone : m_context.zones()) {
    const EditableSpline::Ptr& spline = zone.spline();

    if (spline != m_spline) {
      // Draw the whole spline in solid color.
      m_visualizer.drawSpline(painter, toScreen, spline);
      continue;
    }
    // Draw the solid part of the spline.
    QPolygonF points;
    for (SplineVertex::Ptr vertex(m_spline->firstVertex()); vertex != m_spline->firstVertex();
         vertex = vertex->next(SplineVertex::Loop::LOOP)) {
      points.push_back(toScreen.map(vertex->point()));
    }

    m_visualizer.prepareForSpline(painter, spline);
    painter.drawPolyline(points);

    m_visualizer.drawSpline(painter, toScreen, spline);
  }
} 

void ZoneDragInteraction::onMouseReleaseEvent(QMouseEvent* event, [[maybe_unused]] InteractionState& interaction) {
  if (event->button() == Qt::LeftButton) {
    m_context.zones().commit();
    makePeerPreceeder(*m_context.createDefaultInteraction());
    delete this;
  }
}

void ZoneDragInteraction::onMouseMoveEvent(QMouseEvent* event, [[maybe_unused]] InteractionState& interaction) {
  const QTransform toScreen(m_context.imageView().imageToWidget());
  const QTransform fromScreen(m_context.imageView().widgetToImage());
  const QPointF shift = (event->pos() + QPointF(kPixelCenterOffset, kPixelCenterOffset)) - m_initialMousePos;
  const QPointF splineShift = toScreen.map(m_spline->firstVertex()->point()) - m_initialSplineFirstVertexPos;

  const SplineVertex::Ptr firstVertex = m_spline->firstVertex();
  for (SplineVertex::Ptr vertex = firstVertex;;) {
    vertex->setPoint(fromScreen.map(toScreen.map(vertex->point()) + shift - splineShift));
    vertex = vertex->next(SplineVertex::Loop::LOOP);
    if (vertex == firstVertex) {
      break;
    }
  }

  m_context.imageView().update();
}
