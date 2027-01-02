// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ErrorWidget.h"

#include <QApplication>
#include <QIcon>
#include <QLabel>
#include <QStyle>
#include <Qt>
#include <memory>

#include "ui_ErrorWidget.h"

namespace {
constexpr int kWarningIconSize{ 48 };
}  // namespace

ErrorWidget::ErrorWidget(const QString& text, Qt::TextFormat fmt) : ui(std::make_unique<Ui::ErrorWidget>()) {
  ui->setupUi(this);
  ui->textLabel->setTextFormat(fmt);
  ui->textLabel->setText(text);
  const QIcon icon(QApplication::style()->standardIcon(QStyle::SP_MessageBoxWarning));
  ui->imageLabel->setPixmap(icon.pixmap(kWarningIconSize, kWarningIconSize));

  connect(ui->textLabel, &QLabel::linkActivated, this, &ErrorWidget::linkActivated);
}

ErrorWidget::~ErrorWidget() = default;