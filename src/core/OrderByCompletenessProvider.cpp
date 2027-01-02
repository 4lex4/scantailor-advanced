// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "OrderByCompletenessProvider.h"

#include "PageId.h"

bool OrderByCompletenessProvider::precedes(const PageId&, bool lhsIncomplete, const PageId&, bool rhsIncomplete) const {
  if (lhsIncomplete != rhsIncomplete) {
    // Incomplete pages go to the back.
    return rhsIncomplete;
  }
  return true;
}
