// Copyright (C) 2020  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#pragma once

#include <core/zones/EditableZoneSet.h>
#include <core/zones/ZoneInteractionContext.h>

#include "ImageViewBase.h"

class QShortcut;

// NOLINTNEXTLINE(misc-multiple-inheritance)
class ZoneEditorBase : public ImageViewBase, protected InteractionHandler {
 public:
  ZoneEditorBase(const QImage& image,
                 const ImagePixmapUnion& downscaledVersion,
                 const ImagePresentation& presentation,
                 const Margins& margins = Margins());

  ~ZoneEditorBase() override;

  EditableZoneSet& zones() { return m_zones; }

  const EditableZoneSet& zones() const { return m_zones; }

  ZoneInteractionContext& context() { return m_context; }

  const ZoneInteractionContext& context() const { return m_context; }

 protected:
  void showEvent(QShowEvent* event) override;

  void hideEvent(QHideEvent* event) override;

 private:
  class ZoneModeProvider;

  EditableZoneSet m_zones;
  ZoneInteractionContext m_context;
  std::unique_ptr<ZoneModeProvider> m_zoneModeProvider;
  QShortcut* m_shortcutPolygonal;
  QShortcut* m_shortcutLasso;
  QShortcut* m_shortcutRectangular;
};
