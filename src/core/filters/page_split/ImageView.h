// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QPixmap>
#include <array>
#include <memory>

#include "DragHandler.h"
#include "DraggableLineSegment.h"
#include "DraggablePoint.h"
#include "ImageId.h"
#include "ImageViewBase.h"
#include "ObjectDragHandler.h"
#include "PageLayout.h"
#include "UnremoveButton.h"
#include "ZoomHandler.h"

class ImageTransformation;
class ProjectPages;
class PageInfo;
class QPointF;
class QRectF;
class QLineF;

namespace page_split {
// NOLINTNEXTLINE(misc-multiple-inheritance)
class ImageView : public ImageViewBase, private InteractionHandler {
  Q_OBJECT
 public:
  ImageView(const QImage& image,
            const QImage& downscaledImage,
            const ImageTransformation& xform,
            PageLayout layout,
            std::shared_ptr<ProjectPages> pages,
            ImageId imageId,
            bool leftHalfRemoved,
            bool rightHalfRemoved);

  ~ImageView() override;

 signals:

  void invalidateThumbnail(const PageInfo& pageInfo);

  void pageLayoutSetLocally(const PageLayout& layout);

 public slots:

  void pageLayoutSetExternally(const PageLayout& layout);

 private:
  void onPaint(QPainter& painter, const InteractionState& interaction) override;

  void setupCuttersInteraction();

  QPointF handlePosition(int lineIdx, int handleIdx) const;

  void handleMoveRequest(int lineIdx, int handleIdx, const QPointF& pos);

  QLineF linePosition(int lineIdx) const;

  void lineMoveRequest(int lineIdx, QLineF line);

  void dragFinished();

  QPointF leftPageCenter() const;

  QPointF rightPageCenter() const;

  void unremoveLeftPage();

  void unremoveRightPage();

  /**
   * \return Page layout in widget coordinates.
   */
  PageLayout widgetLayout() const;

  /**
   * \return A Cutter line in widget coordinates.
   *
   * Depending on the current interaction state, the line segment
   * may end either shortly before the widget boundaries, or shortly
   * before the image boundaries.
   */
  QLineF widgetCutterLine(int lineIdx) const;

  /**
   * \return A Cutter line in virtual image coordinates.
   *
   * Unlike widgetCutterLine(), this one always ends shortly before
   * the image boundaries.
   */
  QLineF virtualCutterLine(int lineIdx) const;

  /**
   * Same as ImageViewBase::getVisibleWidgetRect(), except reduced
   * vertically to accomodate the height of line endpoint handles.
   */
  QRectF reducedWidgetArea() const;

  static QLineF customInscribedCutterLine(const QLineF& line, const QRectF& rect);

  std::shared_ptr<ProjectPages> m_pages;
  ImageId m_imageId;
  std::array<std::array<DraggablePoint, 2>, 2> m_handles;
  std::array<std::array<ObjectDragHandler, 2>, 2> m_handleInteractors;
  std::array<DraggableLineSegment, 2> m_lineSegments;
  std::array<ObjectDragHandler, 2> m_lineInteractors;
  UnremoveButton m_leftUnremoveButton;
  UnremoveButton m_rightUnremoveButton;
  DragHandler m_dragHandler;
  ZoomHandler m_zoomHandler;

  QPixmap m_handlePixmap;

  /**
   * Page layout in virtual image coordinates.
   */
  PageLayout m_virtLayout;

  bool m_leftPageRemoved;
  bool m_rightPageRemoved;
};
}  // namespace page_split
