// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <core/ContentMask.h>
#include <interaction/DraggableLineSegment.h>

#include <QMenu>
#include <QPoint>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QTransform>
#include <array>
#include <cstdint>
#include <memory>
#include <unordered_map>

#include "Alignment.h"
#include "DragHandler.h"
#include "DraggableObject.h"
#include "Guide.h"
#include "ImageTransformation.h"
#include "ImageViewBase.h"
#include "InteractionHandler.h"
#include "ObjectDragHandler.h"
#include "PageId.h"
#include "ZoomHandler.h"

class Margins;

namespace page_layout {
class OptionsWidget;
class Settings;

// NOLINTNEXTLINE(misc-multiple-inheritance)
class ImageView : public ImageViewBase, private InteractionHandler {
  Q_OBJECT
 public:
  ImageView(const std::shared_ptr<Settings>& settings,
            PageId pageId,
            const QImage& image,
            const QImage& downscaledImage,
            ContentMask contentMask,
            const ImageTransformation& xform,
            const QRectF& adaptedContentRect,
            const OptionsWidget& optWidget);

  ~ImageView() override;

 signals:

  void invalidateThumbnail(const PageId& pageId);

  void invalidateAllThumbnails();

  void marginsSetLocally(const Margins& marginsMm);

 public slots:

  void marginsSetExternally(const Margins& marginsMm);

  void leftRightLinkToggled(bool linked);

  void topBottomLinkToggled(bool linked);

  void alignmentChanged(const Alignment& alignment);

  void aggregateHardSizeChanged();

 protected:
  void updatePhysSize() override;

 private:
  enum class Edge : std::uint8_t { LEFT = 1, RIGHT = 2, TOP = 4, BOTTOM = 8 };

  enum class FitMode : std::uint8_t { FIT, DONT_FIT };

  enum class AggregateSizeChanged : std::uint8_t { AGGREGATE_SIZE_UNCHANGED, AGGREGATE_SIZE_CHANGED };

  struct StateBeforeResizing {
    /**
     * Transformation from virtual image coordinates to widget coordinates.
     */
    QTransform virtToWidget;

    /**
     * Transformation from widget coordinates to virtual image coordinates.
     */
    QTransform widgetToVirt;

    /**
     * m_middleRect in widget coordinates.
     */
    QRectF middleWidgetRect;

    /**
     * Mouse pointer position in widget coordinates.
     */
    QPointF mousePos;

    /**
     * The point in image that is to be centered on the screen,
     * in pixel image coordinates.
     */
    QPointF focalPoint;
  };

  void onPaint(QPainter& painter, const InteractionState& interaction) override;

  void onContextMenuEvent(QContextMenuEvent* event, InteractionState& interaction) override;

  void onMouseDoubleClickEvent(QMouseEvent* event, InteractionState& interaction) override;

  Proximity cornerProximity(std::uint8_t edgeMask, const QRectF* box, const QPointF& mousePos) const;

  Proximity edgeProximity(std::uint8_t edgeMask, const QRectF* box, const QPointF& mousePos) const;

  void dragInitiated(const QPointF& mousePos);

  void innerRectDragContinuation(std::uint8_t edgeMask, const QPointF& mousePos);

  void middleRectDragContinuation(std::uint8_t edgeMask, const QPointF& mousePos);

  void dragFinished();

  void recalcBoxesAndFit(const Margins& marginsMm);

  void updatePresentationTransform(FitMode fitMode);

  void forceNonNegativeHardMargins(QRectF& middleRect) const;

  Margins calcHardMarginsMM() const;

  void recalcOuterRect();

  QSizeF origRectToSizeMM(const QRectF& rect) const;

  AggregateSizeChanged commitHardMargins(const Margins& marginsMm);

  void invalidateThumbnails(AggregateSizeChanged aggSizeChanged);

  void setupContextMenuInteraction();

  void setupGuides();

  void addHorizontalGuide(double y);

  void addVerticalGuide(double x);

  void removeAllGuides();

  void removeGuide(int index);

  QTransform widgetToGuideCs() const;

  QTransform guideToWidgetCs() const;

  void syncGuidesSettings();

  void setupGuideInteraction(int index);

  QLineF guidePosition(int index) const;

  void guideMoveRequest(int index, QLineF line);

  void guideDragFinished();

  QLineF widgetGuideLine(int index) const;

