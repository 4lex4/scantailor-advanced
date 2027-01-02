// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ImageView.h"

#include <Constants.h>
#include <core/IconProvider.h>

#include <QAction>
#include <QFlags>
#include <QImage>
#include <QKeySequence>
#include <QLineF>
#include <QList>
#include <QPainter>
#include <QPointF>
#include <QScrollBar>
#include <QSizeF>
#include <QStyle>
#include <QWheelEvent>
#include <Qt>
#include <qtmetamacros.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

#include "ImagePixmapUnion.h"
#include "ImagePresentation.h"
#include "ImageTransformation.h"
#include "ImageViewBase.h"

namespace deskew {
namespace {
constexpr int kHandlePixmapSize{16};
constexpr double kRotateStepDeg{0.10};
constexpr double kFineRotateStepDeg{0.05};
constexpr int kGridBlue{0xd1};
constexpr int kGridAlpha{90};
constexpr double kHalf{0.5};
constexpr double kArcPenWidth{1.5};
constexpr double kQtArcAngleUnit{16.0};
constexpr double kHalfCircleDeg{180.0};
constexpr double kWheelDeltaStep{120.0};
}  // namespace

ImageView::ImageView(const QImage& image, const QImage& downscaledImage, const ImageTransformation& xform)
    : ImageViewBase(image, ImagePixmapUnion(downscaledImage), ImagePresentation(xform.transform(), xform.resultingPreCropArea())),
      m_handlePixmap(IconProvider::getInstance().getIcon("aqua-sphere").pixmap(kHandlePixmapSize, kHandlePixmapSize)),
      m_dragHandler(*this),
      m_zoomHandler(*this),
      m_xform(xform) {
  setMouseTracking(true);

  interactionState().setDefaultStatusTip(tr("Use Ctrl+Wheel to rotate or Ctrl+Shift+Wheel for finer rotation."));

  const QString tip(tr("Drag this handle to rotate the image."));
  const double hitRadius = std::max<double>(kHalf * m_handlePixmap.width(), 15.0);
  for (int i = 0; i < 2; ++i) {
    m_handles[i].setHitRadius(hitRadius);
    m_handles[i].setPositionCallback([this, i = i]() { return this->handlePosition(i); });
    m_handles[i].setMoveRequestCallback(
        [this, i = i](const QPointF& pt, [[maybe_unused]] QFlags<Qt::KeyboardModifier> modifiers) {
          this->handleMoveRequest(i, pt);
        });
    m_handles[i].setDragFinishedCallback([this]([[maybe_unused]] const QPointF& pt) { this->dragFinished(); });

    m_handleInteractors[i].setProximityStatusTip(tip);
    m_handleInteractors[i].setObject(&m_handles[i]);

    makeLastFollower(m_handleInteractors[i]);
  }

  m_zoomHandler.setFocus(ZoomHandler::Focus::CENTER);

  rootInteractionHandler().makeLastFollower(*this);
  rootInteractionHandler().makeLastFollower(m_dragHandler);
  rootInteractionHandler().makeLastFollower(m_zoomHandler);

  auto* rotateLeft = std::make_unique<QAction>(this).release();
  rotateLeft->setShortcut(QKeySequence(","));
  connect(rotateLeft, &QAction::triggered, this, &ImageView::doRotateLeft);
  addAction(rotateLeft);

  auto* rotateRight = std::make_unique<QAction>(this).release();
  rotateRight->setShortcut(QKeySequence("."));
  connect(rotateRight, &QAction::triggered, this, &ImageView::doRotateRight);
  addAction(rotateRight);
}

ImageView::~ImageView() = default;

void ImageView::doRotate(double deg) {
  manualDeskewAngleSetExternally(m_xform.postRotation() + deg);
  emit manualDeskewAngleSet(m_xform.postRotation());
}

void ImageView::doRotateLeft() {
  doRotate(-kRotateStepDeg);
}

void ImageView::doRotateRight() {
  doRotate(kRotateStepDeg);
}

void ImageView::manualDeskewAngleSetExternally(const double degrees) {
  if (m_xform.postRotation() == degrees) {
    return;
  }

  m_xform.setPostRotation(degrees);
  updateTransform(ImagePresentation(m_xform.transform(), m_xform.resultingPreCropArea()));
}

void ImageView::onPaint(QPainter& painter, [[maybe_unused]] const InteractionState& interaction) {
  painter.setWorldMatrixEnabled(false);
  painter.setRenderHints(QPainter::Antialiasing, false);

  const double w = maxViewportRect().width();
  const double h = maxViewportRect().height();
  const QPointF center(getImageRotationOrigin());

  // Draw the semi-transparent grid.
  QPen pen(QColor(0, 0, kGridBlue, kGridAlpha));
  pen.setCosmetic(true);
  pen.setWidth(1);
  painter.setPen(pen);
  QList<QLineF> lines;
  for (double y = center.y(); (y -= m_cellSize) > 0.0;) {
    lines.push_back(QLineF(kHalf, y, w - kHalf, y));
  }
  for (double y = center.y(); (y += m_cellSize) < h;) {
    lines.push_back(QLineF(kHalf, y, w - kHalf, y));
  }
  for (double x = center.x(); (x -= m_cellSize) > 0.0;) {
    lines.push_back(QLineF(x, kHalf, x, h - kHalf));
  }
  for (double x = center.x(); (x += m_cellSize) < w;) {
    lines.push_back(QLineF(x, kHalf, x, h - kHalf));
  }
  painter.drawLines(lines);

  // Draw the horizontal and vertical line crossing at the center.
  pen.setColor(QColor(0, 0, kGridBlue));
  painter.setPen(pen);
  painter.setBrush(Qt::NoBrush);
  painter.drawLine(QPointF(kHalf, center.y()), QPointF(w - kHalf, center.y()));
  painter.drawLine(QPointF(center.x(), kHalf), QPointF(center.x(), h - kHalf));
  // Draw the rotation arcs.
  // Those will look like this (  )
  const QRectF arcSquare(getRotationArcSquare());

  painter.setRenderHints(QPainter::Antialiasing, true);
  pen.setWidthF(kArcPenWidth);
  painter.setPen(pen);
  painter.setBrush(Qt::NoBrush);
  painter.drawArc(arcSquare, static_cast<int>(std::lround(kQtArcAngleUnit * -m_maxRotationDeg)),
                  static_cast<int>(std::lround(kQtArcAngleUnit * 2 * m_maxRotationDeg)));
  painter.drawArc(arcSquare, static_cast<int>(std::lround(kQtArcAngleUnit * (kHalfCircleDeg - m_maxRotationDeg))),
                  static_cast<int>(std::lround(kQtArcAngleUnit * 2 * m_maxRotationDeg)));

  const std::pair<QPointF, QPointF> handles(getRotationHandles(arcSquare));

  QRectF rect(m_handlePixmap.rect());
  rect.moveCenter(handles.first);
  painter.drawPixmap(rect.topLeft(), m_handlePixmap);
  rect.moveCenter(handles.second);
  painter.drawPixmap(rect.topLeft(), m_handlePixmap);
}  // ImageView::onPaint

void ImageView::onWheelEvent(QWheelEvent* event, InteractionState& interaction) {
  if (interaction.captured()) {
    return;
  }

  double degreeFraction = 0;

  if (event->modifiers() == Qt::ControlModifier) {
    degreeFraction = kRotateStepDeg;
  } else if (event->modifiers() == (Qt::ControlModifier | Qt::ShiftModifier)) {
    degreeFraction = kFineRotateStepDeg;
  } else {
    return;
  }

  event->accept();
  const double delta = degreeFraction * event->angleDelta().y() / kWheelDeltaStep;
  double angleDeg = m_xform.postRotation() - delta;
  angleDeg = std::clamp(angleDeg, -m_maxRotationDeg, m_maxRotationDeg);
  if (angleDeg == m_xform.postRotation()) {
    return;
  }

  m_xform.setPostRotation(angleDeg);
  updateTransformPreservingScale(ImagePresentation(m_xform.transform(), m_xform.resultingPreCropArea()));
  emit manualDeskewAngleSet(m_xform.postRotation());
}  // ImageView::onWheelEvent

QPointF ImageView::handlePosition(int idx) const {
  const std::pair<QPointF, QPointF> handles(getRotationHandles(getRotationArcSquare()));
  if (idx == 0) {
    return handles.first;
  } else {
    return handles.second;
  }
}

void ImageView::handleMoveRequest(int idx, const QPointF& pos) {
  const QRectF arcSquare(getRotationArcSquare());
  const double arcRadius = kHalf * arcSquare.width();
  const double absY = pos.y();
  double relY = absY - arcSquare.center().y();
  relY = std::clamp(relY, -arcRadius, arcRadius);

  double angleRad = std::asin(relY / arcRadius);
  if (idx == 0) {
    angleRad = -angleRad;
  }
  double angleDeg = angleRad * constants::RAD2DEG;
  angleDeg = std::clamp(angleDeg, -m_maxRotationDeg, m_maxRotationDeg);
  if (angleDeg == m_xform.postRotation()) {
    return;
  }

  m_xform.setPostRotation(angleDeg);
  updateTransformPreservingScale(ImagePresentation(m_xform.transform(), m_xform.resultingPreCropArea()));
}

void ImageView::dragFinished() {
  emit manualDeskewAngleSet(m_xform.postRotation());
}

/**
 * Get the point at the center of the widget, in widget coordinates.
 * The point may be adjusted to to ensure it's at the center of a pixel.
 */
QPointF ImageView::getImageRotationOrigin() const {
  const QRectF viewportRect(maxViewportRect());
  return {std::floor(kHalf * viewportRect.width()) + kHalf, std::floor(kHalf * viewportRect.height()) + kHalf};
}

/**
 * Get the square in widget coordinates where two rotation arcs will be drawn.
 */
QRectF ImageView::getRotationArcSquare() const {
  const double hMargin
      = kHalf * m_handlePixmap.width()
        + verticalScrollBar()->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, verticalScrollBar());
  const double vMargin
      = kHalf * m_handlePixmap.height()
        + horizontalScrollBar()->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, horizontalScrollBar());

  QRectF reducedScreenRect(maxViewportRect());
  reducedScreenRect.adjust(hMargin, vMargin, -hMargin, -vMargin);

  QSizeF arcSize(1.0, m_maxRotationSin);
  arcSize.scale(reducedScreenRect.size(), Qt::KeepAspectRatio);
  arcSize.setHeight(arcSize.width());

  QRectF arcSquare(QPointF(0, 0), arcSize);
  arcSquare.moveCenter(reducedScreenRect.center());
  return arcSquare;
}

std::pair<QPointF, QPointF> ImageView::getRotationHandles(const QRectF& arcSquare) const {
  const double rotSin = m_xform.postRotationSin();
  const double rotCos = m_xform.postRotationCos();
  const double arcRadius = kHalf * arcSquare.width();
  const QPointF arcCenter(arcSquare.center());
  QPointF leftHandle(-rotCos * arcRadius, -rotSin * arcRadius);
  leftHandle += arcCenter;
  QPointF rightHandle(rotCos * arcRadius, rotSin * arcRadius);
  rightHandle += arcCenter;
  return std::make_pair(leftHandle, rightHandle);
}
}  // namespace deskew
