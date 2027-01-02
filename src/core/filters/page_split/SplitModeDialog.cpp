// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "SplitModeDialog.h"

#include <core/IconProvider.h>

#include <QAbstractButton>
#include <QButtonGroup>
#include <QDialog>
#include <QDialogButtonBox>
#include <QWidget>
#include <qtmetamacros.h>
#include <cassert>
#include <set>
#include <utility>

#include "LayoutType.h"
#include "PageId.h"
#include "PageLayout.h"
#include "PageSelectionAccessor.h"

namespace page_split {
namespace {
constexpr int kLayoutIconSize{32};
}  // namespace

SplitModeDialog::SplitModeDialog(QWidget* const parent,
                                 PageId curPage,
                                 const PageSelectionAccessor& pageSelectionAccessor,
                                 const LayoutType layoutType,
                                 const PageLayout::Type autoDetectedLayoutType)
    : QDialog(parent),
      m_pages(pageSelectionAccessor.allPages()),
      m_selectedPages(pageSelectionAccessor.selectedPages()),
      m_curPage(std::move(curPage)),
      m_scopeGroup(new QButtonGroup(this)),
      m_layoutType(layoutType),
      m_autoDetectedLayoutType(autoDetectedLayoutType) {
  setupUi(this);
  m_scopeGroup->addButton(thisPageRB);
  m_scopeGroup->addButton(allPagesRB);
  m_scopeGroup->addButton(thisPageAndFollowersRB);
  m_scopeGroup->addButton(thisEveryOtherRB);
  m_scopeGroup->addButton(everyOtherRB);
  m_scopeGroup->addButton(selectedPagesRB);
  m_scopeGroup->addButton(everyOtherSelectedRB);
  if (m_selectedPages.size() <= 1) {
    selectedPagesRB->setEnabled(false);
    selectedPagesHint->setEnabled(false);
    everyOtherSelectedRB->setEnabled(false);
    everyOtherSelectedHint->setEnabled(false);
  }

  layoutTypeLabel->setPixmap(iconFor(m_layoutType).pixmap(kLayoutIconSize, kLayoutIconSize));
  if (m_layoutType == LayoutType::AUTO_LAYOUT_TYPE) {
    modeAuto->setChecked(true);
    applyCutOption->setEnabled(false);
  } else {
    modeManual->setChecked(true);
    applyCutOption->setEnabled(true);
  }

  connect(modeAuto, &QAbstractButton::pressed, this, &SplitModeDialog::autoDetectionSelected);
  connect(modeManual, &QAbstractButton::pressed, this, &SplitModeDialog::manualModeSelected);
  connect(buttonBox, &QDialogButtonBox::accepted, this, &SplitModeDialog::onSubmit);
}

SplitModeDialog::~SplitModeDialog() = default;

void SplitModeDialog::autoDetectionSelected() {
  layoutTypeLabel->setPixmap(iconFor(LayoutType::AUTO_LAYOUT_TYPE).pixmap(kLayoutIconSize, kLayoutIconSize));
  applyCutOption->setEnabled(false);
  applyCutOption->setChecked(false);
}

void SplitModeDialog::manualModeSelected() {
  layoutTypeLabel->setPixmap(iconFor(combinedLayoutType()).pixmap(kLayoutIconSize, kLayoutIconSize));
  applyCutOption->setEnabled(true);
}

void SplitModeDialog::onSubmit() {
  LayoutType layoutType = LayoutType::AUTO_LAYOUT_TYPE;
  if (modeManual->isChecked()) {
    layoutType = combinedLayoutType();
  }

  std::set<PageId> pages;

  if (thisPageRB->isChecked()) {
    pages.insert(m_curPage);
  } else if (allPagesRB->isChecked()) {
    m_pages.selectAll().swap(pages);
  } else if (thisPageAndFollowersRB->isChecked()) {
    m_pages.selectPagePlusFollowers(m_curPage).swap(pages);
  } else if (selectedPagesRB->isChecked()) {
    emit accepted(m_selectedPages, layoutType, applyCutOption->isChecked());
    accept();
    return;
  } else if (everyOtherRB->isChecked()) {
    m_pages.selectEveryOther(m_curPage).swap(pages);
  } else if (thisEveryOtherRB->isChecked()) {
    std::set<PageId> tmp;
    m_pages.selectPagePlusFollowers(m_curPage).swap(tmp);
    auto it = tmp.begin();
    for (int i = 0; it != tmp.end(); ++it, ++i) {
      if (i % 2 == 0) {
        pages.insert(*it);
      }
    }
  } else if (everyOtherSelectedRB->isChecked()) {
    auto it = m_selectedPages.begin();
    for (int i = 0; it != m_selectedPages.end(); ++it, ++i) {
      if (i % 2 == 0) {
        pages.insert(*it);
      }
    }
  }

  emit accepted(pages, layoutType, applyCutOption->isChecked());
  // We assume the default connection from accepted() to accept()
  // was removed.
  accept();
}  // SplitModeDialog::onSubmit

LayoutType SplitModeDialog::combinedLayoutType() const {
  if (m_layoutType != LayoutType::AUTO_LAYOUT_TYPE) {
    return m_layoutType;
  }

  switch (m_autoDetectedLayoutType) {
    case PageLayout::Type::SINGLE_PAGE_UNCUT:
      return LayoutType::SINGLE_PAGE_UNCUT;
    case PageLayout::Type::SINGLE_PAGE_CUT:
      return LayoutType::PAGE_PLUS_OFFCUT;
    case PageLayout::Type::TWO_PAGES:
      return LayoutType::TWO_PAGES;
  }

  assert(!"Unreachable");
  return LayoutType::AUTO_LAYOUT_TYPE;
}

QIcon SplitModeDialog::iconFor(const LayoutType layoutType) {
  QIcon icon;
  switch (layoutType) {
    case LayoutType::AUTO_LAYOUT_TYPE:
      icon = IconProvider::getInstance().getIcon("layout_type_auto");
      break;
    case LayoutType::SINGLE_PAGE_UNCUT:
      icon = IconProvider::getInstance().getIcon("single_page_uncut");
      break;
    case LayoutType::PAGE_PLUS_OFFCUT:
      icon = IconProvider::getInstance().getIcon("right_page_plus_offcut");
      break;
    case LayoutType::TWO_PAGES:
      icon = IconProvider::getInstance().getIcon("two_pages");
      break;
  }
  return icon;
}
}  // namespace page_split
