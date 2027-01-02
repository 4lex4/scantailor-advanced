// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "OrderBySplitTypeProvider.h"

#include <cassert>
#include <cstdint>
#include <memory>
#include <utility>

#include "LayoutType.h"
#include "PageId.h"
#include "Params.h"
#include "Settings.h"

namespace page_split {
namespace {
constexpr std::uint8_t kAutoLayoutOrderWeight{100};
}  // namespace

OrderBySplitTypeProvider::OrderBySplitTypeProvider(std::shared_ptr<Settings> settings)
    : m_settings(std::move(settings)) {}

bool OrderBySplitTypeProvider::precedes(const PageId& lhsPage,
                                        const bool lhsIncomplete,
                                        const PageId& rhsPage,
                                        const bool rhsIncomplete) const {
  if (lhsIncomplete != rhsIncomplete) {
    // Pages with question mark go to the bottom.
    return rhsIncomplete;
  } else if (lhsIncomplete) {
    assert(rhsIncomplete);
    // Two pages with question marks are ordered naturally.
    return lhsPage < rhsPage;
  }

  assert(!lhsIncomplete);
  assert(!rhsIncomplete);

  const Settings::Record lhsRecord(m_settings->getPageRecord(lhsPage.imageId()));
  const Settings::Record rhsRecord(m_settings->getPageRecord(rhsPage.imageId()));

  const Params* lhsParams = lhsRecord.params();
  const Params* rhsParams = rhsRecord.params();

  auto lhsLayoutType = std::to_underlying(lhsRecord.combinedLayoutType());
  if (lhsParams) {
    lhsLayoutType = std::to_underlying(lhsParams->pageLayout().toLayoutType());
  }
  if (lhsLayoutType == std::to_underlying(LayoutType::AUTO_LAYOUT_TYPE)) {
    lhsLayoutType = kAutoLayoutOrderWeight;  // To force it below pages with known layout.
  }

  auto rhsLayoutType = std::to_underlying(rhsRecord.combinedLayoutType());
  if (rhsParams) {
    rhsLayoutType = std::to_underlying(rhsParams->pageLayout().toLayoutType());
  }
  if (rhsLayoutType == std::to_underlying(LayoutType::AUTO_LAYOUT_TYPE)) {
    rhsLayoutType = kAutoLayoutOrderWeight;  // To force it below pages with known layout.
  }

  if (lhsLayoutType == rhsLayoutType) {
    return lhsPage < rhsPage;
  } else {
    return lhsLayoutType < rhsLayoutType;
  }
}  // OrderBySplitTypeProvider::precedes
}  // namespace page_split
