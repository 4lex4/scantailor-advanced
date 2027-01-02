// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ImageMetadataLoader.h"

#include <QFile>
#include <QIODevice>
#include <QString>
#include <memory>
#include <utility>

#include "ImageMetadata.h"
#include "JpegMetadataLoader.h"
#include "PngMetadataLoader.h"
#include "TiffMetadataLoader.h"
#include "VirtualFunction.h"

ImageMetadataLoader::LoaderList& ImageMetadataLoader::loaders() {
  static LoaderList sLoaders = []() {
    LoaderList list;
    list.push_back(std::make_shared<JpegMetadataLoader>());
    list.push_back(std::make_shared<PngMetadataLoader>());
    list.push_back(std::make_shared<TiffMetadataLoader>());
    return list;
  }();
  return sLoaders;
}

void ImageMetadataLoader::registerLoader(std::shared_ptr<ImageMetadataLoader> loader) {
  loaders().push_back(std::move(loader));
}

ImageMetadataLoader::Status ImageMetadataLoader::loadImpl(QIODevice& ioDevice,
                                                          const VirtualFunction<void, const ImageMetadata&>& out) {
  for (const auto& loader : loaders()) {
    const Status status = loader->loadMetadata(ioDevice, out);
    if (status != Status::FORMAT_NOT_RECOGNIZED) {
      return status;
    }
  }
  return Status::FORMAT_NOT_RECOGNIZED;
}

ImageMetadataLoader::Status ImageMetadataLoader::loadImpl(const QString& filePath,
                                                          const VirtualFunction<void, const ImageMetadata&>& out) {
  QFile file(filePath);
  if (!file.open(QIODevice::ReadOnly)) {
    return Status::GENERIC_ERROR;
  }
  return loadImpl(file, out);
}