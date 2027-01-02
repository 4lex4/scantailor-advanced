// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <core/ContentMask.h>
#include <interaction/DraggablePolygon.h>

#include <QRectF>
#include <QSizeF>
#include <QString>
#include <array>
#include <cstdint>

#include "DragHandler.h"
#include "DraggableLineSegment.h"
#include "DraggablePoint.h"
#include "ImageViewBase.h"
#include "ObjectDragHandler.h"
#include "ZoomHandler.h"

class ImageTransformation;
class QMenu;

namespace select_content {
// NOLINTNEXTLINE(misc-multiple-inheritance)
class ImageView : public ImageViewBase, private InteractionHandler {
  Q_OBJECT
 public:
  /**
   * \p contentRect is in virtual image coordinates.
   */
  ImageView(const QImage& image,
            const QImage& downscaledImage,
            ContentMask contentMask,
            const ImageTransformation& xform,
            const QRectF& contentRect,
            const QRectF& pageRect,
            bool pageRectEnabled);

  ~ImageView() override;

 signals:

  void manualContentRectSet(const QRectF& contentRect);

  void manualPageRectSet(const QRectF& pageRect);

  void pageRectSizeChanged(const QSizeF& size);

 public slots:

  void pageRectSetExternally(const QRectF& pageRect);

  void setPageRectEnabled(bool state);

 private slots:

  void createContentBox();

  void removeContentBox();

 private:
  static constexpr double kMinBoxDimension{10.0};

  enum class Edge : std::uint8_t { LEFT = 1, RIGHT = 2, TOP = 4, BOTTOM = 8 };

  void onPaint(QPainter& painter, const InteractionState& interaction) override;

  void onContextMenuEvent(QContextMenuEvent* event, InteractionState& interaction) override;

  void onMouseDoubleClickEvent(QMouseEvent* event, InteractionState& interaction) override;

  QPointF contentRectCornerPosition(std::uint8_t edgeMask) const;

  void contentRectCornerMoveRequest(std::uint8_t edgeMask, const QPointF& pos);

  QLineF contentRectEdgePosition(std::uint8_t edge) const;

  void contentRectEdgeMoveRequest(std::uint8_t edge, const QLineF& line);

  void contentRectDragFinished();

  QPointF pageRectCornerPosition(std::uint8_t edgeMask) const;

  void pageRectCornerMoveRequest(std::uint8_t edgeMask, const QPointF& pos);

  QLineF pageRectEdgePosition(std::uint8_t edge) const;

  void pageRectEdgeMoveRequest(std::uint8_t edge, const QLineF& line);

  void pageRectDragFinished();

  void forceInsideImage(QRectF& widgetRect, std::uint8_t edgeMask) const;

  void forcePageRectDescribeContent();

  QRectF contentRectPosition() const;

  void contentRectMoveRequest(const QPolygonF& polyMoved);

  QRectF pageRectPosition() const;

  void pageRectMoveRequest(const QPolygonF& polyMoved);

  void correctContentBox(const QPointF& pos, Qt::KeyboardModifiers mask = Qt::NoModifier);

  void enableContentRectInteraction(bool state);

  void enablePageRectInteraction(bool state);


  std::array<DraggablePoint, 4> m_contentRectCorners;
  std::array<ObjectDragHandler, 4> m_contentRectCornerHandlers;

  std::array<DraggableLineSegment, 4> m_contentRectEdges;
  std::array<ObjectDragHandler, 4> m_contentRectEdgeHandlers;

  DraggablePolygon m_contentRectArea;
  ObjectDragHandler m_contentRectAreaHandler;

  std::array<DraggablePoint, 4> m_pageRectCorners;
  std::array<ObjectDragHandler, 4> m_pageRectCornerHandlers;

  std::array<DraggableLineSegment, 4> m_pageRectEdges;
  std::array<ObjectDragHandler, 4> m_pageRectEdgeHandlers;

  DraggablePolygon m_pageRectArea;
  ObjectDragHandler m_pageRectAreaHandler;

  DragHandler m_dragHandler;
  ZoomHandler m_zoomHandler;

  /**
   * The context menu to be shown if there is no content box.
   */
  QMenu* m_noContentMenu;

  /**
   * The context menu to be shown if there exists a content box.
   */
  QMenu* m_haveContentMenu;

  /**
   * Content box in virtual image coordinates.
   */
  QRectF m_contentRect;
  QRectF m_pageRect;

  bool m_pageRectEnabled;
  bool m_pageRectReloadRequested{false};

  QSizeF m_minBoxSize{kMinBoxDimension, kMinBoxDimension};

  ContentMask m_contentMask;

  Qt::KeyboardModifier m_adjustmentVerticalModifier{Qt::ControlModifier};
  Qt::KeyboardModifier m_adjustmentHorizontalModifier{Qt::ShiftModifier};
};
}  // namespace select_content
