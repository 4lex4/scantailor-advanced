// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "PageLayoutAdapter.h"

#include <QLineF>
#include <QList>
#include <QPointF>
#include <algorithm>

#include "PageLayout.h"

namespace page_split {

QLineF PageLayoutAdapter::adaptCutter(const QLineF& cutterLine, const QRectF& newRect) {
  if (!newRect.isValid() || cutterLine.isNull()) {
    return cutterLine;
  }

  const QLineF upperBorder(newRect.topLeft(), newRect.topRight());
  QPointF upperIntersection;
  if (upperBorder.intersects(cutterLine, &upperIntersection) == QLineF::NoIntersection) {
    return cutterLine;
  }
  // if intersection is outside the rect
  if (upperIntersection.x() < newRect.topLeft().x()) {
    upperIntersection.setX(newRect.topLeft().x());
  } else if (upperIntersection.x() > newRect.topRight().x()) {
    upperIntersection.setX(newRect.topRight().x());
  }

  const QLineF lowerBorder(newRect.bottomLeft(), newRect.bottomRight());
  QPointF lowerIntersection;
  if (lowerBorder.intersects(cutterLine, &lowerIntersection) == QLineF::NoIntersection) {
    return cutterLine;
  }
  // if intersection is outside the rect
  if (lowerIntersection.x() < newRect.bottomLeft().x()) {
    lowerIntersection.setX(newRect.bottomLeft().x());
  } else if (lowerIntersection.x() > newRect.bottomRight().x()) {
    lowerIntersection.setX(newRect.bottomRight().x());
  }
  return {upperIntersection, lowerIntersection};
}

QList<QLineF> PageLayoutAdapter::adaptCutters(const QList<QLineF>& cuttersList, const QRectF& newRect) {
  QList<QLineF> adaptedCutters;

  for (const QLineF cutter : cuttersList) {
    const QLineF adaptedCutter = adaptCutter(cutter, newRect);
    adaptedCutters.append(adaptedCutter);
  }

  std::ranges::sort(adaptedCutters,
                    [](const QLineF& line1, const QLineF& line2) -> bool { return line1.x1() < line2.x1(); });

  // checking whether the cutters intersect each other inside the new rect, and if so fixing that
  const double upperBound = newRect.top();
  const double lowerBound = newRect.bottom();
  for (int i = 1; i < adaptedCutters.size(); i++) {
    QPointF intersection;
    QLineF cutterLeft = adaptedCutters.at(i - 1);
    QLineF cutterRight = adaptedCutters.at(i);

    if (cutterLeft.intersects(cutterRight, &intersection) == QLineF::NoIntersection) {
      continue;
    }

    if ((intersection.y() < lowerBound) && (intersection.y() > upperBound)) {
      if ((lowerBound - intersection.y()) <= (lowerBound - upperBound) / 2) {
        const double newY = lowerBound;
        cutterLeft.setP2(QPointF(intersection.x(), newY));
        cutterRight.setP2(QPointF(intersection.x(), newY));
      } else {
        const double newY = upperBound;
        cutterLeft.setP1(QPointF(intersection.x(), newY));
        cutterRight.setP1(QPointF(intersection.x(), newY));
      }
      adaptedCutters.replace(i - 1, cutterLeft);
      adaptedCutters.replace(i, cutterRight);
    }
  }
  return adaptedCutters;
}

void PageLayoutAdapter::correctPageLayoutType(PageLayout* layout) {
  const QRectF outline = layout->uncutOutline().boundingRect().toRect();

  if (layout->type() == PageLayout::Type::SINGLE_PAGE_CUT) {
    const QLineF cutterLine1 = layout->cutterLine(0).toLine();
    const QLineF cutterLine2 = layout->cutterLine(1).toLine();

    // if both cutter lines match left or right bound
    if (((cutterLine1.x1() == cutterLine1.x2())
         && ((cutterLine1.x1() == outline.left()) || (cutterLine1.x1() == outline.right())))
        && ((cutterLine2.x1() == cutterLine2.x2())
            && ((cutterLine2.x1() == outline.left()) || (cutterLine2.x1() == outline.right())))) {
      layout->setType(PageLayout::Type::SINGLE_PAGE_UNCUT);
    }

    // if cutter lines match or intersect inside outline (not valid)
    QPointF intersection;
    const QLineF::IntersectType intersectType = cutterLine1.intersects(cutterLine2, &intersection);
    if (((intersectType != QLineF::NoIntersection)
         && (((intersection.y() > outline.top()) && (intersection.y() < outline.bottom()))))
        || ((intersectType == QLineF::NoIntersection) && (cutterLine1.pointAt(0) == cutterLine2.pointAt(0)))) {
      layout->setType(PageLayout::Type::SINGLE_PAGE_UNCUT);
    }
  }

  if (layout->type() == PageLayout::Type::TWO_PAGES) {
    const QLineF cutterLine1 = layout->cutterLine(0).toLine();

    // if the cutter line matches left or right bound
    if ((cutterLine1.x1() == cutterLine1.x2())
        && ((cutterLine1.x1() == outline.left()) || (cutterLine1.x1() == outline.right()))) {
      layout->setType(PageLayout::Type::SINGLE_PAGE_UNCUT);
    }
  }
}

PageLayout PageLayoutAdapter::adaptPageLayout(const PageLayout& pageLayout, const QRectF& outline) {
  if (pageLayout.uncutOutline().boundingRect() == outline) {
    return pageLayout;
  }

  PageLayout newPageLayout;

  if (pageLayout.type() == PageLayout::Type::SINGLE_PAGE_CUT) {
    const QList<QLineF> adaptedCutters
        = PageLayoutAdapter::adaptCutters({pageLayout.cutterLine(0), pageLayout.cutterLine(1)}, outline);
    newPageLayout = PageLayout(outline, adaptedCutters.at(0), adaptedCutters.at(1));
    correctPageLayoutType(&newPageLayout);
  } else if (pageLayout.type() == PageLayout::Type::TWO_PAGES) {
    const QLineF adaptedCutter = PageLayoutAdapter::adaptCutter(pageLayout.cutterLine(0), outline);
    newPageLayout = PageLayout(outline, adaptedCutter);
    correctPageLayoutType(&newPageLayout);
  } else {
    newPageLayout = PageLayout(outline);
  }
  return newPageLayout;
}
}  // namespace page_split
