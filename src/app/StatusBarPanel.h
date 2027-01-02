// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <core/ZoneModeListener.h>

#include <QtCore/QMutex>
#include <QtWidgets/QWidget>

#include "Dpi.h"
#include "ImageViewInfoListener.h"
#include "ImageViewInfoProvider.h"
#include "UnitsListener.h"
#include "ui_StatusBarPanel.h"

class PageId;

// NOLINTNEXTLINE(misc-multiple-inheritance)
class StatusBarPanel : public QWidget, public UnitsListener, public ImageViewInfoListener, public ZoneModeListener {
  Q_OBJECT
 public:
  StatusBarPanel();

  ~StatusBarPanel() override = default;

 public:
  void onMousePosChanged(const QPointF& mousePos) override;

  void onPhysSizeChanged(const QSizeF& physSize) override;

  void onDpiChanged(const Dpi& dpi) override;

  void onImageViewInfoProviderStopped() override;

  void updatePage(int pageNumber, size_t pageCount, const PageId& pageId);

  void clear();

  void onUnitsChanged(Units) override;

  void onZoneModeChanged(ZoneCreationMode mode) override;

  void onZoneModeProviderStopped() override;

 private:
  void mousePosChanged();

  void physSizeChanged();

  Ui::StatusBarPanel ui{};
  QPointF m_mousePos;
  QSizeF m_physSize;
  Dpi m_dpi;
};
