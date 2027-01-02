// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "TabbedImageView.h"

#include <QKeySequence>
#include <QPointF>
#include <QRectF>
#include <QScrollBar>
#include <QShortcut>
#include <QString>
#include <QTabWidget>
#include <QWidget>
#include <Qt>
#include <algorithm>
#include <cmath>
#include <memory>
#include <qtmetamacros.h>
#include <utility>

#include "DespeckleView.h"
#include "ImageViewBase.h"
#include "ImageViewTab.h"
#include "core/Utils.h"

namespace output {
TabbedImageView::TabbedImageView(QWidget* parent) : QTabWidget(parent) {
  connect(this, &QTabWidget::currentChanged, this, &TabbedImageView::tabChangedSlot);
  setStatusTip(tr("Use Ctrl+1..5 to switch the tabs."));

  for (int i = 0; i < kTabShortcutCount; ++i) {
    m_tabShortcuts[i] = std::make_unique<QShortcut>(QKeySequence(Qt::CTRL | static_cast<Qt::Key>(Qt::Key_1 + i)), this)
                            .release();
    m_tabShortcuts[i]->setAutoRepeat(false);
    connect(m_tabShortcuts[i], &QShortcut::activated, this, [this, i]() { setCurrentIndex(i); });
  }
}

void TabbedImageView::addTab(QWidget* widget, const QString& label, ImageViewTab tab) {
  QTabWidget::addTab(widget, label);
  m_registry[widget] = tab;

  if (const auto* despeckleView = dynamic_cast<const DespeckleView*>(widget)) {
    connect(despeckleView, &DespeckleView::imageViewCreated,
            [this](ImageViewBase*) { copyViewZoomAndPos(m_prevImageViewTabIndex, currentIndex()); });
  }
}

void TabbedImageView::setCurrentTab(const ImageViewTab tab) {
  const int cnt = count();
  for (int i = 0; i < cnt; ++i) {
    QWidget* wgt = widget(i);
    const auto it = m_registry.find(wgt);
    if (it != m_registry.end()) {
      if (it->second == tab) {
        setCurrentIndex(i);
        break;
      }
    }
  }
}

void TabbedImageView::tabChangedSlot(const int idx) {
  QWidget* wgt = widget(idx);
  const auto it = m_registry.find(wgt);
  if (it != m_registry.end()) {
    emit tabChanged(it->second);
  }

  copyViewZoomAndPos(m_prevImageViewTabIndex, idx);

  if (core::Utils::castOrFindChild<ImageViewBase*>(widget(idx)) != nullptr) {
    m_prevImageViewTabIndex = idx;
  }
}

void TabbedImageView::setImageRectMap(std::unique_ptr<TabImageRectMap> tabImageRectMap) {
  m_tabImageRectMap = std::move(tabImageRectMap);
}

void TabbedImageView::copyViewZoomAndPos(const int oldIdx, const int newIdx) const {
  if (m_tabImageRectMap == nullptr) {
    return;
  }

  if ((m_registry.find(widget(oldIdx)) == m_registry.end()) || (m_registry.find(widget(newIdx)) == m_registry.end())) {
    return;
  }
  const ImageViewTab oldViewTab = m_registry.at(widget(oldIdx));
  const ImageViewTab newViewTab = m_registry.at(widget(newIdx));

  if ((m_tabImageRectMap->find(oldViewTab) == m_tabImageRectMap->end())
      || (m_tabImageRectMap->find(newViewTab) == m_tabImageRectMap->end())) {
    return;
  }
  const QRectF& oldViewRect = m_tabImageRectMap->at(oldViewTab);
  const QRectF& newViewRect = m_tabImageRectMap->at(newViewTab);

  const auto* oldImageView = core::Utils::castOrFindChild<ImageViewBase*>(widget(oldIdx));
  auto* newImageView = core::Utils::castOrFindChild<ImageViewBase*>(widget(newIdx));
  if ((oldImageView == nullptr) || (newImageView == nullptr)) {
    return;
  }
  if (oldImageView == newImageView) {
    return;
  }

  if (oldImageView->zoomLevel() != 1.0) {
    const QPointF viewFocus
        = getFocus(oldViewRect, *oldImageView->horizontalScrollBar(), *oldImageView->verticalScrollBar());
    const double zoomFactor
        = std::max(newViewRect.width(), newViewRect.height()) / std::max(oldViewRect.width(), oldViewRect.height());
    newImageView->setZoomLevel(std::max(1.0, oldImageView->zoomLevel() * zoomFactor));
    setFocus(*newImageView->horizontalScrollBar(), *newImageView->verticalScrollBar(), newViewRect, viewFocus);
  }
}

QPointF TabbedImageView::getFocus(const QRectF& rect, const QScrollBar& horBar, const QScrollBar& verBar) const {
  constexpr double kHalfFactor{ 0.5 };
  const int horBarLength = horBar.maximum() - horBar.minimum() + horBar.pageStep();
  const int verBarLength = verBar.maximum() - verBar.minimum() + verBar.pageStep();

  const double x = ((horBar.value() + (horBar.pageStep() * kHalfFactor)) / horBarLength) * rect.width() + rect.left();
  const double y = ((verBar.value() + (verBar.pageStep() * kHalfFactor)) / verBarLength) * rect.height() + rect.top();
  return {x, y};
}

void TabbedImageView::setFocus(QScrollBar& horBar, QScrollBar& verBar, const QRectF& rect, const QPointF& focal) const {
  constexpr double kHalfFactor{ 0.5 };
  const int horBarLength = horBar.maximum() - horBar.minimum() + horBar.pageStep();
  const int verBarLength = verBar.maximum() - verBar.minimum() + verBar.pageStep();

  auto horValue = static_cast<int>(
      std::round(((focal.x() - rect.left()) / rect.width()) * horBarLength - (horBar.pageStep() * kHalfFactor)));
  auto verValue = static_cast<int>(
      std::round(((focal.y() - rect.top()) / rect.height()) * verBarLength - (verBar.pageStep() * kHalfFactor)));

  horValue = std::clamp(horValue, horBar.minimum(), horBar.maximum());
  verValue = std::clamp(verValue, verBar.minimum(), verBar.maximum());

  horBar.setValue(horValue);
  verBar.setValue(verValue);
}
}  // namespace output
