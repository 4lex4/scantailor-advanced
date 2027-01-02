// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "OptionsWidget.h"

#include <core/IconProvider.h>

#include <QAbstractButton>
#include <QButtonGroup>
#include <QObject>
#include <Qt>
#include <qtmetamacros.h>
#include <cassert>
#include <memory>
#include <set>
#include <utility>

#include "AutoManualMode.h"
#include "Dependencies.h"
#include "Filter.h"
#include "LayoutType.h"
#include "PageId.h"
#include "PageLayout.h"
#include "PageLayoutAdapter.h"
#include "Params.h"
#include "ProjectPages.h"
#include "Settings.h"
#include "SplitModeDialog.h"

namespace page_split {
OptionsWidget::OptionsWidget(std::shared_ptr<Settings> settings,
                             std::shared_ptr<ProjectPages> pageSequence,
                             PageSelectionAccessor pageSelectionAccessor)
    : m_settings(std::move(settings)),
      m_pages(std::move(pageSequence)),
      m_pageSelectionAccessor(std::move(pageSelectionAccessor)),
      m_connectionManager([this]() { setupUiConnections(); }) {
  setupUi(this);
  setupIcons();

  // Workaround for QTBUG-182
  auto* grp = std::make_unique<QButtonGroup>(this).release();
  grp->addButton(autoBtn);
  grp->addButton(manualBtn);

  setupUiConnections();
}

OptionsWidget::~OptionsWidget() = default;

void OptionsWidget::preUpdateUI(const PageId& pageId) {
  const auto block = m_connectionManager.getScopedBlock();

  m_pageId = pageId;
  const Settings::Record record(m_settings->getPageRecord(pageId.imageId()));
  const LayoutType layoutType(record.combinedLayoutType());

  switch (layoutType) {
    case LayoutType::AUTO_LAYOUT_TYPE:
      // Uncheck all buttons.  Can only be done
      // by playing with exclusiveness.
      twoPagesBtn->setChecked(true);
      twoPagesBtn->setAutoExclusive(false);
      twoPagesBtn->setChecked(false);
      twoPagesBtn->setAutoExclusive(true);
      break;
    case LayoutType::SINGLE_PAGE_UNCUT:
      singlePageUncutBtn->setChecked(true);
      break;
    case LayoutType::PAGE_PLUS_OFFCUT:
      pagePlusOffcutBtn->setChecked(true);
      break;
    case LayoutType::TWO_PAGES:
      twoPagesBtn->setChecked(true);
      break;
  }

  splitLineGroup->setVisible(layoutType != LayoutType::SINGLE_PAGE_UNCUT);

  if (layoutType == LayoutType::AUTO_LAYOUT_TYPE) {
    changeBtn->setEnabled(false);
    scopeLabel->setText("?");
  } else {
    changeBtn->setEnabled(true);
    scopeLabel->setText(tr("Set manually"));
  }

  // Uncheck both the Auto and Manual buttons.
  autoBtn->setChecked(true);
  autoBtn->setAutoExclusive(false);
  autoBtn->setChecked(false);
  autoBtn->setAutoExclusive(true);
  // And disable both of them.
  autoBtn->setEnabled(false);
  manualBtn->setEnabled(false);
}  // OptionsWidget::preUpdateUI

void OptionsWidget::postUpdateUI(const UiData& uiData) {
  const auto block = m_connectionManager.getScopedBlock();

  m_uiData = uiData;

  changeBtn->setEnabled(true);
  autoBtn->setEnabled(true);
  manualBtn->setEnabled(true);

  if (uiData.splitLineMode() == AutoManualMode::MODE_AUTO) {
    autoBtn->setChecked(true);
  } else {
    manualBtn->setChecked(true);
  }

  const PageLayout::Type layoutType = uiData.pageLayout().type();

  switch (layoutType) {
    case PageLayout::Type::SINGLE_PAGE_UNCUT:
      singlePageUncutBtn->setChecked(true);
      break;
    case PageLayout::Type::SINGLE_PAGE_CUT:
      pagePlusOffcutBtn->setChecked(true);
      break;
    case PageLayout::Type::TWO_PAGES:
      twoPagesBtn->setChecked(true);
      break;
  }

  splitLineGroup->setVisible(layoutType != PageLayout::Type::SINGLE_PAGE_UNCUT);

  if (uiData.layoutTypeAutoDetected()) {
    scopeLabel->setText(tr("Auto detected"));
  }
}  // OptionsWidget::postUpdateUI

void OptionsWidget::pageLayoutSetExternally(const PageLayout& pageLayout) {
  const auto block = m_connectionManager.getScopedBlock();

  m_uiData.setPageLayout(pageLayout);
  m_uiData.setSplitLineMode(AutoManualMode::MODE_MANUAL);
  commitCurrentParams();

  manualBtn->setChecked(true);

  emit invalidateThumbnail(m_pageId);
}

void OptionsWidget::layoutTypeButtonToggled(const bool checked) {
  if (!checked) {
    return;
  }

  LayoutType lt = LayoutType::AUTO_LAYOUT_TYPE;
  ProjectPages::LayoutType plt = ProjectPages::LayoutType::ONE_PAGE_LAYOUT;

  const QObject* button = sender();
  if (button == singlePageUncutBtn) {
    lt = LayoutType::SINGLE_PAGE_UNCUT;
  } else if (button == pagePlusOffcutBtn) {
    lt = LayoutType::PAGE_PLUS_OFFCUT;
  } else {
    assert(button == twoPagesBtn);
    lt = LayoutType::TWO_PAGES;
    plt = ProjectPages::LayoutType::TWO_PAGE_LAYOUT;
  }

  Settings::UpdateAction update;
  update.setLayoutType(lt);

  splitLineGroup->setVisible(lt != LayoutType::SINGLE_PAGE_UNCUT);
  scopeLabel->setText(tr("Set manually"));

  m_pages->setLayoutTypeFor(m_pageId.imageId(), plt);

  if ((lt == LayoutType::PAGE_PLUS_OFFCUT) || ((lt != LayoutType::SINGLE_PAGE_UNCUT) && (m_uiData.splitLineMode() == AutoManualMode::MODE_AUTO))) {
    m_settings->updatePage(m_pageId.imageId(), update);
    emit reloadRequested();
  } else {
    PageLayout::Type pageLayoutType = PageLayout::Type::SINGLE_PAGE_UNCUT;
    if (lt == LayoutType::SINGLE_PAGE_UNCUT) {
      pageLayoutType = PageLayout::Type::SINGLE_PAGE_UNCUT;
    } else {
      assert(lt == LayoutType::TWO_PAGES);
      pageLayoutType = PageLayout::Type::TWO_PAGES;
    }

    PageLayout newLayout(m_uiData.pageLayout());
    newLayout.setType(pageLayoutType);
    const Params newParams(newLayout, m_uiData.dependencies(), m_uiData.splitLineMode());

    update.setParams(newParams);
    m_settings->updatePage(m_pageId.imageId(), update);

    m_uiData.setPageLayout(newLayout);

    emit pageLayoutSetLocally(newLayout);
    emit invalidateThumbnail(m_pageId);
  }
}  // OptionsWidget::layoutTypeButtonToggled

void OptionsWidget::showChangeDialog() {
  const Settings::Record record(m_settings->getPageRecord(m_pageId.imageId()));
  const Params* params = record.params();
  if (!params) {
    return;
  }

  auto* dialog = std::make_unique<SplitModeDialog>(this, m_pageId, m_pageSelectionAccessor, record.combinedLayoutType(),
                                                   params->pageLayout().type())
                     .release();
  dialog->setAttribute(Qt::WA_DeleteOnClose);
  connect(dialog, &SplitModeDialog::accepted, this, &OptionsWidget::layoutTypeSet);
  dialog->show();
}

void OptionsWidget::layoutTypeSet(const std::set<PageId>& pages, const LayoutType layoutType, bool applyCut) {
  if (pages.empty()) {
    return;
  }

  const Params params = *(m_settings->getPageRecord(m_pageId.imageId()).params());

  if (layoutType != LayoutType::AUTO_LAYOUT_TYPE) {
    for (const PageId& pageId : pages) {
      Settings::UpdateAction updateAction;
      updateAction.setLayoutType(layoutType);
      if (applyCut && (layoutType != LayoutType::SINGLE_PAGE_UNCUT)) {
        Params newPageParams(params);
        const Params* oldPageParams = m_settings->getPageRecord(pageId.imageId()).params();
        if (oldPageParams) {
          const PageLayout newPageLayout = PageLayoutAdapter::adaptPageLayout(
              params.pageLayout(), oldPageParams->pageLayout().uncutOutline().boundingRect());

          updateAction.setLayoutType(newPageLayout.toLayoutType());
          newPageParams.setPageLayout(newPageLayout);

          Dependencies deps = oldPageParams->dependencies();
          deps.setLayoutType(newPageLayout.toLayoutType());
          newPageParams.setDependencies(deps);
        }
        updateAction.setParams(newPageParams);
      }
      m_settings->updatePage(pageId.imageId(), updateAction);
    }
  } else {
    for (const PageId& pageId : pages) {
      Settings::UpdateAction updateParams;
      updateParams.setLayoutType(layoutType);
      m_settings->updatePage(pageId.imageId(), updateParams);
    }
  }

  if (pages.size() > 1) {
    emit invalidateAllThumbnails();
  } else {
    for (const PageId& pageId : pages) {
      emit invalidateThumbnail(pageId);
    }
  }

  if (layoutType == LayoutType::AUTO_LAYOUT_TYPE) {
    scopeLabel->setText(tr("Auto detected"));
    emit reloadRequested();
  } else {
    scopeLabel->setText(tr("Set manually"));
  }
}  // OptionsWidget::layoutTypeSet

void OptionsWidget::splitLineModeChanged(const bool autoMode) {
  if (autoMode) {
    Settings::UpdateAction update;
    update.clearParams();
    m_settings->updatePage(m_pageId.imageId(), update);
    m_uiData.setSplitLineMode(AutoManualMode::MODE_AUTO);
    emit reloadRequested();
  } else {
    m_uiData.setSplitLineMode(AutoManualMode::MODE_MANUAL);
    commitCurrentParams();
  }
}

void OptionsWidget::commitCurrentParams() {
  const Params params(m_uiData.pageLayout(), m_uiData.dependencies(), m_uiData.splitLineMode());
  Settings::UpdateAction update;
  update.setParams(params);
  m_settings->updatePage(m_pageId.imageId(), update);
}

void OptionsWidget::setupUiConnections() {
  m_connectionManager.addConnection(
      connect(singlePageUncutBtn, &QAbstractButton::toggled, this, &OptionsWidget::layoutTypeButtonToggled));
  m_connectionManager.addConnection(
      connect(pagePlusOffcutBtn, &QAbstractButton::toggled, this, &OptionsWidget::layoutTypeButtonToggled));
  m_connectionManager.addConnection(
      connect(twoPagesBtn, &QAbstractButton::toggled, this, &OptionsWidget::layoutTypeButtonToggled));
  m_connectionManager.addConnection(
      connect(changeBtn, &QAbstractButton::clicked, this, &OptionsWidget::showChangeDialog));
  m_connectionManager.addConnection(
      connect(autoBtn, &QAbstractButton::toggled, this, &OptionsWidget::splitLineModeChanged));
}

void OptionsWidget::setupIcons() {
  const auto& iconProvider = IconProvider::getInstance();
  singlePageUncutBtn->setIcon(iconProvider.getIcon("single_page_uncut"));
  pagePlusOffcutBtn->setIcon(iconProvider.getIcon("right_page_plus_offcut"));
  twoPagesBtn->setIcon(iconProvider.getIcon("two_pages"));
}

/*============================= Widget::UiData ==========================*/

OptionsWidget::UiData::UiData() = default;

OptionsWidget::UiData::~UiData() = default;
}  // namespace page_split
