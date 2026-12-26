// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include <QCache>
#include <QColor>
#include <QFont>
#include <QPixmap>
#include <QPointF>
#include <QString>

class QPainter;

namespace TerraGlide {

/// Map labels: text with an outline, readable on any background. Outlining is slow, so every label is
/// drawn once into a pixmap and reused. GUI thread only.
class HaloText
{
public:
    HaloText(const QColor& text, const QColor& halo, double haloWidth);

    /// Size of the text without its outline.
    [[nodiscard]] QSizeF size(const QFont& font, const QString& text);
    /// Draws `text` centred on `center`.
    void draw(QPainter& painter, const QPointF& center, const QFont& font, const QString& text);

private:
    struct Rendered
    {
        QPixmap pixmap;
        QSizeF size;
    };
    const Rendered& rendered(const QFont& font, const QString& text, double pixelRatio);

    QColor m_text;
    QColor m_halo;
    double m_haloWidth;
    double m_pixelRatio = 1.0;
    QCache<QString, Rendered> m_cache;
};

} // namespace TerraGlide
