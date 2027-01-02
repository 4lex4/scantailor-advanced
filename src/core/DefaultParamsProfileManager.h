// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <foundation/NonCopyable.h>

#include <QtCore/QString>
#include <cstdint>
#include <list>
#include <memory>

class DefaultParams;

class DefaultParamsProfileManager : private NonCopyable {
 public:
  DefaultParamsProfileManager();

  explicit DefaultParamsProfileManager(QString path);

  enum class LoadStatus : std::uint8_t { SUCCESS, IO_ERROR, INCOMPATIBLE_VERSION_ERROR };

  [[nodiscard]] std::list<QString> getProfileList() const;

  std::unique_ptr<DefaultParams> readProfile(const QString& name, LoadStatus* status = nullptr) const;

  [[nodiscard]] bool writeProfile(const DefaultParams& params, const QString& name) const;

  [[nodiscard]] bool deleteProfile(const QString& name) const;

  [[nodiscard]] std::unique_ptr<DefaultParams> createDefaultProfile() const;

  [[nodiscard]] std::unique_ptr<DefaultParams> createSourceProfile() const;

 private:
  QString m_path;
};
