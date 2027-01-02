// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ChangeDpiDialog.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QIntValidator>
#include <QLineEdit>
#include <QMessageBox>
#include <QWidget>
#include <algorithm>
#include <array>
#include <memory>
#include <qtmetamacros.h>
#include <set>
#include <utility>

#include "Dpi.h"
#include "PageId.h"
#include "PageSelectionAccessor.h"

namespace output {
namespace {
constexpr int kMaxCustomDpiInput{ 9999 };
constexpr int kMinValidDpi{ 72 };
constexpr int kMaxValidDpi{ 1200 };
}  // namespace

ChangeDpiDialog::ChangeDpiDialog(QWidget* parent,
                                 const Dpi& dpi,
                                 PageId curPage,
                                 const PageSelectionAccessor& pageSelectionAccessor)
    : QDialog(parent),
      m_pages(pageSelectionAccessor.allPages()),
      m_selectedPages(pageSelectionAccessor.selectedPages()),
      m_curPage(std::move(curPage)),
      m_scopeGroup(std::make_unique<QButtonGroup>(this).release()) {
  setupUi(this);
  m_scopeGroup->addButton(thisPageRB);
  m_scopeGroup->addButton(allPagesRB);
  m_scopeGroup->addButton(thisPageAndFollowersRB);
  m_scopeGroup->addButton(selectedPagesRB);
  if (m_selectedPages.size() <= 1) {
    selectedPagesWidget->setEnabled(false);
  }

  dpiSelector->setValidator(std::make_unique<QIntValidator>(dpiSelector).release());

  static constexpr std::array<int, 3> kCommonDpis{300, 400, 600};

  const int requestedDpi = std::max(dpi.horizontal(), dpi.vertical());
  m_customDpiString = QString::number(requestedDpi);

  int selectedIndex = -1;
  for (const int cdpi : kCommonDpis) {
    if (cdpi == requestedDpi) {
      selectedIndex = dpiSelector->count();
    }
    const QString cdpiStr(QString::number(cdpi));
    dpiSelector->addItem(cdpiStr, cdpiStr);
  }

  m_customItemIdx = dpiSelector->count();
  dpiSelector->addItem(tr("Custom"), m_customDpiString);

  if (selectedIndex != -1) {
    dpiSelector->setCurrentIndex(selectedIndex);
  } else {
    dpiSelector->setCurrentIndex(m_customItemIdx);
    dpiSelector->setEditable(true);
    dpiSelector->lineEdit()->setText(m_customDpiString);
    // It looks like we need to set a new validator
    // every time we make the combo box editable.
    dpiSelector->setValidator(std::make_unique<QIntValidator>(0, kMaxCustomDpiInput, dpiSelector).release());
  }

  connect(dpiSelector, &QComboBox::activated, this, &ChangeDpiDialog::dpiSelectionChanged);
  connect(dpiSelector, &QComboBox::editTextChanged, this, &ChangeDpiDialog::dpiEditTextChanged);
  connect(buttonBox, &QDialogButtonBox::accepted, this, &ChangeDpiDialog::onSubmit);
}

ChangeDpiDialog::~ChangeDpiDialog() = default;

void ChangeDpiDialog::dpiSelectionChanged(const int index) {
  dpiSelector->setEditable(index == m_customItemIdx);
  if (index == m_customItemIdx) {
    dpiSelector->setEditText(m_customDpiString);
    dpiSelector->lineEdit()->selectAll();
    // It looks like we need to set a new validator
    // every time we make the combo box editable.
    dpiSelector->setValidator(std::make_unique<QIntValidator>(0, kMaxCustomDpiInput, dpiSelector).release());
  }
}

void ChangeDpiDialog::dpiEditTextChanged(const QString& text) {
  if (dpiSelector->currentIndex() == m_customItemIdx) {
    m_customDpiString = text;
  }
}

void ChangeDpiDialog::onSubmit() {
  const QString dpiStr(dpiSelector->currentText());
  if (dpiStr.isEmpty()) {
    QMessageBox::warning(this, tr("Error"), tr("DPI is not set."));
    return;
  }

  const int dpi = dpiStr.toInt();
  if (dpi < kMinValidDpi) {
    QMessageBox::warning(this, tr("Error"), tr("DPI is too low!"));
    return;
  }

  if (dpi > kMaxValidDpi) {
    QMessageBox::warning(this, tr("Error"), tr("DPI is too high!"));
    return;
  }

  std::set<PageId> pages;

  if (thisPageRB->isChecked()) {
    pages.insert(m_curPage);
  } else if (allPagesRB->isChecked()) {
    m_pages.selectAll().swap(pages);
  } else if (thisPageAndFollowersRB->isChecked()) {
    m_pages.selectPagePlusFollowers(m_curPage).swap(pages);
  } else if (selectedPagesRB->isChecked()) {
    emit accepted(m_selectedPages, Dpi(dpi, dpi));
    accept();
    return;
  }

  emit accepted(pages, Dpi(dpi, dpi));

  // We assume the default connection from accepted() to accept()
  // was removed.
  accept();
}  // ChangeDpiDialog::onSubmit
}  // namespace output