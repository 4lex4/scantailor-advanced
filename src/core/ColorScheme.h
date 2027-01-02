// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <foundation/Hashes.h>

#include <QColor>
#include <unordered_map>

class QStyle;
class QPalette;

class ColorScheme {
 public:
  virtual ~ColorScheme() = default;

  [[nodiscard]] virtual QStyle* getStyle() const = 0;

  [[nodiscard]] virtual const QPalette* getPalette() const = 0;

  [[nodiscard]] virtual const QString* getStyleSheet() const = 0;

  using ColorParams = std::unordered_map<QString, QColor, hashes::hash<QString>>;

  /**
   * List of colors for elements that don't support styling.
   *
   * @return the list of colors to override the default values by the color scheme
   */
  [[nodiscard]] virtual const ColorParams* getColorParams() const = 0;
};
