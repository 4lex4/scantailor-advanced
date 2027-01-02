// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QMutex>
#include <cstdint>
#include <memory>
#include <set>
#include <unordered_map>

#include "ImageId.h"
#include "LayoutType.h"
#include "NonCopyable.h"
#include "PageId.h"
#include "PageLayout.h"
#include "Params.h"

class AbstractRelinker;

namespace page_split {
class Settings : private NonCopyable {
 private:
  class BaseRecord {
    // Member-wise copying is OK.
    friend class Settings;
    friend class Record;

   public:
    BaseRecord();

    [[nodiscard]] const LayoutType* layoutType() const;

    [[nodiscard]] const Params* params() const;

    /**
     * \brief A record is considered null of it doesn't carry any
     *        information.
     */
    [[nodiscard]] bool isNull() const;

   protected:
    void setParams(const Params& params);

    void setLayoutType(LayoutType layoutType);

    void clearParams();

    void clearLayoutType();

    /**
     * \brief Checks if a particular layout type conflicts with PageLayout
     *        that is part of Params.
     */
    [[nodiscard]] bool hasLayoutTypeConflict(LayoutType layoutType) const;

   private:
    Params m_params;
    LayoutType m_layoutType{LayoutType::AUTO_LAYOUT_TYPE};
    bool m_paramsValid{false};
    bool m_layoutTypeValid{false};
  };


 public:
  class UpdateAction;

  class Record : public BaseRecord {
    // Member-wise copying is OK.
   public:
    explicit Record(LayoutType defaultLayoutType);

    Record(const BaseRecord& baseRecord, LayoutType defaultLayoutType);

    [[nodiscard]] LayoutType combinedLayoutType() const;

    void update(const UpdateAction& action);

    [[nodiscard]] bool hasLayoutTypeConflict() const;

    [[nodiscard]] const BaseRecord& asBaseRecord() const { return *this; }

   private:
    LayoutType m_defaultLayoutType;
  };


  class UpdateAction {
    friend class Settings::Record;

   public:
    UpdateAction();

    void setLayoutType(LayoutType layoutType);

    void clearLayoutType();

    void setParams(const Params& params);

    void clearParams();

   private:
    enum class Action : std::uint8_t { DONT_TOUCH, SET, CLEAR };

    Params m_params;
    LayoutType m_layoutType{LayoutType::AUTO_LAYOUT_TYPE};
    Action m_paramsAction{Action::DONT_TOUCH};
    Action m_layoutTypeAction{Action::DONT_TOUCH};
  };


  Settings() = default;

  virtual ~Settings();

  /**
   * \brief Reset all settings to their initial state.
   */
  void clear();

  void performRelinking(const AbstractRelinker& relinker);

  LayoutType defaultLayoutType() const;

  /**
   * Sets layout type for all pages, removing other page
   * parameters where they conflict with the new layout type.
   */
  void setLayoutTypeForAllPages(LayoutType layoutType);

  /**
   * Sets layout type for specified pages, removing other page
   * parameters where they conflict with the new layout type.
   */
  void setLayoutTypeFor(LayoutType layoutType, const std::set<PageId>& pages);

  /**
   * \brief Returns all data related to a page as a single object.
   */
  Record getPageRecord(const ImageId& imageId) const;

  /**
   * \brief Performs the requested update on the page.
   *
   * If the update would lead to a conflict between the layout
   * type and page parameters, the page parameters will be
   * cleared.
   */
  void updatePage(const ImageId& imageId, const UpdateAction& action);

  /**
   * \brief Performs a conditional update on the page.
   *
   * If the update would lead to a conflict between the layout
   * type and page parameters, the update won't take place.
   * Whether the update took place or not, the current page record
   * (updated or not) will be returned.
   */
  Record conditionalUpdate(const ImageId& imageId, const UpdateAction& action, bool* conflict = nullptr);

 private:
  using PerPageRecords = std::unordered_map<ImageId, BaseRecord>;

  Record getPageRecordLocked(const ImageId& imageId) const;

  void updatePageLocked(const ImageId& imageId, const UpdateAction& action);

  void updatePageLocked(PerPageRecords::iterator it, const UpdateAction& action);

  mutable QMutex m_mutex;
  PerPageRecords m_perPageRecords;
  LayoutType m_defaultLayoutType{ LayoutType::AUTO_LAYOUT_TYPE };
};
}  // namespace page_split
