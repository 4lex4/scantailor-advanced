// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "SauvolaBinarizationOptionsWidget.h"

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

SauvolaBinarizationOptionsWidget::SauvolaBinarizationOptionsWidget(std::shared_ptr<Settings> settings)
    : m_settings(std::move(settings)), m_connectionManager([this]() { setupUiConnections(); }) {
  setupUi(this);

  m_delayedStateChanger.setSingleShot(true);

  setupUiConnections();
}

void SauvolaBinarizationOptionsWidget::updateUi(const PageId& pageId) {
  const auto block = m_connectionManager.getScopedBlock();

  const Params params(m_settings->getParams(pageId));
  m_pageId = pageId;
  m_colorParams = params.colorParams();
  m_outputProcessingParams = m_settings->getOutputProcessingParams(pageId);

  updateView();
}

void SauvolaBinarizationOptionsWidget::windowSizeChanged(int value) {
  BlackWhiteOptions opt(m_colorParams.blackWhiteOptions());
  opt.setWindowSize(value);
  m_colorParams.setBlackWhiteOptions(opt);
  m_settings->setColorParams(m_pageId, m_colorParams);

  m_delayedStateChanger.start(kDelayedStateChangeMs);
}

void SauvolaBinarizationOptionsWidget::sauvolaCoefChanged(double value) {
  BlackWhiteOptions opt(m_colorParams.blackWhiteOptions());
  opt.setSauvolaCoef(value);
  m_colorParams.setBlackWhiteOptions(opt);
  m_settings->setColorParams(m_pageId, m_colorParams);

  m_delayedStateChanger.start(kDelayedStateChangeMs);
}

void SauvolaBinarizationOptionsWidget::updateView() {
  const BlackWhiteOptions blackWhiteOptions = m_colorParams.blackWhiteOptions();
  windowSize->setValue(blackWhiteOptions.getWindowSize());
  sauvolaCoef->setValue(blackWhiteOptions.getSauvolaCoef());
}

void SauvolaBinarizationOptionsWidget::sendStateChanged() {
  emit stateChanged();
}

void SauvolaBinarizationOptionsWidget::setupUiConnections() {
  m_connectionManager.addConnection(
      connect(windowSize, &QSpinBox::valueChanged, this, &SauvolaBinarizationOptionsWidget::windowSizeChanged));
  m_connectionManager.addConnection(
      connect(sauvolaCoef, &QDoubleSpinBox::valueChanged, this, &SauvolaBinarizationOptionsWidget::sauvolaCoefChanged));
  m_connectionManager.addConnection(
      connect(&m_delayedStateChanger, &QTimer::timeout, this, &SauvolaBinarizationOptionsWidget::sendStateChanged));
}
}  // namespace output