// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QPixmap>
#include <QPoint>
#include <QPointF>
#include <QPolygonF>
#include <QRectF>
#include <QString>
#include <array>
#include <numbers>
#include <utility>

#include "DragHandler.h"
#include "DraggablePoint.h"
#include "ImageTransformation.h"
#include "ImageViewBase.h"
#include "ObjectDragHandler.h"
#include "ZoomHandler.h"

class QRect;

namespace deskew {
// NOLINTNEXTLINE(misc-multiple-inheritance)
class ImageView : public ImageViewBase, private InteractionHandler {
  Q_OBJECT
 public:
  ImageView(const QImage& image, const QImage& downscaledImage, const ImageTransformation& xform);

  ~ImageView() override;

 signals:

  void manualDeskewAngleSet(double degrees);

 public slots:

  void manualDeskewAngleSetExternally(double degrees);

  void doRotateLeft();

  void doRotateRight();

 protected:
  void doRotate(double deg);

 private:
  void onPaint(QPainter& painter, const InteractionState& interaction) override;

  void onWheelEvent(QWheelEvent* event, InteractionState& interaction) override;

  QPointF handlePosition(int idx) const;

  void handleMoveRequest(int idx, const QPointF& pos);

  virtual void dragFinished();

  QPointF getImageRotationOrigin() const;

  QRectF getRotationArcSquare() const;

  std::pair<QPointF, QPointF> getRotationHandles(const QRectF& arcSquare) const;

  static constexpr int m_cellSize{20};
  static constexpr double m_maxRotationDeg{45.0};
  static constexpr double m_maxRotationSin{std::numbers::sqrt2 * 0.5};

  QPixmap m_handlePixmap;
  std::array<DraggablePoint, 2> m_handles;
  std::array<ObjectDragHandler, 2> m_handleInteractors;
  DragHandler m_dragHandler;
  ZoomHandler m_zoomHandler;
  ImageTransformation m_xform;
};
}  // namespace deskew
