// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ImageFileInfo.h"

#include <algorithm>

#include "ImageMetadata.h"

bool ImageFileInfo::isDpiOK() const {
  return std::ranges::all_of(m_imageInfo, &ImageMetadata::isDpiOK);
}
