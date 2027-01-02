// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once
#include <foundation/NonCopyable.h>

#include <QSettings>
#include <QSize>
#include <QSizeF>
#include <QString>

class ApplicationSettings : private NonCopyable {
 private:
  ApplicationSettings();

 public:
  static ApplicationSettings& getInstance();

  [[nodiscard]] bool isOpenGlEnabled() const;

  void setOpenGlEnabled(bool enabled);

  [[nodiscard]] QString getColorScheme() const;

  void setColorScheme(const QString& scheme);

  [[nodiscard]] bool isAutoSaveProjectEnabled() const;

  void setAutoSaveProjectEnabled(bool enabled);

  [[nodiscard]] int getTiffBwCompression() const;

  void setTiffBwCompression(int compression);

  [[nodiscard]] int getTiffColorCompression() const;

  void setTiffColorCompression(int compression);

  [[nodiscard]] bool isBlackOnWhiteDetectionEnabled() const;

  void setBlackOnWhiteDetectionEnabled(bool enabled);

  [[nodiscard]] bool isBlackOnWhiteDetectionOutputEnabled() const;

  void setBlackOnWhiteDetectionOutputEnabled(bool enabled);

  [[nodiscard]] bool isHighlightDeviationEnabled() const;

  void setHighlightDeviationEnabled(bool enabled);

  [[nodiscard]] double getDeskewDeviationCoef() const;

  void setDeskewDeviationCoef(double value);

  [[nodiscard]] double getDeskewDeviationThreshold() const;

  void setDeskewDeviationThreshold(double value);

  [[nodiscard]] double getSelectContentDeviationCoef() const;

  void setSelectContentDeviationCoef(double value);

  [[nodiscard]] double getSelectContentDeviationThreshold() const;

  void setSelectContentDeviationThreshold(double value);

  [[nodiscard]] double getMarginsDeviationCoef() const;

  void setMarginsDeviationCoef(double value);

  [[nodiscard]] double getMarginsDeviationThreshold() const;

  void setMarginsDeviationThreshold(double value);

  [[nodiscard]] QSize getThumbnailQuality() const;

  void setThumbnailQuality(const QSize& quality);

  [[nodiscard]] QSizeF getMaxLogicalThumbnailSize() const;

  void setMaxLogicalThumbnailSize(const QSizeF& size);

  [[nodiscard]] bool isSingleColumnThumbnailDisplayEnabled() const;

  void setSingleColumnThumbnailDisplayEnabled(bool enabled);

  [[nodiscard]] QString getLanguage() const;

  void setLanguage(const QString& language);

  [[nodiscard]] QString getUnits() const;

  void setUnits(const QString& units);

  [[nodiscard]] QString getCurrentProfile() const;

  void setCurrentProfile(const QString& profile);

  bool isCancelingSelectionQuestionEnabled();

  void setCancelingSelectionQuestionEnabled(bool enabled);

 private:
  QSettings m_settings;
};
