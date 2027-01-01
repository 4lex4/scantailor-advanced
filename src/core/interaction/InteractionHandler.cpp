// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "InteractionHandler.h"

#include <QEvent>
#include <QKeyEvent>
#include <QPainter>
#include <cassert>
#include <memory>

#include "InteractionState.h"
#include "NonCopyable.h"

namespace {
class ScopedClearAcceptance : private NonCopyable {
 public:
  explicit ScopedClearAcceptance(QEvent* event);

  ScopedClearAcceptance(const ScopedClearAcceptance&) = delete;
  ScopedClearAcceptance& operator=(const ScopedClearAcceptance&) = delete;
  ScopedClearAcceptance(ScopedClearAcceptance&&) = delete;
  ScopedClearAcceptance& operator=(ScopedClearAcceptance&&) = delete;

  ~ScopedClearAcceptance();

 private:
  QEvent* m_event;
  bool m_wasAccepted;
};


ScopedClearAcceptance::ScopedClearAcceptance(QEvent* event) : m_event(event), m_wasAccepted(event->isAccepted()) {
  m_event->setAccepted(false);
}

ScopedClearAcceptance::~ScopedClearAcceptance() {
  if (m_wasAccepted) {
    m_event->setAccepted(true);
  }
}

template <typename HandlerList, typename Func>
// NOLINTNEXTLINE(misc-no-recursion)
void dispatchToHandlers(const std::shared_ptr<HandlerList>& handlers, const Func& func) {
  auto it = handlers->begin();
  const auto end = handlers->end();
  while (it != end) {
    auto& handler = *it++;
    func(handler);
  }
}
}  // anonymous namespace

InteractionHandler::InteractionHandler()
    : m_preceeders(std::make_shared<HandlerList>()), m_followers(std::make_shared<HandlerList>()) {}

InteractionHandler::~InteractionHandler() {
  if (m_preceeders) {
    m_preceeders->clear_and_dispose(std::default_delete<InteractionHandler>{});
  }

  if (m_followers) {
    m_followers->clear_and_dispose(std::default_delete<InteractionHandler>{});
  }
}

// NOLINTBEGIN(misc-no-recursion)
void InteractionHandler::paint(QPainter& painter, const InteractionState& interaction) {
  // Keep them alive in case this object gets destroyed.
  const std::shared_ptr<HandlerList> preceeders(m_preceeders);
  const std::shared_ptr<HandlerList> followers(m_followers);

  dispatchToHandlers(preceeders, [&](InteractionHandler& handler) { handler.paint(painter, interaction); });
  painter.save();
  onPaint(painter, interaction);
  painter.restore();
  dispatchToHandlers(followers, [&](InteractionHandler& handler) { handler.paint(painter, interaction); });
}

void InteractionHandler::proximityUpdate(const QPointF& screenMousePos, InteractionState& interaction) {
  // Keep them alive in case this object gets destroyed.
  const std::shared_ptr<HandlerList> preceeders(m_preceeders);
  const std::shared_ptr<HandlerList> followers(m_followers);

  dispatchToHandlers(preceeders,
                     [&](InteractionHandler& handler) { handler.proximityUpdate(screenMousePos, interaction); });
  onProximityUpdate(screenMousePos, interaction);
  assert(!interaction.captured() && "onProximityUpdate() must not capture interaction");
  dispatchToHandlers(followers,
                     [&](InteractionHandler& handler) { handler.proximityUpdate(screenMousePos, interaction); });
}

void InteractionHandler::keyPressEvent(QKeyEvent* event, InteractionState& interaction) {
  if (event->isAccepted()) {
    return;
  }

  // Keep them alive in case this object gets destroyed.
  const std::shared_ptr<HandlerList> preceeders(m_preceeders);
  const std::shared_ptr<HandlerList> followers(m_followers);

  dispatchToHandlers(preceeders, [&](InteractionHandler& handler) { handler.keyPressEvent(event, interaction); });
  if (event->isAccepted()) {
    return;
  }
  onKeyPressEvent(event, interaction);
  const ScopedClearAcceptance guard(event);
  dispatchToHandlers(followers, [&](InteractionHandler& handler) { handler.keyPressEvent(event, interaction); });
}

void InteractionHandler::keyReleaseEvent(QKeyEvent* event, InteractionState& interaction) {
  if (event->isAccepted()) {
    return;
  }
  // Keep them alive in case this object gets destroyed.
  const std::shared_ptr<HandlerList> preceeders(m_preceeders);
  const std::shared_ptr<HandlerList> followers(m_followers);

  dispatchToHandlers(preceeders, [&](InteractionHandler& handler) { handler.keyReleaseEvent(event, interaction); });
  if (event->isAccepted()) {
    return;
  }
  onKeyReleaseEvent(event, interaction);
  const ScopedClearAcceptance guard(event);
  dispatchToHandlers(followers, [&](InteractionHandler& handler) { handler.keyReleaseEvent(event, interaction); });
}

