// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "CacheDrivenTask.h"

#include <QDir>
#include <QFileInfo>
#include <memory>
#include <utility>

#include "FillZoneComparator.h"
#include "IncompleteThumbnail.h"
#include "OutputFileNameGenerator.h"
#include "OutputGenerator.h"
#include "OutputImageParams.h"
#include "OutputParams.h"
#include "OutputUtils.h"
#include "PageInfo.h"
#include "Params.h"
#include "PictureZoneComparator.h"
#include "RenderParams.h"
#include "Settings.h"
#include "Thumbnail.h"
#include "core/AbstractFilterDataCollector.h"
#include "core/ThumbnailCollector.h"

namespace output {
CacheDrivenTask::CacheDrivenTask(std::shared_ptr<Settings> settings, OutputFileNameGenerator outFileNameGen)
    : m_settings(std::move(settings)), m_outFileNameGen(std::move(outFileNameGen)) {}

CacheDrivenTask::~CacheDrivenTask() = default;

void CacheDrivenTask::process(const PageInfo& pageInfo,
                              AbstractFilterDataCollector* collector,
                              const ImageTransformation& xform,
                              const QPolygonF& contentRectPhys) {
  if (auto* thumbCol = dynamic_cast<ThumbnailCollector*>(collector)) {
    const QFileInfo sourceFileInfo(pageInfo.id().imageId().filePath());
    const QString outFilePath(m_outFileNameGen.filePathFor(pageInfo.id()));
    const QFileInfo outFileInfo(outFilePath);
    const QString foregroundDir(Utils::foregroundDir(m_outFileNameGen.outDir()));
    const QString backgroundDir(Utils::backgroundDir(m_outFileNameGen.outDir()));
    const QString originalBackgroundDir(Utils::originalBackgroundDir(m_outFileNameGen.outDir()));
    const QString foregroundFilePath(QDir(foregroundDir).absoluteFilePath(outFileInfo.fileName()));
    const QFileInfo foregroundFileInfo(foregroundFilePath);
    const QString backgroundFilePath(QDir(backgroundDir).absoluteFilePath(outFileInfo.fileName()));
    const QFileInfo backgroundFileInfo(backgroundFilePath);
    const QString originalBackgroundFilePath(QDir(originalBackgroundDir).absoluteFilePath(outFileInfo.fileName()));
    const QFileInfo originalBackgroundFileInfo(originalBackgroundFilePath);

    const Params params(m_settings->getParams(pageInfo.id()));
    const RenderParams renderParams(params.colorParams(), params.splittingOptions());

    ImageTransformation newXform(xform);
    newXform.postScaleToDpi(params.outputDpi());

    const bool needReprocess = [&]() {
      const std::unique_ptr<OutputParams> storedOutputParams(m_settings->getOutputParams(pageInfo.id()));

      if (!storedOutputParams) {
        return true;
      }

      const OutputGenerator generator(newXform, contentRectPhys);
      const OutputImageParams newOutputImageParams(
          generator.outputImageSize(), generator.outputContentRect(), newXform, params.outputDpi(),
          params.colorParams(), params.splittingOptions(), params.dewarpingOptions(), params.distortionModel(),
          params.depthPerception(), params.despeckleLevel(), params.pictureShapeOptions(),
          m_settings->getOutputProcessingParams(pageInfo.id()), params.isBlackOnWhite());

      if (!storedOutputParams->outputImageParams().matches(newOutputImageParams)) {
        return true;
      }

      const ZoneSet newPictureZones(m_settings->pictureZonesForPage(pageInfo.id()));
      if (!PictureZoneComparator::equal(storedOutputParams->pictureZones(), newPictureZones)) {
        return true;
      }

      const ZoneSet newFillZones(m_settings->fillZonesForPage(pageInfo.id()));
      if (!FillZoneComparator::equal(storedOutputParams->fillZones(), newFillZones)) {
        return true;
      }

      if (!storedOutputParams->sourceFileParams().matches(OutputFileParams(sourceFileInfo))) {
        return true;
      }
      if (!renderParams.splitOutput()) {
        if (!outFileInfo.exists()) {
          return true;
        }
        if (!storedOutputParams->outputFileParams().matches(OutputFileParams(outFileInfo))) {
          return true;
        }
      } else {
        if (!foregroundFileInfo.exists() || !backgroundFileInfo.exists()) {
          return true;
        }
        if (!(storedOutputParams->foregroundFileParams().matches(OutputFileParams(foregroundFileInfo)))
            || !(storedOutputParams->backgroundFileParams().matches(OutputFileParams(backgroundFileInfo)))) {
          return true;
        }
        if (renderParams.originalBackground()) {
          if (!originalBackgroundFileInfo.exists()) {
            return true;
          }
          if (!(storedOutputParams->originalBackgroundFileParams().matches(
                  OutputFileParams(originalBackgroundFileInfo)))) {
            return true;
          }
        }
      }
      return false;
    }();

    if (needReprocess) {
      thumbCol->processThumbnail(std::unique_ptr<QGraphicsItem>(new IncompleteThumbnail(
          thumbCol->thumbnailCache(), thumbCol->maxLogicalThumbSize(), pageInfo.imageId(), newXform)));
    } else {
      const ImageTransformation outXform(newXform.resultingRect(), params.outputDpi());

      thumbCol->processThumbnail(std::unique_ptr<QGraphicsItem>(
          new Thumbnail(thumbCol->thumbnailCache(), thumbCol->maxLogicalThumbSize(), ImageId(outFilePath), outXform)));
    }
  }
}  // CacheDrivenTask::process
}  // namespace output
