// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QPixmap>
#include <memory>

#include "PageLayout.h"
#include "ThumbnailBase.h"

class QPointF;
class QSizeF;
class QPolygonF;
class ThumbnailPixmapCache;
class ImageId;
class ImageTransformation;

namespace page_split {
class Thumbnail : public ThumbnailBase {
 public:
  Thumbnail(std::shared_ptr<ThumbnailPixmapCache> thumbnailCache,
            const QSizeF& maxSize,
            const ImageId& imageId,
            const ImageTransformation& xform,
            PageLayout layout,
            bool leftHalfRemoved,
            bool rightHalfRemoved);

 protected:
  void prePaintOverImage(QPainter& painter,
                         const QTransform& imageToDisplay,
                         const QTransform& thumbToDisplay) override;

 private:
  QPointF subPageCenter(const QPolygonF& leftPage,
                        const QPolygonF& rightPage,
                        const QTransform& imageToDisplay,
                        int subpageIdx);

  PageLayout m_layout;
  QPixmap m_trashPixmap;
  bool m_leftHalfRemoved;
  bool m_rightHalfRemoved;
};
}  // namespace page_split
