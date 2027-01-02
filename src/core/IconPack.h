// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QIcon>
#include <memory>

class QString;

class IconPack {
 public:
  virtual ~IconPack() = default;

  [[nodiscard]] virtual QIcon getIcon(const QString& iconKey) const = 0;

  virtual void mergeWith(std::unique_ptr<IconPack> pack) = 0;
};
