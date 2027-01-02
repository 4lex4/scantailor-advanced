// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "Thumbnail.h"

#include <QColor>
#include <QPainter>
#include <Qt>
#include <memory>
#include <utility>

#include "ThumbnailBase.h"

namespace select_content {
namespace {
constexpr QColor kPageRectPenColor{0xff, 0x7f, 0x00};
constexpr QColor kContentRectPenColor{0x00, 0x00, 0xff};
constexpr QColor kContentRectBrushColor{0x00, 0x00, 0xff, 50};
}  // namespace

Thumbnail::Thumbnail(std::shared_ptr<ThumbnailPixmapCache> thumbnailCache,
                     const QSizeF& maxSize,
                     const ImageId& imageId,
                     const ImageTransformation& xform,
                     const QRectF& contentRect,
                     const QRectF& pageRect,
                     bool pageRectEnabled,
                     bool deviant)
    : ThumbnailBase(std::move(thumbnailCache), maxSize, imageId, xform),
      m_contentRect(contentRect),
      m_pageRect(pageRect),
      m_pageRectEnabled(pageRectEnabled),
      m_deviant(deviant) {}

void Thumbnail::paintOverImage(QPainter& painter, [[maybe_unused]] const QTransform& imageToDisplay, [[maybe_unused]] const QTransform& thumbToDisplay) {
  if (!m_contentRect.isNull()) {
    const QRectF pageRect(virtToThumb().mapRect(m_pageRect));

    painter.setRenderHint(QPainter::Antialiasing, false);

    if (m_pageRectEnabled) {
      QPen pen(kPageRectPenColor);
      pen.setWidth(1);
      pen.setCosmetic(true);
      painter.setPen(pen);

      painter.setBrush(Qt::NoBrush);

      painter.drawRect(pageRect);
    }

    QPen pen(kContentRectPenColor);
    pen.setWidth(1);
    pen.setCosmetic(true);
    painter.setPen(pen);

    painter.setBrush(kContentRectBrushColor);

    QRectF contentRect(virtToThumb().mapRect(m_contentRect));

    // Adjust to compensate for pen width.
    contentRect.adjust(-1, -1, 1, 1);
    contentRect = contentRect.intersected(pageRect);

    painter.drawRect(contentRect);
  }

  if (m_deviant) {
    paintDeviant(painter);
  }
}
}  // namespace select_content