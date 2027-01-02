// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "SystemLoadWidget.h"

#include <core/IconProvider.h>

#include <QCursor>
#include <QPoint>
#include <QSettings>
#include <QSlider>
#include <QThread>
#include <QToolButton>
#include <QToolTip>
#include <QWidget>
#include <algorithm>

static const char* const key = "settings/batch_processing_threads";

SystemLoadWidget::SystemLoadWidget(QWidget* parent) : QWidget(parent), m_maxThreads(QThread::idealThreadCount()) {
  ui.setupUi(this);
  setupIcons();

  if (sizeof(void*) <= 4) {
    // Restricting num of processors for 32-bit due to
    // address space constraints.
    if (m_maxThreads > 2) {
      m_maxThreads = 2;
    }
  }
  const int numThreads = std::min<int>(m_maxThreads, QSettings().value(key, m_maxThreads).toInt());

  ui.slider->setRange(1, m_maxThreads);
  ui.slider->setValue(numThreads);

  connect(ui.slider, &QSlider::sliderPressed, this, &SystemLoadWidget::sliderPressed);
  connect(ui.slider, &QSlider::sliderMoved, this, &SystemLoadWidget::sliderMoved);
  connect(ui.slider, &QSlider::valueChanged, this, &SystemLoadWidget::valueChanged);
  connect(ui.minusBtn, &QToolButton::clicked, this, &SystemLoadWidget::decreaseLoad);
  connect(ui.plusBtn, &QToolButton::clicked, this, &SystemLoadWidget::increaseLoad);
}

void SystemLoadWidget::sliderPressed() {
  showHideToolTip(ui.slider->value());
}

void SystemLoadWidget::sliderMoved(int threads) {
  showHideToolTip(threads);
}

void SystemLoadWidget::valueChanged(int threads) {
  QSettings settings;
  if (threads == m_maxThreads) {
    settings.remove(key);
  } else {
    settings.setValue(key, threads);
  }
}

void SystemLoadWidget::decreaseLoad() {
  ui.slider->setValue(ui.slider->value() - 1);
  showHideToolTip(ui.slider->value());
}

void SystemLoadWidget::increaseLoad() {
  ui.slider->setValue(ui.slider->value() + 1);
  showHideToolTip(ui.slider->value());
}

void SystemLoadWidget::showHideToolTip(int threads) {
  // Show the tooltip immediately.
  const QPoint center(ui.slider->rect().center());
  QPoint tooltipPos(ui.slider->mapFromGlobal(QCursor::pos()));
  if ((tooltipPos.x() < 0) || (tooltipPos.x() >= ui.slider->width())) {
    tooltipPos.setX(center.x());
  }
  if ((tooltipPos.y() < 0) || (tooltipPos.y() >= ui.slider->height())) {
    tooltipPos.setY(center.y());
  }
  tooltipPos = ui.slider->mapToGlobal(tooltipPos);
  QToolTip::showText(tooltipPos, QString("%1/%2").arg(threads).arg(m_maxThreads), ui.slider);
}

void SystemLoadWidget::setupIcons() {
  ui.minusBtn->setIcon(IconProvider::getInstance().getIcon("minus"));
  ui.plusBtn->setIcon(IconProvider::getInstance().getIcon("plus"));
}
