// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "PlaceholderMapRenderer.h"

#ifdef TG_HAVE_OSGEARTH
#include "osgearth/OsgEarthRenderer.h"
#endif

#include <QtGlobal>

namespace TerraGlide {

IMapRenderer* createMapRenderer(QWidget* parent)
{
#ifdef TG_HAVE_OSGEARTH
    // TG_RENDERER=placeholder forces the placeholder (tests without OpenGL, troubleshooting).
    if (qEnvironmentVariable("TG_RENDERER") != QLatin1String("placeholder"))
        return new OsgEarthRenderer(parent);
#endif
    return new PlaceholderMapRenderer(parent);
}

} // namespace TerraGlide
