// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "StatusBarPanel.h"

#include <core/IconProvider.h>

#include <QPointF>
#include <QSizeF>
#include <QtCore/QFileInfo>
#include <QtTypes>
#include <cmath>
#include <cstddef>

#include "PageId.h"
#include "Units.h"
#include "UnitsProvider.h"
#include "ZoneCreationMode.h"

namespace {
constexpr qsizetype kMaxPageNameLength{ 15 };
constexpr qsizetype kTruncatedPageNameLength{ 13 };
constexpr qsizetype kSubPageNameLength{ 11 };
constexpr double kDecimalRoundingScale{ 10.0 };
constexpr int kZoneIconSize{ 16 };
}  // namespace

StatusBarPanel::StatusBarPanel() {
  ui.setupUi(this);
}

void StatusBarPanel::onMousePosChanged(const QPointF& mousePos) {
  StatusBarPanel::m_mousePos = mousePos;
  mousePosChanged();
}

void StatusBarPanel::onPhysSizeChanged(const QSizeF& physSize) {
  StatusBarPanel::m_physSize = physSize;
  physSizeChanged();
}

void StatusBarPanel::onDpiChanged(const Dpi& dpi) {
  StatusBarPanel::m_dpi = dpi;
}

void StatusBarPanel::onImageViewInfoProviderStopped() {
  onMousePosChanged(QPointF());
  onPhysSizeChanged(QRectF().size());
  m_dpi = Dpi();
}

void StatusBarPanel::updatePage(int pageNumber, size_t pageCount, const PageId& pageId) {
  ui.pageNoLabel->setText(tr("p. %1 / %2").arg(pageNumber).arg(pageCount));
  ui.pageNoLabel->setVisible(true);

  QString pageFileInfo = QFileInfo(pageId.imageId().filePath()).completeBaseName();
  if (pageFileInfo.size() > kMaxPageNameLength) {
    pageFileInfo = "..." + pageFileInfo.right(kTruncatedPageNameLength);
  }
  if (pageId.subPage() != PageId::SubPage::SINGLE_PAGE) {
    pageFileInfo = pageFileInfo.right(kSubPageNameLength)
                   + ((pageId.subPage() == PageId::SubPage::LEFT_PAGE) ? tr(" [L]") : tr(" [R]"));
  }

  ui.pageInfoLine->setVisible(true);
  ui.pageInfoLabel->setText(pageFileInfo);
  ui.pageInfoLabel->setVisible(true);
}

namespace {
inline void clearAndHideLabel(QLabel* widget) {
  widget->clear();
  widget->hide();
}
}  // namespace

void StatusBarPanel::clear() {
  clearAndHideLabel(ui.mousePosLabel);
  clearAndHideLabel(ui.physSizeLabel);
  clearAndHideLabel(ui.pageNoLabel);
  clearAndHideLabel(ui.pageInfoLabel);
  clearAndHideLabel(ui.zoneModeLabel);

  ui.mousePosLine->setVisible(false);
  ui.physSizeLine->setVisible(false);
  ui.pageInfoLine->setVisible(false);
  ui.zoneModeLine->setVisible(false);
}

void StatusBarPanel::onUnitsChanged(Units) {
  mousePosChanged();
  physSizeChanged();
}

void StatusBarPanel::mousePosChanged() {
  if (!m_mousePos.isNull() && !m_dpi.isNull()) {
    double x = m_mousePos.x();
    double y = m_mousePos.y();
    UnitsProvider::getInstance().convertFrom(x, y, Units::PIXELS, m_dpi);

    switch (UnitsProvider::getInstance().getUnits()) {
      case Units::PIXELS:
      case Units::MILLIMETRES:
        x = std::ceil(x);
        y = std::ceil(y);
        break;
      default:
        x = std::ceil(x * kDecimalRoundingScale) / kDecimalRoundingScale;
        y = std::ceil(y * kDecimalRoundingScale) / kDecimalRoundingScale;
        break;
    }

    ui.mousePosLine->setVisible(true);
    ui.mousePosLabel->setText(QString("%1, %2").arg(x).arg(y));
    ui.mousePosLabel->setVisible(true);
  } else {
    clearAndHideLabel(ui.mousePosLabel);
    ui.mousePosLine->setVisible(false);
  }
}

void StatusBarPanel::physSizeChanged() {
  if (!m_physSize.isNull() && !m_dpi.isNull()) {
    double width = m_physSize.width();
    double height = m_physSize.height();
    UnitsProvider::getInstance().convertFrom(width, height, Units::PIXELS, m_dpi);

    const Units units = UnitsProvider::getInstance().getUnits();
    switch (units) {
      case Units::PIXELS:
      case Units::MILLIMETRES:
        width = std::round(width);
        height = std::round(height);
        break;
      case Units::CENTIMETRES:
      case Units::INCHES:
        width = std::round(width * kDecimalRoundingScale) / kDecimalRoundingScale;
        height = std::round(height * kDecimalRoundingScale) / kDecimalRoundingScale;
        break;
    }

    ui.physSizeLine->setVisible(true);
    ui.physSizeLabel->setText(QString("%1 x %2 %3").arg(width).arg(height).arg(unitsToLocalizedString(units)));
    ui.physSizeLabel->setVisible(true);
  } else {
    clearAndHideLabel(ui.physSizeLabel);
    ui.physSizeLine->setVisible(false);
  }
}

void StatusBarPanel::onZoneModeChanged(ZoneCreationMode mode) {
  switch (mode) {
    case ZoneCreationMode::RECTANGULAR:
      ui.zoneModeLabel->setPixmap(
          IconProvider::getInstance().getIcon("rectangular-zone-mode").pixmap(kZoneIconSize, kZoneIconSize));
      break;
    case ZoneCreationMode::LASSO:
      ui.zoneModeLabel->setPixmap(
          IconProvider::getInstance().getIcon("lasso-zone-mode").pixmap(kZoneIconSize, kZoneIconSize));
      break;
    case ZoneCreationMode::POLYGONAL:
      ui.zoneModeLabel->setPixmap(
          IconProvider::getInstance().getIcon("polygonal-zone-mode").pixmap(kZoneIconSize, kZoneIconSize));
      break;
  }
  ui.zoneModeLabel->setVisible(true);
  ui.zoneModeLine->setVisible(true);
}

void StatusBarPanel::onZoneModeProviderStopped() {
  clearAndHideLabel(ui.zoneModeLabel);
  ui.zoneModeLine->setVisible(false);
}
