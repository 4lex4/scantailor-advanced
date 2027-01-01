// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <QSize>

class Dpi;
class QImage;

/**
 * \brief Dots per meter (horizontal and vertical).
 */
class Dpm {
  // Member-wise copying is OK.
 public:
  Dpm() : m_xDpm(0), m_yDpm(0) {}

  Dpm(int horizontal, int vertical) : m_xDpm(horizontal), m_yDpm(vertical) {}

  explicit Dpm(Dpi dpi);

  explicit Dpm(QSize size);

  explicit Dpm(const QImage& image);

  [[nodiscard]] int horizontal() const { return m_xDpm; }

  [[nodiscard]] int vertical() const { return m_yDpm; }

  [[nodiscard]] QSize toSize() const;

  [[nodiscard]] bool isNull() const;

  bool operator==(const Dpm& other) const;

  bool operator!=(const Dpm& other) const { return !(*this == other); }

 private:
  int m_xDpm;
  int m_yDpm;
};
