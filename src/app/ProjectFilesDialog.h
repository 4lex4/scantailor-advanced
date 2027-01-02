// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QDialog>
#include <QSet>
#include <QString>
#include <memory>
#include <vector>

#include "ImageFileInfo.h"
#include "ui_ProjectFilesDialog.h"

// NOLINTNEXTLINE(misc-multiple-inheritance)
class ProjectFilesDialog : public QDialog, private Ui::ProjectFilesDialog {
  Q_OBJECT
 public:
  explicit ProjectFilesDialog(QWidget* parent = nullptr);

  ~ProjectFilesDialog() override;

  [[nodiscard]] QString inputDirectory() const;

  [[nodiscard]] QString outputDirectory() const;

  [[nodiscard]] std::vector<ImageFileInfo> inProjectFiles() const;

  [[nodiscard]] bool isRtlLayout() const;

  [[nodiscard]] bool isDpiFixingForced() const;

 protected:
  void timerEvent(QTimerEvent* event) override;

 private slots:

  static QString sanitizePath(const QString& path);

  void inpDirBrowse();

  void outDirBrowse();

  void inpDirEdited(const QString& text);

  void outDirEdited(const QString& text);

  void addToProject();

  void removeFromProject();

  void onOK();

 private:
  class Item;
  class FileList;
  class SortedFileList;
  class ItemVisualOrdering;

  void setInputDir(const QString& dir, bool autoAddFiles = true);

  void setOutputDir(const QString& dir);

  void startLoadingMetadata();

  void finishLoadingMetadata();

  void setupIcons();

  QSet<QString> m_supportedExtensions;
  std::unique_ptr<FileList> m_offProjectFiles;
  std::unique_ptr<SortedFileList> m_offProjectFilesSorted;
  std::unique_ptr<FileList> m_inProjectFiles;
  std::unique_ptr<SortedFileList> m_inProjectFilesSorted;
  int m_loadTimerId{ 0 };
  bool m_metadataLoadFailed{ false };
  bool m_autoOutDir{ true };
};