  int getGuideUnderMouse(const QPointF& screenMousePos, const InteractionState& state) const;

  void enableGuidesInteraction(bool state);

  void forceInscribeGuides();

  Proximity rectProximity(const QRectF& box, const QPointF& mousePos) const;

  void innerRectMoveRequest(const QPointF& mousePos, Qt::KeyboardModifiers mask = Qt::NoModifier);

  void attachContentToNearestGuide(const QPointF& pos, Qt::KeyboardModifiers mask = Qt::NoModifier);

  void enableMiddleRectInteraction(bool state);

  bool isShowingMiddleRectEnabled() const;


  std::array<DraggableObject, 4> m_innerCorners;
  std::array<ObjectDragHandler, 4> m_innerCornerHandlers;
  std::array<DraggableObject, 4> m_innerEdges;
  std::array<ObjectDragHandler, 4> m_innerEdgeHandlers;

  std::array<DraggableObject, 4> m_middleCorners;
  std::array<ObjectDragHandler, 4> m_middleCornerHandlers;
  std::array<DraggableObject, 4> m_middleEdges;
  std::array<ObjectDragHandler, 4> m_middleEdgeHandlers;

  DragHandler m_dragHandler;
  ZoomHandler m_zoomHandler;

  std::shared_ptr<Settings> m_settings;

  const PageId m_pageId;

  /**
   * Transformation between the pixel image coordinates and millimeters,
   * assuming that point (0, 0) in pixel coordinates corresponds to point
   * (0, 0) in millimeter coordinates.
   */
  const QTransform m_pixelsToMmXform;
  const QTransform m_mmToPixelsXform;

  const ImageTransformation m_xform;

  /**
   * Content box in virtual image coordinates.
   */
  const QRectF m_innerRect;

  /**
   * \brief Content box + hard margins in virtual image coordinates.
   *
   * Hard margins are margins that will be there no matter what.
   * Soft margins are those added to extend the page to match its
   * size with other pages.
   */
  QRectF m_middleRect;

  /**
   * \brief Content box + hard + soft margins in virtual image coordinates.
   *
   * Hard margins are margins that will be there no matter what.
   * Soft margins are those added to extend the page to match its
   * size with other pages.
   */
  QRectF m_outerRect;

  /**
   * \brief Aggregate (max width + max height) hard page size.
   *
   * This one is for displaying purposes only.  It changes during
   * dragging, and it may differ from what
   * m_settings->getAggregateHardSizeMM() would return.
   *
   * \see m_committedAggregateHardSizeMM
   */
  QSizeF m_aggregateHardSizeMM;

  /**
   * \brief Aggregate (max width + max height) hard page size.
   *
   * This one is supposed to be the cached version of what
   * m_settings->getAggregateHardSizeMM() would return.
   *
   * \see m_aggregateHardSizeMM
   */
  QSizeF m_committedAggregateHardSizeMM;

  Alignment m_alignment;

  /**
   * Some data saved at the beginning of a resizing operation.
   */
  StateBeforeResizing m_beforeResizing;

  bool m_leftRightLinked;
  bool m_topBottomLinked;

  /** Guides settings. */
  std::unordered_map<int, Guide> m_guides;
  int m_guidesFreeIndex{0};

  std::unordered_map<int, DraggableLineSegment> m_draggableGuides;
  std::unordered_map<int, ObjectDragHandler> m_draggableGuideHandlers;

  QMenu* m_contextMenu;
  QAction* m_addHorizontalGuideAction{nullptr};
  QAction* m_addVerticalGuideAction{nullptr};
  QAction* m_removeAllGuidesAction{nullptr};
  QAction* m_removeGuideUnderMouseAction{nullptr};
  QAction* m_guideActionsSeparator{nullptr};
  QAction* m_showMiddleRectAction{nullptr};
  QPointF m_lastContextMenuPos;
  int m_guideUnderMouse{-1};

  DraggableObject m_innerRectArea;
  ObjectDragHandler m_innerRectAreaHandler;

  Qt::KeyboardModifier m_innerRectVerticalDragModifier{Qt::ControlModifier};
  Qt::KeyboardModifier m_innerRectHorizontalDragModifier{Qt::ShiftModifier};

  const bool m_nullContentRect;

  ContentMask m_contentMask;
};
}  // namespace page_layout
