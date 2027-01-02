// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ApplicationSettings.h"

#include <tiff.h>

#include <QLatin1String>
#include <QLocale>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QtCore/QSettings>

namespace {
constexpr bool kDefaultOpenGlState{ false };
constexpr QLatin1String kDefaultColorScheme{ "dark" };
constexpr bool kDefaultAutoSaveProject{ false };
constexpr int kDefaultTiffBwCompression{ COMPRESSION_CCITTFAX4 };
constexpr int kDefaultTiffColorCompression{ COMPRESSION_LZW };
constexpr bool kDefaultBlackOnWhiteDetection{ true };
constexpr bool kDefaultBlackOnWhiteDetectionOutput{ true };
constexpr bool kDefaultHighlightDeviation{ true };
constexpr double kDefaultDeskewDeviationCoef{ 1.5 };
constexpr double kDefaultDeskewDeviationThreshold{ 1.0 };
constexpr double kDefaultSelectContentDeviationCoef{ 0.35 };
constexpr double kDefaultSelectContentDeviationThreshold{ 1.0 };
constexpr double kDefaultMarginsDeviationCoef{ 0.35 };
constexpr double kDefaultMarginsDeviationThreshold{ 1.0 };
constexpr QSize kDefaultThumbnailQuality{ 200, 200 };
constexpr QSizeF kDefaultMaxLogicalThumbnailSize{ 250.0, 160.0 };
constexpr bool kDefaultSingleColumnThumbnailDisplay{ false };
constexpr QLatin1String kDefaultUnits{ "mm" };
constexpr QLatin1String kDefaultProfile{ "Default" };
constexpr bool kDefaultShowCancelingSelectionQuestion{ true };

constexpr QLatin1String kRootKey{ "settings" };
constexpr QLatin1String kOpenGlStateKey{ "enable_opengl" };
constexpr QLatin1String kAutoSaveProjectKey{ "auto_save_project" };
constexpr QLatin1String kColorSchemeKey{ "color_scheme" };
constexpr QLatin1String kTiffBwCompressionKey{ "bw_compression" };
constexpr QLatin1String kTiffColorCompressionKey{ "color_compression" };
constexpr QLatin1String kBlackOnWhiteDetectionKey{ "black_on_white_detection" };
constexpr QLatin1String kBlackOnWhiteDetectionOutputKey{ "black_on_white_detection_at_output" };
constexpr QLatin1String kHighlightDeviationKey{ "highlight_deviation" };
constexpr QLatin1String kDeskewDeviationCoefKey{ "deskew_deviation_coef" };
constexpr QLatin1String kDeskewDeviationThresholdKey{ "deskew_deviation_threshold" };
constexpr QLatin1String kSelectContentDeviationCoefKey{ "select_content_deviation_coef" };
constexpr QLatin1String kSelectContentDeviationThresholdKey{ "select_content_deviation_threshold" };
constexpr QLatin1String kMarginsDeviationCoefKey{ "margins_deviation_coef" };
constexpr QLatin1String kMarginsDeviationThresholdKey{ "margins_deviation_threshold" };
constexpr QLatin1String kThumbnailQualityKey{ "thumbnail_quality" };
constexpr QLatin1String kMaxLogicalThumbnailSizeKey{ "max_logical_thumb_size" };
constexpr QLatin1String kSingleColumnThumbnailDisplayKey{ "single_column_thumbnail_display" };
constexpr QLatin1String kLanguageKey{ "language" };
constexpr QLatin1String kUnitsKey{ "units" };
constexpr QLatin1String kCurrentProfileKey{ "current_profile" };
constexpr QLatin1String kShowCancelingSelectionQuestionKey{ "selection_canceling_question" };

QString makeSettingsKey(const QLatin1String keyName) {
  return QString(kRootKey) + '/' + keyName;
}
}  // namespace

ApplicationSettings::ApplicationSettings() = default;

ApplicationSettings& ApplicationSettings::getInstance() {
  static ApplicationSettings instance;
  return instance;
}

