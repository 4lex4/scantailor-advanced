// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "WolfBinarizationOptionsWidget.h"

#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QTimer>
#include <memory>
#include <qtmetamacros.h>
#include <utility>

#include "BlackWhiteOptions.h"
#include "PageId.h"
#include "Params.h"
#include "Settings.h"

namespace output {
namespace {
constexpr int kDelayedStateChangeMs{ 750 };
}  // namespace

WolfBinarizationOptionsWidget::WolfBinarizationOptionsWidget(std::shared_ptr<Settings> settings)
    : m_settings(std::move(settings)), m_connectionManager([this]() { setupUiConnections(); }) {
  setupUi(this);

  m_delayedStateChanger.setSingleShot(true);

  setupUiConnections();
}

void WolfBinarizationOptionsWidget::updateUi(const PageId& pageId) {
  const auto block = m_connectionManager.getScopedBlock();

  const Params params(m_settings->getParams(pageId));
  m_pageId = pageId;
  m_colorParams = params.colorParams();
  m_outputProcessingParams = m_settings->getOutputProcessingParams(pageId);

  updateView();
}

void WolfBinarizationOptionsWidget::windowSizeChanged(int value) {
  BlackWhiteOptions opt(m_colorParams.blackWhiteOptions());
  opt.setWindowSize(value);
  m_colorParams.setBlackWhiteOptions(opt);
  m_settings->setColorParams(m_pageId, m_colorParams);

  m_delayedStateChanger.start(kDelayedStateChangeMs);
}

void WolfBinarizationOptionsWidget::lowerBoundChanged(int value) {
  BlackWhiteOptions opt(m_colorParams.blackWhiteOptions());
  opt.setWolfLowerBound(value);
  m_colorParams.setBlackWhiteOptions(opt);
  m_settings->setColorParams(m_pageId, m_colorParams);

  m_delayedStateChanger.start(kDelayedStateChangeMs);
}

void WolfBinarizationOptionsWidget::upperBoundChanged(int value) {
  BlackWhiteOptions opt(m_colorParams.blackWhiteOptions());
  opt.setWolfUpperBound(value);
  m_colorParams.setBlackWhiteOptions(opt);
  m_settings->setColorParams(m_pageId, m_colorParams);

  m_delayedStateChanger.start(kDelayedStateChangeMs);
}

void WolfBinarizationOptionsWidget::wolfCoefChanged(double value) {
  BlackWhiteOptions opt(m_colorParams.blackWhiteOptions());
  opt.setWolfCoef(value);
  m_colorParams.setBlackWhiteOptions(opt);
  m_settings->setColorParams(m_pageId, m_colorParams);

  m_delayedStateChanger.start(kDelayedStateChangeMs);
}

void WolfBinarizationOptionsWidget::updateView() {
  const BlackWhiteOptions blackWhiteOptions = m_colorParams.blackWhiteOptions();
  windowSize->setValue(blackWhiteOptions.getWindowSize());
  lowerBound->setValue(blackWhiteOptions.getWolfLowerBound());
  upperBound->setValue(blackWhiteOptions.getWolfUpperBound());
  wolfCoef->setValue(blackWhiteOptions.getWolfCoef());
}

void WolfBinarizationOptionsWidget::sendStateChanged() {
  emit stateChanged();
}

void WolfBinarizationOptionsWidget::setupUiConnections() {
  m_connectionManager.addConnection(
      connect(windowSize, &QSpinBox::valueChanged, this, &WolfBinarizationOptionsWidget::windowSizeChanged));
  m_connectionManager.addConnection(
      connect(lowerBound, &QSpinBox::valueChanged, this, &WolfBinarizationOptionsWidget::lowerBoundChanged));
  m_connectionManager.addConnection(
      connect(upperBound, &QSpinBox::valueChanged, this, &WolfBinarizationOptionsWidget::upperBoundChanged));
  m_connectionManager.addConnection(
      connect(wolfCoef, &QDoubleSpinBox::valueChanged, this, &WolfBinarizationOptionsWidget::wolfCoefChanged));
  m_connectionManager.addConnection(
      connect(&m_delayedStateChanger, &QTimer::timeout, this, &WolfBinarizationOptionsWidget::sendStateChanged));
}
}  // namespace output