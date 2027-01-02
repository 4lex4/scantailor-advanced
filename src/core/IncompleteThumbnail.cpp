// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "IncompleteThumbnail.h"

#include <QDebug>
#include <QPainter>
#include <Qt>
#include <array>
#include <memory>
#include <utility>

#include "ImageId.h"
#include "ImageTransformation.h"
#include "ThumbnailBase.h"

namespace {
struct Point2D {
  double x;
  double y;
};

struct CubicSegment {
  Point2D control1;
  Point2D control2;
  Point2D end;
};

constexpr Point2D kQuestionMarkStart{.x = 4.42188, .y = -2.40625};
constexpr std::array<CubicSegment, 5> kQuestionMarkOuterArc{{
    {.control1 = {.x = 4.42188, .y = -3.20312},
     .control2 = {.x = 4.51562, .y = -3.32812},
     .end = {.x = 5.23438, .y = -3.84375}},
    {.control1 = {.x = 6.34375, .y = -4.625},
     .control2 = {.x = 6.67188, .y = -5.15625},
     .end = {.x = 6.67188, .y = -6.17188}},
    {.control1 = {.x = 6.67188, .y = -7.79688},
     .control2 = {.x = 5.4375, .y = -8.92188},
     .end = {.x = 3.6875, .y = -8.92188}},
    {.control1 = {.x = 2.65625, .y = -8.92188},
     .control2 = {.x = 1.84375, .y = -8.5625},
     .end = {.x = 1.32812, .y = -7.85938}},
    {.control1 = {.x = 0.9375, .y = -7.32812},
     .control2 = {.x = 0.78125, .y = -6.75},
     .end = {.x = 0.765625, .y = -5.76562}},
}};
constexpr std::array<Point2D, 2> kQuestionMarkTipLines{{
    {.x = 2.40625, .y = -5.76562},
    {.x = 2.40625, .y = -5.79688},
}};
constexpr std::array<CubicSegment, 4> kQuestionMarkInnerArc{{
    {.control1 = {.x = 2.34375, .y = -6.76562},
     .control2 = {.x = 2.92188, .y = -7.51562},
     .end = {.x = 3.71875, .y = -7.51562}},
    {.control1 = {.x = 4.4375, .y = -7.51562},
     .control2 = {.x = 4.98438, .y = -6.90625},
     .end = {.x = 4.98438, .y = -6.125}},
    {.control1 = {.x = 4.98438, .y = -5.59375},
     .control2 = {.x = 4.82812, .y = -5.35938},
     .end = {.x = 4.125, .y = -4.78125}},
    {.control1 = {.x = 3.17188, .y = -3.96875},
     .control2 = {.x = 2.90625, .y = -3.4375},
     .end = {.x = 2.9375, .y = -2.40625}},
}};
constexpr Point2D kQuestionMarkDotStart{.x = 4.625, .y = -1.75};
constexpr std::array<Point2D, 4> kQuestionMarkDotLines{{
    {.x = 2.8125, .y = -1.75},
    {.x = 2.8125, .y = 0.0},
    {.x = 4.625, .y = 0.0},
    {.x = 4.625, .y = -1.75},
}};

constexpr double kQuestionMarkScale{0.9};
constexpr int kQuestionMarkRed{0xff};
constexpr int kQuestionMarkAlpha{80};
constexpr int kQuestionMarkPenWidth{2};
}  // namespace

QPainterPath IncompleteThumbnail::m_sCachedPath;

IncompleteThumbnail::IncompleteThumbnail(std::shared_ptr<ThumbnailPixmapCache> thumbnailCache,
                                         const QSizeF& maxSize,
                                         const ImageId& imageId,
                                         const ImageTransformation& imageXform)
    : ThumbnailBase(std::move(thumbnailCache), maxSize, imageId, imageXform) {}

IncompleteThumbnail::~IncompleteThumbnail() = default;

void IncompleteThumbnail::drawQuestionMark(QPainter& painter, const QRectF& boundingRect) {
  // Because painting happens only from the main thread, we don't
  // need to care about concurrent access.
  if (m_sCachedPath.isEmpty()) {
    m_sCachedPath.moveTo(QPointF(kQuestionMarkStart.x, kQuestionMarkStart.y));
    for (const auto& segment : kQuestionMarkOuterArc) {
      m_sCachedPath.cubicTo(QPointF(segment.control1.x, segment.control1.y),
                            QPointF(segment.control2.x, segment.control2.y),
                            QPointF(segment.end.x, segment.end.y));
    }
    for (const auto& point : kQuestionMarkTipLines) {
      m_sCachedPath.lineTo(QPointF(point.x, point.y));
    }
    for (const auto& segment : kQuestionMarkInnerArc) {
      m_sCachedPath.cubicTo(QPointF(segment.control1.x, segment.control1.y),
                            QPointF(segment.control2.x, segment.control2.y),
                            QPointF(segment.end.x, segment.end.y));
    }
    m_sCachedPath.lineTo(QPointF(kQuestionMarkStart.x, kQuestionMarkStart.y));
    m_sCachedPath.moveTo(QPointF(kQuestionMarkDotStart.x, kQuestionMarkDotStart.y));
    for (const auto& point : kQuestionMarkDotLines) {
      m_sCachedPath.lineTo(QPointF(point.x, point.y));
    }
  }

  const QRectF textRect(m_sCachedPath.boundingRect());

  QTransform xform1;
  xform1.translate(-textRect.left(), -textRect.top());

  const QSizeF unscaledSize(textRect.size());
  QSizeF scaledSize(unscaledSize);
  scaledSize.scale(boundingRect.size() * kQuestionMarkScale, Qt::KeepAspectRatio);

  const double hscale = scaledSize.width() / unscaledSize.width();
  const double vscale = scaledSize.height() / unscaledSize.height();
  QTransform xform2;
  xform2.scale(hscale, vscale);

  // Position the text at the center of our bounding rect.
  const QSizeF translation(boundingRect.size() * 0.5 - scaledSize * 0.5);
  QTransform xform3;
  xform3.translate(translation.width(), translation.height());

  painter.setWorldTransform(xform1 * xform2 * xform3, true);
  painter.setRenderHint(QPainter::Antialiasing);

  QPen pen(QColor(kQuestionMarkRed, 0x00, 0x00, kQuestionMarkAlpha));
  pen.setWidth(kQuestionMarkPenWidth);
  pen.setCosmetic(true);
  painter.setPen(pen);

  painter.drawPath(m_sCachedPath);
}  // IncompleteThumbnail::drawQuestionMark

void IncompleteThumbnail::paintOverImage(QPainter& painter,
                                         [[maybe_unused]] const QTransform& imageToDisplay,
                                         [[maybe_unused]] const QTransform& thumbToDisplay) {
  drawQuestionMark(painter, boundingRect());
}
