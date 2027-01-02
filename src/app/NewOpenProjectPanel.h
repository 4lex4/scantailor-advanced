// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QWidget>
#include <memory>

#include "ui_NewOpenProjectPanel.h"

class QString;

// NOLINTNEXTLINE(misc-multiple-inheritance)
class NewOpenProjectPanel : public QWidget, private Ui::NewOpenProjectPanel {
  Q_OBJECT
 public:
  explicit NewOpenProjectPanel(QWidget* parent = nullptr);

 signals:

  void newProject();

  void openProject();

  void openRecentProject(const QString& projectFile);

 protected:
  void paintEvent(QPaintEvent*) override;

 private:
  void addRecentProject(const QString& filePath);
};
