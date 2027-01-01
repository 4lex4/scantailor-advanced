// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QPointF>
#include <functional>

#include "DraggableObject.h"

class DraggablePoint : public DraggableObject {
 public:
  using PositionCallback = std::function<QPointF()>;

  using MoveRequestCallback = std::function<void(const QPointF& mousePos, Qt::KeyboardModifiers mask)>;

  DraggablePoint();

  /**
   * Returns the hit area radius, with zero indicating the global
   * proximity threshold of InteractionState is to be used.
   */
  [[nodiscard]] double hitRadius() const { return m_hitAreaRadius; }

  void setHitRadius(double radius) { m_hitAreaRadius = radius; }

  [[nodiscard]] Proximity proximityThreshold(const InteractionState& interaction) const override;

  void setProximityPriority(int priority) { m_proximityPriority = priority; }

  [[nodiscard]] int proximityPriority() const override;

  Proximity proximity(const QPointF& mousePos) override;

  void dragInitiated(const QPointF& mousePos) override;

  void dragContinuation(const QPointF& mousePos, Qt::KeyboardModifiers mask) override;

  void setPositionCallback(const PositionCallback& callback) { m_positionCallback = callback; }

  void setMoveRequestCallback(const MoveRequestCallback& callback) { m_moveRequestCallback = callback; }

 protected:
  [[nodiscard]] virtual QPointF pointPosition() const { return m_positionCallback(); }

  virtual void pointMoveRequest(const QPointF& widgetPos, Qt::KeyboardModifiers mask) {
    m_moveRequestCallback(widgetPos, mask);
  }

 private:
  PositionCallback m_positionCallback;
  MoveRequestCallback m_moveRequestCallback;
  QPointF m_pointRelativeToMouse;
  double m_hitAreaRadius{0.0};
  int m_proximityPriority{1};
};
