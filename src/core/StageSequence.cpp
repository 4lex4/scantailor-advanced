// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "StageSequence.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>

#include "ProjectPages.h"
#include "filters/deskew/Filter.h"
#include "filters/fix_orientation/Filter.h"
#include "filters/output/Filter.h"
#include "filters/page_layout/Filter.h"
#include "filters/page_split/Filter.h"
#include "filters/select_content/Filter.h"

StageSequence::StageSequence(const std::shared_ptr<ProjectPages>& pages,
                             const PageSelectionAccessor& pageSelectionAccessor)
    : m_fixOrientationFilter(std::make_shared<fix_orientation::Filter>(pageSelectionAccessor)),
      m_pageSplitFilter(std::make_shared<page_split::Filter>(pages, pageSelectionAccessor)),
      m_deskewFilter(std::make_shared<deskew::Filter>(pageSelectionAccessor)),
      m_selectContentFilter(std::make_shared<select_content::Filter>(pageSelectionAccessor)),
      m_pageLayoutFilter(std::make_shared<page_layout::Filter>(pages, pageSelectionAccessor)),
      m_outputFilter(std::make_shared<output::Filter>(pageSelectionAccessor)),
      m_filters{m_fixOrientationFilter, m_pageSplitFilter,  m_deskewFilter,
                m_selectContentFilter,  m_pageLayoutFilter, m_outputFilter} {}

void StageSequence::performRelinking(const AbstractRelinker& relinker) {
  for (const FilterPtr& filter : m_filters) {
    filter->performRelinking(relinker);
  }
}

std::optional<std::size_t> StageSequence::findFilter(const FilterPtr& filter) const {
  const auto it = std::ranges::find(m_filters, filter);

  if (it == m_filters.end()) {
    return std::nullopt;
  }

  return static_cast<std::size_t>(std::distance(m_filters.begin(), it));
}
