// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "SmartFilenameOrdering.h"

#include <QChar>
#include <QFileInfo>

namespace {
constexpr unsigned long kDecimalBase{ 10 };
}  // namespace

bool SmartFilenameOrdering::operator()(const QFileInfo& lhs, const QFileInfo& rhs) const {
  // First compare directories.
  if (const int comp = lhs.absolutePath().compare(rhs.absolutePath())) {
    return comp < 0;
  }

  const QString lhsFname(lhs.fileName());
  const QString rhsFname(rhs.fileName());
  const QChar* lhsPtr = lhsFname.constData();
  const QChar* rhsPtr = rhsFname.constData();
  while (!lhsPtr->isNull() && !rhsPtr->isNull()) {
    const bool lhsIsDigit = lhsPtr->isDigit();
    const bool rhsIsDigit = rhsPtr->isDigit();
    if (lhsIsDigit != rhsIsDigit) {
      // Digits have priority over non-digits.
      return lhsIsDigit;
    }

    if (lhsIsDigit && rhsIsDigit) {
      unsigned long lhsNumber = 0;
      while (lhsPtr->isDigit()) {
        lhsNumber = lhsNumber * kDecimalBase + lhsPtr->digitValue();
        ++lhsPtr;
        // Note: isDigit() implies !isNull()
      }

      unsigned long rhsNumber = 0;
      while (rhsPtr->isDigit()) {
        rhsNumber = rhsNumber * kDecimalBase + rhsPtr->digitValue();
        ++rhsPtr;
        // Note: isDigit() implies !isNull()
      }

      if (lhsNumber != rhsNumber) {
        return lhsNumber < rhsNumber;
      } else {
        continue;
      }
    }

    if (lhsPtr->isNull() != rhsPtr->isNull()) {
      return *lhsPtr < *rhsPtr;
    }

    ++lhsPtr;
    ++rhsPtr;
  }

  if (!lhsPtr->isNull() || !rhsPtr->isNull()) {
    return lhsPtr->isNull();
  }

  // OK, the smart comparison indicates the file names are equal.
  // However, if they aren't symbol-to-symbol equal, we can't treat
  // them as equal, so let's do a usual comparision now.
  return lhsFname < rhsFname;
}  // ()
