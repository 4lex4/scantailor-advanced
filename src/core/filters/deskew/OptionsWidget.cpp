// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "OptionsWidget.h"

#include <QAbstractButton>
#include <QChar>
#include <QDoubleSpinBox>
#include <QWidget>
#include <Qt>
#include <qtmetamacros.h>
#include <memory>
#include <set>
#include <utility>

#include "ApplyDialog.h"
#include "AutoManualMode.h"
#include "PageId.h"
#include "Params.h"
#include "Settings.h"

namespace deskew {
namespace {
constexpr char16_t kDegreeSymbolCode{0x00B0};
}  // namespace

const double OptionsWidget::MAX_ANGLE = 45.0;

OptionsWidget::OptionsWidget(std::shared_ptr<Settings> settings, PageSelectionAccessor pageSelectionAccessor)
    : m_settings(std::move(settings)),
      m_pageSelectionAccessor(std::move(pageSelectionAccessor)),
      m_connectionManager([this]() { setupUiConnections(); }) {
  setupUi(this);
  angleSpinBox->setSuffix(QChar(kDegreeSymbolCode));  // the degree symbol
  angleSpinBox->setRange(-MAX_ANGLE, MAX_ANGLE);
  angleSpinBox->adjustSize();
  setSpinBoxUnknownState();

  setupUiConnections();
}

OptionsWidget::~OptionsWidget() = default;

void OptionsWidget::showDeskewDialog() {
  auto* dialog = std::make_unique<ApplyDialog>(this, m_pageId, m_pageSelectionAccessor).release();
  dialog->setAttribute(Qt::WA_DeleteOnClose);
  dialog->setWindowTitle(tr("Apply Deskew"));
  connect(dialog, &ApplyDialog::appliedTo, this, &OptionsWidget::appliedTo);
  connect(dialog, &ApplyDialog::appliedToAllPages, this, &OptionsWidget::appliedToAllPages);
  dialog->show();
}

void OptionsWidget::appliedTo(const std::set<PageId>& pages) {
  if (pages.empty()) {
    return;
  }

  const Params params(m_uiData.effectiveDeskewAngle(), m_uiData.dependencies(), m_uiData.mode());
  m_settings->setDegrees(pages, params);

  if (pages.size() > 1) {
    emit invalidateAllThumbnails();
  } else {
    for (const PageId& pageId : pages) {
      emit invalidateThumbnail(pageId);
    }
  }
}

void OptionsWidget::appliedToAllPages(const std::set<PageId>& pages) {
  if (pages.empty()) {
    return;
  }

  const Params params(m_uiData.effectiveDeskewAngle(), m_uiData.dependencies(), m_uiData.mode());
  m_settings->setDegrees(pages, params);
  emit invalidateAllThumbnails();
}

void OptionsWidget::manualDeskewAngleSetExternally(const double degrees) {
  m_uiData.setEffectiveDeskewAngle(degrees);
  m_uiData.setMode(AutoManualMode::MODE_MANUAL);
  updateModeIndication(AutoManualMode::MODE_MANUAL);
  setSpinBoxKnownState(degreesToSpinBox(degrees));
  commitCurrentParams();

  emit invalidateThumbnail(m_pageId);
}

void OptionsWidget::preUpdateUI(const PageId& pageId) {
  const auto block = m_connectionManager.getScopedBlock();

  m_pageId = pageId;
  setSpinBoxUnknownState();
  autoBtn->setChecked(true);
  autoBtn->setEnabled(false);
  manualBtn->setEnabled(false);
}

void OptionsWidget::postUpdateUI(const UiData& uiData) {
  const auto block = m_connectionManager.getScopedBlock();

  m_uiData = uiData;
  autoBtn->setEnabled(true);
  manualBtn->setEnabled(true);
  updateModeIndication(uiData.mode());
  setSpinBoxKnownState(degreesToSpinBox(uiData.effectiveDeskewAngle()));
}

void OptionsWidget::spinBoxValueChanged(const double value) {
  const auto block = m_connectionManager.getScopedBlock();

  const double degrees = spinBoxToDegrees(value);
  m_uiData.setEffectiveDeskewAngle(degrees);
  m_uiData.setMode(AutoManualMode::MODE_MANUAL);
  updateModeIndication(AutoManualMode::MODE_MANUAL);
  commitCurrentParams();

  emit manualDeskewAngleSet(degrees);
  emit invalidateThumbnail(m_pageId);
}

void OptionsWidget::modeChanged(const bool autoMode) {
  if (autoMode) {
    m_uiData.setMode(AutoManualMode::MODE_AUTO);
    m_settings->clearPageParams(m_pageId);
    emit reloadRequested();
  } else {
    m_uiData.setMode(AutoManualMode::MODE_MANUAL);
    commitCurrentParams();
  }
}

void OptionsWidget::updateModeIndication(const AutoManualMode mode) {
  const auto block = m_connectionManager.getScopedBlock();

  if (mode == AutoManualMode::MODE_AUTO) {
    autoBtn->setChecked(true);
  } else {
    manualBtn->setChecked(true);
  }
}

void OptionsWidget::setSpinBoxUnknownState() {
  const auto block = m_connectionManager.getScopedBlock();

  angleSpinBox->setSpecialValueText("?");
  angleSpinBox->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
  angleSpinBox->setValue(angleSpinBox->minimum());
  angleSpinBox->setEnabled(false);
}

void OptionsWidget::setSpinBoxKnownState(const double angle) {
  const auto block = m_connectionManager.getScopedBlock();

  angleSpinBox->setSpecialValueText("");
  angleSpinBox->setValue(angle);

  // Right alignment doesn't work correctly, so we use the left one.
  angleSpinBox->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
  angleSpinBox->setEnabled(true);
}

void OptionsWidget::commitCurrentParams() {
  const Params params(m_uiData.effectiveDeskewAngle(), m_uiData.dependencies(), m_uiData.mode());
  m_settings->setPageParams(m_pageId, params);
}

double OptionsWidget::spinBoxToDegrees(const double sbValue) {
  // The spin box shows the angle in a usual geometric way,
  // with positive angles going counter-clockwise.
  // Internally, we operate with angles going clockwise,
  // because the Y axis points downwards in computer graphics.
  return -sbValue;
}

double OptionsWidget::degreesToSpinBox(const double degrees) {
  // See above.
  return -degrees;
}

void OptionsWidget::setupUiConnections() {
  m_connectionManager.addConnection(
      connect(angleSpinBox, &QDoubleSpinBox::valueChanged, this, &OptionsWidget::spinBoxValueChanged));
  m_connectionManager.addConnection(connect(autoBtn, &QAbstractButton::toggled, this, &OptionsWidget::modeChanged));
  m_connectionManager.addConnection(
      connect(applyDeskewBtn, &QAbstractButton::clicked, this, &OptionsWidget::showDeskewDialog));
}

/*========================== OptionsWidget::UiData =========================*/

OptionsWidget::UiData::UiData() = default;

OptionsWidget::UiData::~UiData() = default;
}  // namespace deskew
