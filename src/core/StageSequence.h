// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <memory>
#include <optional>
#include <vector>

#include "AbstractFilter.h"
#include "NonCopyable.h"
#include "filters/deskew/Filter.h"
#include "filters/fix_orientation/Filter.h"
#include "filters/output/Filter.h"
#include "filters/page_layout/Filter.h"
#include "filters/page_split/Filter.h"
#include "filters/select_content/Filter.h"

class PageId;
class ProjectPages;
class PageSelectionAccessor;
class AbstractRelinker;

class StageSequence : private NonCopyable {

 public:
  using FilterPtr = std::shared_ptr<AbstractFilter>;

  StageSequence(const std::shared_ptr<ProjectPages>& pages, const PageSelectionAccessor& pageSelectionAccessor);

  virtual ~StageSequence() = default;

  void performRelinking(const AbstractRelinker& relinker);

  [[nodiscard]] const std::vector<FilterPtr>& filters() const { return m_filters; }

  [[nodiscard]] size_t count() const { return m_filters.size(); }

  [[nodiscard]] const FilterPtr& filterAt(size_t idx) const { return m_filters[idx]; }

  [[nodiscard]] std::optional<std::size_t> findFilter(const FilterPtr& filter) const;

  [[nodiscard]] const std::shared_ptr<fix_orientation::Filter>& fixOrientationFilter() const {
    return m_fixOrientationFilter;
  }

  [[nodiscard]] const std::shared_ptr<page_split::Filter>& pageSplitFilter() const { return m_pageSplitFilter; }

  [[nodiscard]] const std::shared_ptr<deskew::Filter>& deskewFilter() const { return m_deskewFilter; }

  [[nodiscard]] const std::shared_ptr<select_content::Filter>& selectContentFilter() const {
    return m_selectContentFilter;
  }

  [[nodiscard]] const std::shared_ptr<page_layout::Filter>& pageLayoutFilter() const { return m_pageLayoutFilter; }

  [[nodiscard]] const std::shared_ptr<output::Filter>& outputFilter() const { return m_outputFilter; }

  [[nodiscard]] size_t fixOrientationFilterIdx() const { return m_fixOrientationFilterIdx; }

  [[nodiscard]] size_t pageSplitFilterIdx() const { return m_pageSplitFilterIdx; }

  [[nodiscard]] size_t deskewFilterIdx() const { return m_deskewFilterIdx; }

  [[nodiscard]] size_t selectContentFilterIdx() const { return m_selectContentFilterIdx; }

  [[nodiscard]] size_t pageLayoutFilterIdx() const { return m_pageLayoutFilterIdx; }

  [[nodiscard]] size_t outputFilterIdx() const { return m_outputFilterIdx; }

 private:
  static constexpr std::size_t kFixOrientationIdx{0};
  static constexpr std::size_t kPageSplitIdx{1};
  static constexpr std::size_t kDeskewIdx{2};
  static constexpr std::size_t kSelectContentIdx{3};
  static constexpr std::size_t kPageLayoutIdx{4};
  static constexpr std::size_t kOutputIdx{5};

  std::shared_ptr<fix_orientation::Filter> m_fixOrientationFilter;
  std::shared_ptr<page_split::Filter> m_pageSplitFilter;
  std::shared_ptr<deskew::Filter> m_deskewFilter;
  std::shared_ptr<select_content::Filter> m_selectContentFilter;
  std::shared_ptr<page_layout::Filter> m_pageLayoutFilter;
  std::shared_ptr<output::Filter> m_outputFilter;
  std::vector<FilterPtr> m_filters;
  size_t m_fixOrientationFilterIdx{kFixOrientationIdx};
  size_t m_pageSplitFilterIdx{kPageSplitIdx};
  size_t m_deskewFilterIdx{kDeskewIdx};
  size_t m_selectContentFilterIdx{kSelectContentIdx};
  size_t m_pageLayoutFilterIdx{kPageLayoutIdx};
  size_t m_outputFilterIdx{kOutputIdx};
};
