// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QWidget>
#include <Qt>
#include <memory>

class QString;
namespace Ui {
class ErrorWidget;
}

class ErrorWidget : public QWidget {
  Q_OBJECT
 public:
  explicit ErrorWidget(const QString& text, Qt::TextFormat fmt = Qt::AutoText);

  ~ErrorWidget() override;

 private slots:

  /**
   * \see QLabel::linkActivated()
   */
  virtual void linkActivated([[maybe_unused]] const QString& link) {}

 private:
  std::unique_ptr<Ui::ErrorWidget> ui;
};
