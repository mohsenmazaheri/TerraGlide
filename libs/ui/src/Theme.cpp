// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/ui/Theme.h"

#include <QApplication>
#include <QFont>
#include <QFontDatabase>
#include <QPalette>
#include <QStyleFactory>

namespace TerraGlide::Theme {

void apply(QApplication& application)
{
    for (const char* file :
         {"Vazirmatn-Regular", "Vazirmatn-Bold", "NotoSansArmenian-Regular", "NotoSansArmenian-Bold"})
        QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/%1.ttf").arg(QLatin1String(file)));
    QFont font;
    font.setFamilies({QStringLiteral("Vazirmatn"), QStringLiteral("Noto Sans Armenian")});
    font.setPixelSize(13);
    QApplication::setFont(font);

    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QPalette palette;
    palette.setColor(QPalette::Window, Panel);
    palette.setColor(QPalette::Base, Raised);
    palette.setColor(QPalette::AlternateBase, Panel);
    palette.setColor(QPalette::Button, Raised);
    palette.setColor(QPalette::Highlight, Accent);
    palette.setColor(QPalette::HighlightedText, QColor(0x1B, 0x12, 0x0C));
    palette.setColor(QPalette::ToolTipBase, Raised);
    palette.setColor(QPalette::PlaceholderText, Muted);
    palette.setColor(QPalette::Mid, Line);
    palette.setColor(QPalette::Dark, Panel.darker(130));
    palette.setColor(QPalette::Light, Line);
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::ToolTipText,
                            QPalette::BrightText})
        palette.setColor(role, Text);
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        palette.setColor(QPalette::Disabled, role, Muted.darker(130));
    QApplication::setPalette(palette);

    application.setStyleSheet(QStringLiteral(R"(
QMenuBar { background: #111A26; padding: 2px 6px; }
QMenuBar::item { padding: 5px 10px; border-radius: 4px; }
QMenuBar::item:selected, QMenu::item:selected { background: #36475F; }
QMenu { background: #22303D; border: 1px solid #36475F; padding: 4px; }
QMenu::item { padding: 6px 28px; border-radius: 4px; }
QToolBar { background: #111A26; border: none; border-bottom: 1px solid #36475F; padding: 6px 8px; spacing: 6px; }
QSplitter::handle { background: #0C131C; }
QStatusBar { background: #111A26; color: #A5B4C7; }
QPushButton, QToolButton {
    background: #22303D; border: 1px solid #36475F; border-radius: 6px; padding: 6px 13px; min-height: 18px; }
QPushButton:hover, QToolButton:hover { background: #2D3E55; }
QPushButton:checked, QToolButton:checked { background: #FF6B35; border-color: #FF6B35; color: #1B120C; font-weight: bold; }
QPushButton:focus, QToolButton:focus, QComboBox:focus { border-color: #FFC52A; }
QPushButton#climb { font-weight: bold; padding: 0 4px; min-width: 56px; min-height: 62px; }
QPushButton#climb:pressed { background: #FF6B35; border-color: #FF6B35; color: #1B120C; }
QPushButton#primary { background: #FF6B35; border-color: #FF6B35; color: #1B120C; font-weight: bold; }
QPushButton#primary:hover { background: #FF8152; }
QComboBox { background: #22303D; border: 1px solid #36475F; border-radius: 6px; padding: 6px 12px; min-width: 96px; min-height: 18px; }
QComboBox QAbstractItemView { background: #22303D; selection-background-color: #36475F; selection-color: #EEF2F7; }
QSlider { min-height: 22px; }
QSlider::groove:horizontal { height: 5px; border-radius: 2px; background: #36475F; }
QSlider::handle:horizontal { width: 16px; height: 16px; margin: -6px 0; border-radius: 8px; background: #FF6B35; }
QSlider::handle:horizontal:hover { background: #FF8152; }
QSlider::handle:horizontal:focus { background: #FFC52A; }
QLabel#caption { color: #A5B4C7; }
QLabel#value { font-weight: bold; }
QLabel#warning { color: #FFC52A; }
QPushButton:disabled, QPushButton#primary:disabled { background: #1A2532; border-color: #2A394D; color: #6F7F94; }
QDialog QLineEdit { background: #22303D; border: 1px solid #36475F; border-radius: 6px; padding: 7px 10px; }
QDialog QLineEdit:focus, QDialog QListWidget:focus { border-color: #FFC52A; }
QDialog QListWidget { background: #0C131C; border: 1px solid #36475F; border-radius: 6px; padding: 4px; }
QDialog QListWidget::item { padding: 7px 10px; border-radius: 4px; }
QDialog QListWidget::item:selected { background: #36475F; color: #EEF2F7; }
QCheckBox::indicator, QDialog QListWidget::indicator { width: 15px; height: 15px; border: 1px solid #8FA1B8; border-radius: 4px; background: #22303D; }
QCheckBox::indicator:checked, QDialog QListWidget::indicator:checked { background: #FF6B35; border-color: #FF6B35; image: url(:/icons/tick.png); }
QProgressBar { background: #22303D; border: none; border-radius: 3px; min-height: 6px; max-height: 6px; }
QProgressBar::chunk { background: #FF6B35; border-radius: 3px; }
)"));
}

} // namespace TerraGlide::Theme
