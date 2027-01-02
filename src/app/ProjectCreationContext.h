// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <Qt>
#include <vector>

#include "ImageFileInfo.h"
#include "NonCopyable.h"

class ProjectFilesDialog;
class FixDpiDialog;
class QWidget;

class ProjectCreationContext : public QObject, private NonCopyable {
  Q_OBJECT

 public:
  explicit ProjectCreationContext(QWidget* parent);

  ~ProjectCreationContext() override;

  ProjectCreationContext(const ProjectCreationContext&) = delete;
  ProjectCreationContext& operator=(const ProjectCreationContext&) = delete;
  ProjectCreationContext(ProjectCreationContext&&) = delete;
  ProjectCreationContext& operator=(ProjectCreationContext&&) = delete;

  [[nodiscard]] const std::vector<ImageFileInfo>& files() const { return m_files; }

  [[nodiscard]] const QString& outDir() const { return m_outDir; }

  [[nodiscard]] Qt::LayoutDirection layoutDirection() const { return m_layoutDirection; }

 signals:

  void done(ProjectCreationContext* context);

 private slots:

  void projectFilesSubmitted();

  void projectFilesDialogDestroyed();

  void fixedDpiSubmitted();

  void fixDpiDialogDestroyed();

 private:
  void showProjectFilesDialog();

  void showFixDpiDialog();

  QPointer<ProjectFilesDialog> m_projectFilesDialog;
  QPointer<FixDpiDialog> m_fixDpiDialog;
  QString m_outDir;
  std::vector<ImageFileInfo> m_files;
  Qt::LayoutDirection m_layoutDirection{ Qt::LeftToRight };
  QWidget* m_parent;
};
