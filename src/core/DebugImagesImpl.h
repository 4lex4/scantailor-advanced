// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <imageproc/DebugImages.h>

#include <QString>
#include <deque>
#include <functional>
#include <memory>

#include "AutoRemovingFile.h"

/**
 * \brief A sequence of image + label pairs.
 */
class DebugImagesImpl : public DebugImages {
 public:
  void add(const QImage& image,
           const QString& label,
           const std::function<QWidget*(const QImage&)>& imageViewFactory
           = std::function<QWidget*(const QImage&)>()) override;

  void add(const imageproc::BinaryImage& image,
           const QString& label,
           const std::function<QWidget*(const QImage&)>& imageViewFactory
           = std::function<QWidget*(const QImage&)>()) override;

  [[nodiscard]] bool empty() const override { return m_sequence.empty(); }

  /**
   * \brief Removes and returns the first item in the sequence.
   *
   * The label and viewer widget factory (that may not be bound)
   * are returned by taking pointers to them as arguments.
   * Returns a null AutoRemovingFile if image sequence is empty.
   */
  AutoRemovingFile retrieveNext(QString* label = nullptr,
                                std::function<QWidget*(const QImage&)>* imageViewFactory = nullptr) override;

 private:
  struct Item {
    AutoRemovingFile file;
    QString label;
    std::function<QWidget*(const QImage&)> imageViewFactory;
  };

  std::deque<std::shared_ptr<Item>> m_sequence;
};
