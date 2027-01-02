// Copyright (C) 2020  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ZoneEditorBase.h"

#include <QImage>
#include <QKeyEvent>
#include <Qt>
#include <QtGui/QShortcut>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QStatusBar>
#include <list>
#include <memory>

#include "ImagePixmapUnion.h"
#include "ImagePresentation.h"
#include "ImageViewBase.h"
#include "Margins.h"
#include "Utils.h"
#include "ZoneCreationMode.h"
#include "ZoneModeListener.h"

class ZoneEditorBase::ZoneModeProvider {
 public:
  explicit ZoneModeProvider(const ZoneEditorBase& parent);

  ZoneModeProvider(const ZoneModeProvider&) = delete;
  ZoneModeProvider& operator=(const ZoneModeProvider&) = delete;
  ZoneModeProvider(ZoneModeProvider&&) = delete;
  ZoneModeProvider& operator=(ZoneModeProvider&&) = delete;

  ~ZoneModeProvider();

  void addListener(ZoneModeListener* listener);

  void removeAllListeners();

  void updateZoneMode();

 private:
  void notifyProviderStopped() const;

  std::list<ZoneModeListener*> m_listeners;
  const ZoneEditorBase* m_parent;
};

ZoneEditorBase::ZoneEditorBase(const QImage& image,
                               const ImagePixmapUnion& downscaledVersion,
                               const ImagePresentation& presentation,
                               const Margins& margins)
    : ImageViewBase(image, downscaledVersion, presentation, margins),
      m_context(*this, m_zones),
      m_zoneModeProvider(std::make_unique<ZoneModeProvider>(*this)) {
  m_shortcutPolygonal = std::make_unique<QShortcut>(Qt::Key_Z, this).release();
  m_shortcutPolygonal->setAutoRepeat(false);
  m_shortcutLasso = std::make_unique<QShortcut>(Qt::Key_X, this).release();
  m_shortcutLasso->setAutoRepeat(false);
  m_shortcutRectangular = std::make_unique<QShortcut>(Qt::Key_C, this).release();
  m_shortcutRectangular->setAutoRepeat(false);
  connect(m_shortcutPolygonal, &QShortcut::activated, [this]() {
    m_context.setZoneCreationMode(ZoneCreationMode::POLYGONAL);
    m_zoneModeProvider->updateZoneMode();
  });
  connect(m_shortcutLasso, &QShortcut::activated, [this]() {
    m_context.setZoneCreationMode(ZoneCreationMode::LASSO);
    m_zoneModeProvider->updateZoneMode();
  });
  connect(m_shortcutRectangular, &QShortcut::activated, [this]() {
    m_context.setZoneCreationMode(ZoneCreationMode::RECTANGULAR);
    m_zoneModeProvider->updateZoneMode();
  });
}

ZoneEditorBase::~ZoneEditorBase() = default;

void ZoneEditorBase::showEvent(QShowEvent* event) {
  ImageViewBase::showEvent(event);
  if (const auto* mainWindow = dynamic_cast<QMainWindow*>(window())) {
    if (auto* zoneModeListener = core::Utils::castOrFindChild<ZoneModeListener*>(mainWindow->statusBar())) {
      m_zoneModeProvider->addListener(zoneModeListener);
    }
  }
}

void ZoneEditorBase::hideEvent(QHideEvent* event) {
  m_zoneModeProvider->removeAllListeners();
  ImageViewBase::hideEvent(event);
}

ZoneEditorBase::ZoneModeProvider::ZoneModeProvider(const ZoneEditorBase& parent) : m_parent(&parent) {}

ZoneEditorBase::ZoneModeProvider::~ZoneModeProvider() {
  notifyProviderStopped();
}

void ZoneEditorBase::ZoneModeProvider::addListener(ZoneModeListener* listener) {
  listener->onZoneModeChanged(m_parent->context().getZoneCreationMode());
  m_listeners.push_back(listener);
}

void ZoneEditorBase::ZoneModeProvider::removeAllListeners() {
  notifyProviderStopped();
  m_listeners.clear();
}

void ZoneEditorBase::ZoneModeProvider::updateZoneMode() {
  const ZoneCreationMode mode = m_parent->context().getZoneCreationMode();
  for (ZoneModeListener* listener : m_listeners) {
    listener->onZoneModeChanged(mode);
  }
}

void ZoneEditorBase::ZoneModeProvider::notifyProviderStopped() const {
  for (ZoneModeListener* listener : m_listeners) {
    listener->onZoneModeProviderStopped();
  }
}
