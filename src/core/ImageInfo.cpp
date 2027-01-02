// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ImageInfo.h"

#include <utility>

#include "ImageId.h"
#include "ImageMetadata.h"

ImageInfo::ImageInfo() : m_numSubPages(0), m_leftHalfRemoved(false), m_rightHalfRemoved(false) {}

ImageInfo::ImageInfo(ImageId id,
                     const ImageMetadata& metadata,
                     int numSubPages,
                     bool leftHalfRemoved,
                     bool rightHalfRemoved)
    : m_id(std::move(id)),
      m_metadata(metadata),
      m_numSubPages(numSubPages),
      m_leftHalfRemoved(leftHalfRemoved),
      m_rightHalfRemoved(rightHalfRemoved) {}
