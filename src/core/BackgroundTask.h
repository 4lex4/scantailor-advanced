// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QAtomicInt>
#include <cstdint>
#include <exception>
#include <memory>

#include "AbstractCommand.h"
#include "FilterResult.h"
#include "TaskStatus.h"

class BackgroundTask : public AbstractCommand<FilterResultPtr>, public TaskStatus {
 public:
  enum class Type : std::uint8_t { INTERACTIVE, BATCH };

  class CancelledException : public std::exception {
   public:
    [[nodiscard]] const char* what() const noexcept override;
  };


  explicit BackgroundTask(Type type) : m_type(type) {}

  [[nodiscard]] Type type() const { return m_type; }

  void cancel() override { m_cancelFlag.storeRelaxed(1); }

  [[nodiscard]] bool isCancelled() const override { return m_cancelFlag.loadRelaxed() != 0; }

  /**
   * \brief If cancelled, throws CancelledException.
   */
  void throwIfCancelled() const override;

 private:
  QAtomicInt m_cancelFlag;
  Type m_type;
};


using BackgroundTaskPtr = std::shared_ptr<BackgroundTask>;
