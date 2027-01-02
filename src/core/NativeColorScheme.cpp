// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "NativeColorScheme.h"

#include <QPalette>
#include <QStyle>

#include "ColorScheme.h"

namespace {
constexpr int kDarkerFactor{ 115 };
constexpr int kLighterFactor{ 130 };
constexpr int kStrongLighterFactor{ 200 };
constexpr double kDarkThemeLightnessThreshold{ 0.5 };
}  // namespace

NativeColorScheme::NativeColorScheme() {
  loadStyleSheet();
  loadColorParams();
}

QStyle* NativeColorScheme::getStyle() const {
  return nullptr;
}

const QPalette* NativeColorScheme::getPalette() const {
  return nullptr;
}

const QString* NativeColorScheme::getStyleSheet() const {
  return &m_styleSheet;
}

const ColorScheme::ColorParams* NativeColorScheme::getColorParams() const {
  return &m_customColors;
}

void NativeColorScheme::loadStyleSheet() {
  const QPalette palette = QPalette();

  m_styleSheet.append(QString("QGraphicsView, ImageViewBase, QFrame#imageViewFrame {\n"
                              "  background-color: %1;\n"
                              "  background-attachment: scroll;\n"
                              "}")
                          .arg(palette.window().color().darker(kDarkerFactor).name()));
}

void NativeColorScheme::loadColorParams() {
  const QPalette palette = QPalette();

  m_customColors["ThumbnailSequenceSelectedItemBackground"] = palette.color(QPalette::Highlight).lighter(kLighterFactor);
  m_customColors["ThumbnailSequenceSelectionLeaderBackground"] = palette.color(QPalette::Highlight);
  m_customColors["ProcessingIndicationFade"] = palette.window().color().darker(kDarkerFactor);
  if (palette.window().color().lightnessF() < kDarkThemeLightnessThreshold) {
    // If system scheme is dark, adapt some colors.
    m_customColors["ProcessingIndicationHead"] = palette.color(QPalette::Window).lighter(kStrongLighterFactor);
    m_customColors["ProcessingIndicationTail"] = palette.color(QPalette::Window).lighter(kLighterFactor);
    m_customColors["StageListHead"] = m_customColors.at("ProcessingIndicationHead");
    m_customColors["StageListTail"] = m_customColors.at("ProcessingIndicationTail");
  }
}