void InteractionHandler::mousePressEvent(QMouseEvent* event, InteractionState& interaction) {
  if (event->isAccepted()) {
    return;
  }

  // Keep them alive in case this object gets destroyed.
  const std::shared_ptr<HandlerList> preceeders(m_preceeders);
  const std::shared_ptr<HandlerList> followers(m_followers);

  dispatchToHandlers(preceeders, [&](InteractionHandler& handler) { handler.mousePressEvent(event, interaction); });
  if (event->isAccepted()) {
    return;
  }
  onMousePressEvent(event, interaction);
  const ScopedClearAcceptance guard(event);
  dispatchToHandlers(followers, [&](InteractionHandler& handler) { handler.mousePressEvent(event, interaction); });
}

void InteractionHandler::mouseReleaseEvent(QMouseEvent* event, InteractionState& interaction) {
  if (event->isAccepted()) {
    return;
  }
  // Keep them alive in case this object gets destroyed.
  const std::shared_ptr<HandlerList> preceeders(m_preceeders);
  const std::shared_ptr<HandlerList> followers(m_followers);

  dispatchToHandlers(preceeders, [&](InteractionHandler& handler) { handler.mouseReleaseEvent(event, interaction); });
  if (event->isAccepted()) {
    return;
  }
  onMouseReleaseEvent(event, interaction);
  const ScopedClearAcceptance guard(event);
  dispatchToHandlers(followers, [&](InteractionHandler& handler) { handler.mouseReleaseEvent(event, interaction); });
}

void InteractionHandler::mouseDoubleClickEvent(QMouseEvent* event, InteractionState& interaction) {
  if (event->isAccepted()) {
    return;
  }
  // Keep them alive in case this object gets destroyed.
  const std::shared_ptr<HandlerList> preceeders(m_preceeders);
  const std::shared_ptr<HandlerList> followers(m_followers);

  dispatchToHandlers(preceeders,
                     [&](InteractionHandler& handler) { handler.mouseDoubleClickEvent(event, interaction); });
  if (event->isAccepted()) {
    return;
  }
  onMouseDoubleClickEvent(event, interaction);
  const ScopedClearAcceptance guard(event);
  dispatchToHandlers(followers,
                     [&](InteractionHandler& handler) { handler.mouseDoubleClickEvent(event, interaction); });
}

void InteractionHandler::mouseMoveEvent(QMouseEvent* event, InteractionState& interaction) {
  if (event->isAccepted()) {
    return;
  }

  // Keep them alive in case this object gets destroyed.
  const std::shared_ptr<HandlerList> preceeders(m_preceeders);
  const std::shared_ptr<HandlerList> followers(m_followers);

  dispatchToHandlers(preceeders, [&](InteractionHandler& handler) { handler.mouseMoveEvent(event, interaction); });
  if (event->isAccepted()) {
    return;
  }
  onMouseMoveEvent(event, interaction);
  const ScopedClearAcceptance guard(event);
  dispatchToHandlers(followers, [&](InteractionHandler& handler) { handler.mouseMoveEvent(event, interaction); });
}

void InteractionHandler::wheelEvent(QWheelEvent* event, InteractionState& interaction) {
  if (event->isAccepted()) {
    return;
  }

  // Keep them alive in case this object gets destroyed.
  const std::shared_ptr<HandlerList> preceeders(m_preceeders);
  const std::shared_ptr<HandlerList> followers(m_followers);

  dispatchToHandlers(preceeders, [&](InteractionHandler& handler) { handler.wheelEvent(event, interaction); });
  if (event->isAccepted()) {
    return;
  }
  onWheelEvent(event, interaction);
  const ScopedClearAcceptance guard(event);
  dispatchToHandlers(followers, [&](InteractionHandler& handler) { handler.wheelEvent(event, interaction); });
}

void InteractionHandler::contextMenuEvent(QContextMenuEvent* event, InteractionState& interaction) {
  if (event->isAccepted()) {
    return;
  }
  // Keep them alive in case this object gets destroyed.
  const std::shared_ptr<HandlerList> preceeders(m_preceeders);
  const std::shared_ptr<HandlerList> followers(m_followers);

  dispatchToHandlers(preceeders, [&](InteractionHandler& handler) { handler.contextMenuEvent(event, interaction); });
  if (event->isAccepted()) {
    return;
  }
  onContextMenuEvent(event, interaction);
  const ScopedClearAcceptance guard(event);
  dispatchToHandlers(followers, [&](InteractionHandler& handler) { handler.contextMenuEvent(event, interaction); });
}
// NOLINTEND(misc-no-recursion)

void InteractionHandler::makePeerPreceeder(InteractionHandler& handler) {
  handler.unlink();
  HandlerList::node_algorithms::link_before(this, &handler);
}

void InteractionHandler::makePeerFollower(InteractionHandler& handler) {
  handler.unlink();
  HandlerList::node_algorithms::link_after(this, &handler);
}

void InteractionHandler::makeFirstPreceeder(InteractionHandler& handler) {
  handler.unlink();
  m_preceeders->push_front(handler);
}

void InteractionHandler::makeLastPreceeder(InteractionHandler& handler) {
  handler.unlink();
  m_preceeders->push_back(handler);
}

void InteractionHandler::makeFirstFollower(InteractionHandler& handler) {
  handler.unlink();
  m_followers->push_front(handler);
}

void InteractionHandler::makeLastFollower(InteractionHandler& handler) {
  handler.unlink();
  m_followers->push_back(handler);
}

bool InteractionHandler::defaultInteractionPermitter(const InteractionState& interaction) {
  return !interaction.captured();
}
