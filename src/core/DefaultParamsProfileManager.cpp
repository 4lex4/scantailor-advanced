// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "DefaultParamsProfileManager.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QStandardPaths>
#include <QTextStream>
#include <QtXml/QDomDocument>
#include <list>
#include <memory>
#include <utility>

#include "Application.h"
#include "AutoManualMode.h"
#include "DefaultParams.h"
#include "filters/output/ColorCommonOptions.h"
#include "filters/output/ColorParams.h"
#include "filters/page_layout/Alignment.h"
#include "filters/page_split/LayoutType.h"
#include "version.h"

using namespace page_split;
using namespace output;
using namespace page_layout;

DefaultParamsProfileManager::DefaultParamsProfileManager() {
  const auto* app = dynamic_cast<const Application*>(qApp);
  if (app && app->isPortableVersion()) {
    m_path = app->getPortableConfigPath() + "/profiles";
  } else {
    m_path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/profiles";
  }
}

DefaultParamsProfileManager::DefaultParamsProfileManager(QString path) : m_path(std::move(path)) {}

std::list<QString> DefaultParamsProfileManager::getProfileList() const {
  std::list<QString> profileList;

  const QDir dir(m_path);
  if (dir.exists()) {
    const QList<QFileInfo> fileInfoList = dir.entryInfoList();
    for (const QFileInfo& fileInfo : fileInfoList) {
      if (fileInfo.isFile() && ((fileInfo.suffix() == "stp") || (fileInfo.suffix() == "xml"))) {
        profileList.push_back(fileInfo.completeBaseName());
      }
    }
  }
  return profileList;
}

std::unique_ptr<DefaultParams> DefaultParamsProfileManager::readProfile(const QString& name, LoadStatus* status) const {
  const QDir dir(m_path);
  QFileInfo profile(dir.absoluteFilePath(name + ".stp"));
  if (!profile.exists()) {
    profile = QFileInfo(dir.absoluteFilePath(name + ".xml"));
    if (!profile.exists()) {
      if (status) {
        *status = LoadStatus::IO_ERROR;
      }
      return nullptr;
    }
  }

  QFile profileFile(profile.filePath());
  if (!profileFile.open(QIODevice::ReadOnly)) {
    if (status) {
      *status = LoadStatus::IO_ERROR;
    }
    return nullptr;
  }

  QDomDocument doc;
  if (!doc.setContent(&profileFile)) {
    if (status) {
      *status = LoadStatus::IO_ERROR;
    }
    return nullptr;
  }

  profileFile.close();

  const QDomElement profileElement(doc.documentElement());
  const QString version = profileElement.attribute("version");
  if (version.isNull() || (version.toInt() != PROJECT_VERSION)) {
    if (status) {
      *status = LoadStatus::INCOMPATIBLE_VERSION_ERROR;
    }
    return nullptr;
  }
  const QDomElement defaultParamsElement(profileElement.namedItem("default-params").toElement());

  if (status) {
    *status = LoadStatus::SUCCESS;
  }
  return std::make_unique<DefaultParams>(defaultParamsElement);
}

bool DefaultParamsProfileManager::writeProfile(const DefaultParams& params, const QString& name) const {
  QDomDocument doc;
  QDomElement rootElement(doc.createElement("profile"));
  doc.appendChild(rootElement);
  rootElement.setAttribute("version", PROJECT_VERSION);
  rootElement.appendChild(params.toXml(doc, "default-params"));

  const QDir dir(m_path);
  if (!dir.exists()) {
    dir.mkpath(".");
  }

  QFile file(dir.absoluteFilePath(name + ".stp"));
  if (file.open(QIODevice::WriteOnly)) {
    QTextStream textStream(&file);
    doc.save(textStream, 2);
    return true;
  }
  return false;
}

std::unique_ptr<DefaultParams> DefaultParamsProfileManager::createDefaultProfile() const {
  return std::make_unique<DefaultParams>();
}

std::unique_ptr<DefaultParams> DefaultParamsProfileManager::createSourceProfile() const {
  DefaultParams::DeskewParams deskewParams;
  deskewParams.setMode(AutoManualMode::MODE_MANUAL);

  DefaultParams::PageSplitParams pageSplitParams;
  pageSplitParams.setLayoutType(LayoutType::SINGLE_PAGE_UNCUT);

  DefaultParams::SelectContentParams selectContentParams;
  selectContentParams.setContentDetectEnabled(false);

  DefaultParams::PageLayoutParams pageLayoutParams;
  pageLayoutParams.setHardMargins(Margins(0, 0, 0, 0));

  Alignment alignment;
  alignment.setNull(true);
  pageLayoutParams.setAlignment(alignment);

  DefaultParams::OutputParams outputParams;

  ColorParams colorParams;
  colorParams.setColorMode(ColorMode::COLOR_GRAYSCALE);

  ColorCommonOptions colorCommonOptions;
  colorCommonOptions.setFillMargins(false);
  colorParams.setColorCommonOptions(colorCommonOptions);

  outputParams.setColorParams(colorParams);
  return std::make_unique<DefaultParams>(DefaultParams::FixOrientationParams(), deskewParams, pageSplitParams,
                                         selectContentParams, pageLayoutParams, outputParams);
}

bool DefaultParamsProfileManager::deleteProfile(const QString& name) const {
  const QDir dir(m_path);
  QFileInfo profile(dir.absoluteFilePath(name + ".stp"));
  if (!profile.exists()) {
    profile = QFileInfo(dir.absoluteFilePath(name + ".xml"));
    if (!profile.exists()) {
      return false;
    }
  }

  QFile profileFile(profile.filePath());
  return profileFile.remove();
}
