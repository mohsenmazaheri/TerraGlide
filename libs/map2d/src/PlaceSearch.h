// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#pragma once

#include "terraglide/tiles/PlaceFinder.h"

#include <memory>
#include <optional>
#include <QTimer>
#include <QWidget>

class QLineEdit;
class QListWidget;

namespace TerraGlide {

/// Search field on the map with a list of matches that changes while typing. Up, Down and Enter or a click
/// choose a place, Esc goes back to the map.
class PlaceSearch final : public QWidget
{
    Q_OBJECT

public:
    static constexpr int BarHeight = 33; ///< from 34 on, Qt draws the icons in double size

    explicit PlaceSearch(QWidget* parent);

    /// The part of the map it may cover; without matches it only takes the top row.
    void setArea(const QRect& area);
    /// nullptr while the names of a new map are still being read.
    void setFinder(std::shared_ptr<const PlaceFinder> finder);
    void setLanguage(const QString& code);
    /// Matches show how far they are from here.
    void setPosition(const GeoPoint& position) { m_position = position; }
    /// Puts the cursor into the field.
    void start();
    /// Empties the field without emitting cleared().
    void reset();

    [[nodiscard]] QLineEdit* field() const { return m_field; }
    [[nodiscard]] QListWidget* list() const { return m_list; }
    [[nodiscard]] const QList<PlaceFinder::Entry>& matches() const { return m_matches; }
    [[nodiscard]] static QString categoryName(PlaceFinder::Category category);

signals:
    void placeChosen(const TerraGlide::Place& place);
    void cleared();
    void finished(); ///< the keyboard belongs to the map again

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void changeEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    void search();
    void choose(int row);
    void showList();
    void hideList();
    void setText(const QString& text);
    void retranslate();
    [[nodiscard]] QString detailsOf(const PlaceFinder::Entry& entry) const;

    QLineEdit* m_field = nullptr;
    QListWidget* m_list = nullptr;
    QRect m_area;
    QTimer m_delay; ///< waits for the next letter of a fast typist
    std::shared_ptr<const PlaceFinder> m_finder;
    QList<PlaceFinder::Entry> m_matches;
    std::optional<Place> m_chosen;
    GeoPoint m_position;
    QString m_language = QStringLiteral("en");
};

} // namespace TerraGlide
