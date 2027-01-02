// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <list>
#include <set>

#include "BackgroundTask.h"
#include "NonCopyable.h"
#include "PageId.h"
#include "PageInfo.h"

class ProcessingTaskQueue : private NonCopyable {

 public:
  ProcessingTaskQueue();

  void addProcessingTask(const PageInfo& pageInfo, const BackgroundTaskPtr& task);

  /**
   * The first task among those that haven't been already taken for processing
   * is marked as taken and returned.  A null task will be returned if there
   * are no such tasks.
   */
  BackgroundTaskPtr takeForProcessing();

  void processingFinished(const BackgroundTaskPtr& task);

  /**
   * \brief Returns the page to be visually selected.
   *
   * To be called after takeForProcessing() / processingFinished().
   * It may return a null PageInfo, meaning not to change whatever
   * selection we currently have.
   */
  [[nodiscard]] PageInfo selectedPage() const;

  [[nodiscard]] bool allProcessed() const;

  void cancelAndRemove(const std::set<PageId>& pages);

  void cancelAndClear();

 private:
  struct Entry {
    PageInfo pageInfo;
    BackgroundTaskPtr task;
    bool takenForProcessing{ false };
  };

  std::list<Entry> m_queue;
  PageInfo m_selectedPage;
  PageInfo m_pageToSelectWhenDone;
};