bool ApplicationSettings::isOpenGlEnabled() const {
  return m_settings.value(makeSettingsKey(kOpenGlStateKey), kDefaultOpenGlState).toBool();
}

void ApplicationSettings::setOpenGlEnabled(bool enabled) {
  m_settings.setValue(makeSettingsKey(kOpenGlStateKey), enabled);
}

QString ApplicationSettings::getColorScheme() const {
  return m_settings.value(makeSettingsKey(kColorSchemeKey), QString(kDefaultColorScheme)).toString();
}

void ApplicationSettings::setColorScheme(const QString& scheme) {
  m_settings.setValue(makeSettingsKey(kColorSchemeKey), scheme);
}

bool ApplicationSettings::isAutoSaveProjectEnabled() const {
  return m_settings.value(makeSettingsKey(kAutoSaveProjectKey), kDefaultAutoSaveProject).toBool();
}

void ApplicationSettings::setAutoSaveProjectEnabled(bool enabled) {
  m_settings.setValue(makeSettingsKey(kAutoSaveProjectKey), enabled);
}

int ApplicationSettings::getTiffBwCompression() const {
  return m_settings.value(makeSettingsKey(kTiffBwCompressionKey), kDefaultTiffBwCompression).toInt();
}

void ApplicationSettings::setTiffBwCompression(int compression) {
  m_settings.setValue(makeSettingsKey(kTiffBwCompressionKey), compression);
}

int ApplicationSettings::getTiffColorCompression() const {
  return m_settings.value(makeSettingsKey(kTiffColorCompressionKey), kDefaultTiffColorCompression).toInt();
}

void ApplicationSettings::setTiffColorCompression(int compression) {
  m_settings.setValue(makeSettingsKey(kTiffColorCompressionKey), compression);
}

bool ApplicationSettings::isBlackOnWhiteDetectionEnabled() const {
  return m_settings.value(makeSettingsKey(kBlackOnWhiteDetectionKey), kDefaultBlackOnWhiteDetection).toBool();
}

void ApplicationSettings::setBlackOnWhiteDetectionEnabled(bool enabled) {
  m_settings.setValue(makeSettingsKey(kBlackOnWhiteDetectionKey), enabled);
}

bool ApplicationSettings::isBlackOnWhiteDetectionOutputEnabled() const {
  return m_settings.value(makeSettingsKey(kBlackOnWhiteDetectionOutputKey), kDefaultBlackOnWhiteDetectionOutput)
      .toBool();
}

void ApplicationSettings::setBlackOnWhiteDetectionOutputEnabled(bool enabled) {
  m_settings.setValue(makeSettingsKey(kBlackOnWhiteDetectionOutputKey), enabled);
}

bool ApplicationSettings::isHighlightDeviationEnabled() const {
  return m_settings.value(makeSettingsKey(kHighlightDeviationKey), kDefaultHighlightDeviation).toBool();
}

void ApplicationSettings::setHighlightDeviationEnabled(bool enabled) {
  m_settings.setValue(makeSettingsKey(kHighlightDeviationKey), enabled);
}

double ApplicationSettings::getDeskewDeviationCoef() const {
  return m_settings.value(makeSettingsKey(kDeskewDeviationCoefKey), kDefaultDeskewDeviationCoef).toDouble();
}

void ApplicationSettings::setDeskewDeviationCoef(double value) {
  m_settings.setValue(makeSettingsKey(kDeskewDeviationCoefKey), value);
}

double ApplicationSettings::getDeskewDeviationThreshold() const {
  return m_settings.value(makeSettingsKey(kDeskewDeviationThresholdKey), kDefaultDeskewDeviationThreshold).toDouble();
}

void ApplicationSettings::setDeskewDeviationThreshold(double value) {
  m_settings.setValue(makeSettingsKey(kDeskewDeviationThresholdKey), value);
}

double ApplicationSettings::getSelectContentDeviationCoef() const {
  return m_settings.value(makeSettingsKey(kSelectContentDeviationCoefKey), kDefaultSelectContentDeviationCoef)
      .toDouble();
}

