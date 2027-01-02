// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "BlackOnWhiteEstimator.h"

#include <imageproc/BWColor.h>
#include <imageproc/Binarize.h>
#include <imageproc/BinaryThreshold.h>
#include <imageproc/Grayscale.h>
#include <imageproc/Morphology.h>
#include <imageproc/PolygonRasterizer.h>
#include <imageproc/RasterOp.h>
#include <imageproc/Transform.h>

#include <Qt>
#include <stdexcept>
#include <utility>

#include "DebugImages.h"
#include "Despeckle.h"
#include "ImageTransformation.h"
#include "TaskStatus.h"

using namespace imageproc;

namespace {
constexpr int kEstimationDpi{ 150 };
constexpr int kTopHatKernelSize{ 13 };
constexpr int kCloseBrickSize{ 200 };
constexpr int kDilateBrickSize{ 30 };
}  // namespace

bool BlackOnWhiteEstimator::isBlackOnWhiteRefining(const imageproc::GrayImage& grayImage,
                                                   const ImageTransformation& xform,
                                                   const TaskStatus& status,
                                                   DebugImages* dbg) {
  BinaryImage bw150;
  {
    ImageTransformation xform150dpi(xform);
    xform150dpi.preScaleToDpi(Dpi(kEstimationDpi, kEstimationDpi));

    if (xform150dpi.resultingRect().toRect().isEmpty()) {
      return true;
    }

    const QImage gray150(transformToGray(static_cast<const QImage&>(grayImage), xform150dpi.transform(),
                                         xform150dpi.resultingRect().toRect(), OutsidePixels::assumeColor(Qt::white)));
    bw150 = binarizeOtsu(gray150);

    Despeckle::despeckleInPlace(bw150, Dpi(kEstimationDpi, kEstimationDpi), Despeckle::Level::NORMAL, status);
    bw150.invert();
    Despeckle::despeckleInPlace(bw150, Dpi(kEstimationDpi, kEstimationDpi), Despeckle::Level::NORMAL, status);
    bw150.invert();
    if (dbg) {
      dbg->add(bw150, "bw150");
    }
  }

  status.throwIfCancelled();

  BinaryImage contentMask;
  {
    BinaryImage whiteTopHat = whiteTopHatTransform(bw150, QSize(kTopHatKernelSize, kTopHatKernelSize));
    const BinaryImage blackTopHat = blackTopHatTransform(bw150, QSize(kTopHatKernelSize, kTopHatKernelSize));

    contentMask = std::move(whiteTopHat);
    rasterOp<RopOr<RopSrc, RopDst>>(contentMask, blackTopHat);

    contentMask = closeBrick(contentMask, QSize(kCloseBrickSize, kCloseBrickSize));
    contentMask = dilateBrick(contentMask, Brick(QSize(kDilateBrickSize, kDilateBrickSize)));
    if (dbg) {
      dbg->add(contentMask, "content_mask");
    }
  }

  status.throwIfCancelled();

  rasterOp<RopAnd<RopSrc, RopDst>>(bw150, contentMask);
  return (2 * bw150.countBlackPixels() <= contentMask.countBlackPixels());
}

bool BlackOnWhiteEstimator::isBlackOnWhite(const imageproc::GrayImage& grayImage,
                                           const ImageTransformation& xform,
                                           const TaskStatus& status,
                                           DebugImages* dbg) {
  if (isBlackOnWhite(grayImage, xform.resultingPreCropArea())) {
    return true;
  } else {
    // The black borders of the page can make the method above giving the wrong result.
    return isBlackOnWhiteRefining(grayImage, xform, status, dbg);
  }
}

bool BlackOnWhiteEstimator::isBlackOnWhite(const GrayImage& img, const BinaryImage& mask) {
  if (img.isNull()) {
    throw std::invalid_argument("BlackOnWhiteEstimator: image is null.");
  }
  if (img.size() != mask.size()) {
    throw std::invalid_argument("BlackOnWhiteEstimator: img and mask have different sizes");
  }

  BinaryImage bwImage(static_cast<const QImage&>(img), BinaryThreshold::otsuThreshold(GrayscaleHistogram(static_cast<const QImage&>(img), mask)));
  rasterOp<RopAnd<RopSrc, RopDst>>(bwImage, mask);
  return (2 * bwImage.countBlackPixels() <= mask.countBlackPixels());
}

bool BlackOnWhiteEstimator::isBlackOnWhite(const GrayImage& img, const QPolygonF& cropArea) {
  if (img.isNull()) {
    throw std::invalid_argument("BlackOnWhiteEstimator: image is null.");
  }
  if (cropArea.intersected(QRectF(img.rect())).isEmpty()) {
    throw std::invalid_argument("BlackOnWhiteEstimator: the cropping area is wrong.");
  }

  BinaryImage mask(img.size(), BWColor::BLACK);
  PolygonRasterizer::fillExcept(mask, BWColor::WHITE, cropArea, Qt::WindingFill);
  return isBlackOnWhite(img, mask);
}
