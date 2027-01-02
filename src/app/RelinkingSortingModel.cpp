// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "RelinkingSortingModel.h"

#include <QChar>
#include <QModelIndex>
#include <QObject>
#include <QSortFilterProxyModel>
#include <QString>
#include <cassert>
#include <utility>

#include "RelinkablePath.h"
#include "RelinkingModel.h"

RelinkingSortingModel::RelinkingSortingModel(QObject* parent) : QSortFilterProxyModel(parent) {
  setDynamicSortFilter(true);
  sort(0);
}

bool RelinkingSortingModel::lessThan(const QModelIndex& left, const QModelIndex& right) const {
  const auto leftStatus = static_cast<RelinkingModel::Status>(left.data(RelinkingModel::UncommittedStatusRole).toInt());
  const auto rightStatus
      = static_cast<RelinkingModel::Status>(right.data(RelinkingModel::UncommittedStatusRole).toInt());
  if (leftStatus != rightStatus) {
    // Missing items go first, then StatusUpdatePending, then Exists.
    const auto rank = [](const RelinkingModel::Status status) -> int {
      switch (status) {
        case RelinkingModel::Status::Missing:
          return 0;
        case RelinkingModel::Status::StatusUpdatePending:
          return 1;
        case RelinkingModel::Status::Exists:
          return 2;
      }
      assert(!"Unreachable");
      return 2;
    };
    return rank(leftStatus) < rank(rightStatus);
  }

  const int leftType = left.data(RelinkingModel::TypeRole).toInt();
  const int rightType = right.data(RelinkingModel::TypeRole).toInt();
  const QString leftPath(left.data(RelinkingModel::UncommittedPathRole).toString());
  const QString rightPath(right.data(RelinkingModel::UncommittedPathRole).toString());

  if (leftType != rightType) {
    // Directories go above their siblings.
    const QString leftDir(leftPath.left(leftPath.lastIndexOf(QChar('/'))));
    const QString rightDir(rightPath.left(rightPath.lastIndexOf(QChar('/'))));
    if (leftDir == rightDir) {
      return std::cmp_equal(leftType, std::to_underlying(RelinkablePath::RelinkablePathType::Dir));
    }
  }

  // The last resort is lexicographical ordering.
  return leftPath < rightPath;
}  // RelinkingSortingModel::lessThan
