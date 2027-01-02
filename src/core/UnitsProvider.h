// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <foundation/NonCopyable.h>

#include <list>
#include <memory>

#include "UnitsListener.h"

class Dpi;

class UnitsProvider : private NonCopyable {
 private:
  UnitsProvider();

 public:
  static UnitsProvider& getInstance();

  [[nodiscard]] Units getUnits() const { return m_units; }

  void setUnits(Units units);

  void addListener(UnitsListener* listener);

  void removeListener(UnitsListener* listener);

  void convertFrom(double& horizontalValue, double& verticalValue, Units fromUnits, const Dpi& dpi) const;

  void convertTo(double& horizontalValue, double& verticalValue, Units toUnits, const Dpi& dpi) const;

 protected:
  void unitsChanged();

 private:
  std::list<UnitsListener*> m_unitsListeners;
  Units m_units;
};
