// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ProcessingIndicationWidget.h"

#include <ColorInterpolation.h>

#include <QPaintEvent>
#include <QPainter>
#include <QTimerEvent>
#include <QWidget>

#include "ColorSchemeManager.h"

using namespace imageproc;

namespace {
constexpr double kDistinctionIncrease{1.0 / 5.0};
constexpr double kDistinctionDecrease{-1.0 / 3.0};
constexpr int kAnimationBubbleCount{10};
constexpr int kHeadDarkerFactor{200};
constexpr int kTailDarkerFactor{130};
constexpr int kFadeAlpha{127};
constexpr int kAnimationIntervalMs{180};
constexpr int kAnimationBoxSize{80};
}  // namespace

ProcessingIndicationWidget::ProcessingIndicationWidget(QWidget* parent)
    : QWidget(parent), m_animation(kAnimationBubbleCount), m_distinctionDelta(kDistinctionIncrease) {
  m_headColor = ColorSchemeManager::instance().getColorParam(
      "ProcessingIndicationHead", palette().color(QPalette::Window).darker(kHeadDarkerFactor));
  m_tailColor = ColorSchemeManager::instance().getColorParam(
      "ProcessingIndicationTail", palette().color(QPalette::Window).darker(kTailDarkerFactor));
}

void ProcessingIndicationWidget::resetAnimation() {
  m_distinction = 1.0;
  m_distinctionDelta = kDistinctionIncrease;
}

void ProcessingIndicationWidget::processingRestartedEffect() {
  m_distinction = 1.0;
  m_distinctionDelta = kDistinctionDecrease;
}

void ProcessingIndicationWidget::paintEvent(QPaintEvent* event) {
  const QRect animationRect(this->animationRect());
  if (!event->rect().contains(animationRect)) {
    update(animationRect);
    return;
  }

  const QColor headColor(colorInterpolation(m_tailColor, m_headColor, m_distinction));

  m_distinction += m_distinctionDelta;
  if (m_distinction > 1.0) {
    m_distinction = 1.0;
  } else if (m_distinction <= 0.0) {
    m_distinction = 0.0;
    m_distinctionDelta = kDistinctionIncrease;
  }

  QPainter painter(this);

  QColor fadeColor
      = ColorSchemeManager::instance().getColorParam("ProcessingIndicationFade", palette().window().color());
  fadeColor.setAlpha(kFadeAlpha);
  painter.fillRect(rect(), fadeColor);

  m_animation.nextFrame(headColor, m_tailColor, &painter, animationRect);

  if (m_timerId == 0) {
    m_timerId = startTimer(kAnimationIntervalMs);
  }
}

void ProcessingIndicationWidget::timerEvent(QTimerEvent* event) {
  killTimer(event->timerId());
  m_timerId = 0;
  update(animationRect());
}

QRect ProcessingIndicationWidget::animationRect() const {
  QRect r(0, 0, kAnimationBoxSize, kAnimationBoxSize);
  r.moveCenter(rect().center());
  r &= rect();
  return r;
}