void ApplicationSettings::setSelectContentDeviationCoef(double value) {
  m_settings.setValue(makeSettingsKey(kSelectContentDeviationCoefKey), value);
}

double ApplicationSettings::getSelectContentDeviationThreshold() const {
  return m_settings
      .value(makeSettingsKey(kSelectContentDeviationThresholdKey), kDefaultSelectContentDeviationThreshold)
      .toDouble();
}

void ApplicationSettings::setSelectContentDeviationThreshold(double value) {
  m_settings.setValue(makeSettingsKey(kSelectContentDeviationThresholdKey), value);
}

double ApplicationSettings::getMarginsDeviationCoef() const {
  return m_settings.value(makeSettingsKey(kMarginsDeviationCoefKey), kDefaultMarginsDeviationCoef).toDouble();
}

void ApplicationSettings::setMarginsDeviationCoef(double value) {
  m_settings.setValue(makeSettingsKey(kMarginsDeviationCoefKey), value);
}

double ApplicationSettings::getMarginsDeviationThreshold() const {
  return m_settings.value(makeSettingsKey(kMarginsDeviationThresholdKey), kDefaultMarginsDeviationThreshold).toDouble();
}

void ApplicationSettings::setMarginsDeviationThreshold(double value) {
  m_settings.setValue(makeSettingsKey(kMarginsDeviationThresholdKey), value);
}

QSize ApplicationSettings::getThumbnailQuality() const {
  return m_settings.value(makeSettingsKey(kThumbnailQualityKey), kDefaultThumbnailQuality).toSize();
}

void ApplicationSettings::setThumbnailQuality(const QSize& quality) {
  m_settings.setValue(makeSettingsKey(kThumbnailQualityKey), quality);
}

QSizeF ApplicationSettings::getMaxLogicalThumbnailSize() const {
  return m_settings.value(makeSettingsKey(kMaxLogicalThumbnailSizeKey), kDefaultMaxLogicalThumbnailSize).toSizeF();
}

void ApplicationSettings::setMaxLogicalThumbnailSize(const QSizeF& size) {
  m_settings.setValue(makeSettingsKey(kMaxLogicalThumbnailSizeKey), size);
}

bool ApplicationSettings::isSingleColumnThumbnailDisplayEnabled() const {
  return m_settings.value(makeSettingsKey(kSingleColumnThumbnailDisplayKey), kDefaultSingleColumnThumbnailDisplay)
      .toBool();
}

void ApplicationSettings::setSingleColumnThumbnailDisplayEnabled(bool enabled) {
  m_settings.setValue(makeSettingsKey(kSingleColumnThumbnailDisplayKey), enabled);
}

QString ApplicationSettings::getLanguage() const {
  return m_settings.value(makeSettingsKey(kLanguageKey), QLocale::system().name()).toString();
}

void ApplicationSettings::setLanguage(const QString& language) {
  m_settings.setValue(makeSettingsKey(kLanguageKey), language);
}

QString ApplicationSettings::getUnits() const {
  return m_settings.value(makeSettingsKey(kUnitsKey), QString(kDefaultUnits)).toString();
}

void ApplicationSettings::setUnits(const QString& units) {
  m_settings.setValue(makeSettingsKey(kUnitsKey), units);
}

QString ApplicationSettings::getCurrentProfile() const {
  return m_settings.value(makeSettingsKey(kCurrentProfileKey), QString(kDefaultProfile)).toString();
}

void ApplicationSettings::setCurrentProfile(const QString& profile) {
  m_settings.setValue(makeSettingsKey(kCurrentProfileKey), profile);
}

bool ApplicationSettings::isCancelingSelectionQuestionEnabled() {
  return m_settings
      .value(makeSettingsKey(kShowCancelingSelectionQuestionKey), kDefaultShowCancelingSelectionQuestion)
      .toBool();
}

void ApplicationSettings::setCancelingSelectionQuestionEnabled(bool enabled) {
  m_settings.setValue(makeSettingsKey(kShowCancelingSelectionQuestionKey), enabled);
}
