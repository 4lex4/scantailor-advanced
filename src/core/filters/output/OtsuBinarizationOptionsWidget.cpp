// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "OtsuBinarizationOptionsWidget.h"

#include <QCursor>
#include <QLabel>
#include <QPoint>
#include <QPushButton>
#include <QSlider>
#include <QString>
#include <QTimer>
#include <QtWidgets/QToolTip>
#include <algorithm>
#include <memory>
#include <qtmetamacros.h>
#include <utility>

#include "../../Utils.h"
#include "BlackWhiteOptions.h"
#include "PageId.h"
#include "Params.h"
#include "Settings.h"

using namespace core;

namespace output {
namespace {
constexpr int kMinThresholdAdjustment{ -100 };
constexpr int kMaxThresholdAdjustment{ 100 };
constexpr int kDelayedStateChangeMs{ 750 };
}  // namespace

OtsuBinarizationOptionsWidget::OtsuBinarizationOptionsWidget(std::shared_ptr<Settings> settings)
    : m_settings(std::move(settings)), m_connectionManager([this]() { setupUiConnections(); }) {
  setupUi(this);

  darkerThresholdLink->setText(Utils::richTextForLink(darkerThresholdLink->text()));
  lighterThresholdLink->setText(Utils::richTextForLink(lighterThresholdLink->text()));
  thresholdSlider->setToolTip(QString::number(thresholdSlider->value()));

  thresholdSlider->setMinimum(kMinThresholdAdjustment);
  thresholdSlider->setMaximum(kMaxThresholdAdjustment);
  thresholLabel->setText(QString::number(thresholdSlider->value()));

  m_delayedStateChanger.setSingleShot(true);

  setupUiConnections();
}

void OtsuBinarizationOptionsWidget::updateUi(const PageId& pageId) {
  const auto block = m_connectionManager.getScopedBlock();

  const Params params(m_settings->getParams(pageId));
  m_pageId = pageId;
  m_colorParams = params.colorParams();

  updateView();
}

void OtsuBinarizationOptionsWidget::thresholdSliderReleased() {
  const int value = thresholdSlider->value();
  setThresholdAdjustment(value);

  emit stateChanged();
}

void OtsuBinarizationOptionsWidget::thresholdSliderValueChanged(int value) {
  thresholLabel->setText(QString::number(value));

  const QString tooltipText(QString::number(value));
  thresholdSlider->setToolTip(tooltipText);

  // Show the tooltip immediately.
  const QPoint center(thresholdSlider->rect().center());
  QPoint tooltipPos(thresholdSlider->mapFromGlobal(QCursor::pos()));
  tooltipPos.setY(center.y());
  tooltipPos.setX(std::clamp(tooltipPos.x(), 0, thresholdSlider->width()));
  tooltipPos = thresholdSlider->mapToGlobal(tooltipPos);
  QToolTip::showText(tooltipPos, tooltipText, thresholdSlider);

  if (thresholdSlider->isSliderDown()) {
    return;
  }

  setThresholdAdjustment(value);

  m_delayedStateChanger.start(kDelayedStateChangeMs);
}

void OtsuBinarizationOptionsWidget::setThresholdAdjustment(int value) {
  BlackWhiteOptions opt(m_colorParams.blackWhiteOptions());
  if (opt.thresholdAdjustment() == value) {
    return;
  }

  thresholLabel->setText(QString::number(value));

  opt.setThresholdAdjustment(value);
  m_colorParams.setBlackWhiteOptions(opt);
  m_settings->setColorParams(m_pageId, m_colorParams);
}

void OtsuBinarizationOptionsWidget::setLighterThreshold() {
  const auto block = m_connectionManager.getScopedBlock();

  thresholdSlider->setValue(thresholdSlider->value() - 1);
  setThresholdAdjustment(thresholdSlider->value());

  m_delayedStateChanger.start(kDelayedStateChangeMs);
}

void OtsuBinarizationOptionsWidget::setDarkerThreshold() {
  const auto block = m_connectionManager.getScopedBlock();

  thresholdSlider->setValue(thresholdSlider->value() + 1);
  setThresholdAdjustment(thresholdSlider->value());

  m_delayedStateChanger.start(kDelayedStateChangeMs);
}

void OtsuBinarizationOptionsWidget::setNeutralThreshold() {
  const auto block = m_connectionManager.getScopedBlock();

  thresholdSlider->setValue(0);
  setThresholdAdjustment(thresholdSlider->value());

  emit stateChanged();
}

void OtsuBinarizationOptionsWidget::updateView() {
  const BlackWhiteOptions blackWhiteOptions = m_colorParams.blackWhiteOptions();
  thresholdSlider->setValue(blackWhiteOptions.thresholdAdjustment());
  thresholLabel->setText(QString::number(blackWhiteOptions.thresholdAdjustment()));
}

void OtsuBinarizationOptionsWidget::setupUiConnections() {
  m_connectionManager.addConnection(
      connect(lighterThresholdLink, &QLabel::linkActivated, this, &OtsuBinarizationOptionsWidget::setLighterThreshold));
  m_connectionManager.addConnection(
      connect(darkerThresholdLink, &QLabel::linkActivated, this, &OtsuBinarizationOptionsWidget::setDarkerThreshold));
  m_connectionManager.addConnection(
      connect(thresholdSlider, &QSlider::sliderReleased, this, &OtsuBinarizationOptionsWidget::thresholdSliderReleased));
  m_connectionManager.addConnection(connect(thresholdSlider, &QSlider::valueChanged, this,
                                            &OtsuBinarizationOptionsWidget::thresholdSliderValueChanged));
  m_connectionManager.addConnection(
      connect(neutralThresholdBtn, &QPushButton::clicked, this, &OtsuBinarizationOptionsWidget::setNeutralThreshold));
  m_connectionManager.addConnection(
      connect(&m_delayedStateChanger, &QTimer::timeout, this, &OtsuBinarizationOptionsWidget::sendStateChanged));
}

void OtsuBinarizationOptionsWidget::sendStateChanged() {
  emit stateChanged();
}
}  // namespace output