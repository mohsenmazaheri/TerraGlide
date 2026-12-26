// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "PlaceSearch.h"

#include "terraglide/geocore/Geodesy.h"
#include "terraglide/i18n/LocalFormat.h"

#include <algorithm>
#include <QAction>
#include <QEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QSignalBlocker>
#include <QStyledItemDelegate>
#include <QWheelEvent>

namespace TerraGlide {

namespace {

constexpr int RowHeight = 46;
constexpr int Gap = 4;
constexpr int DelayMs = 70;
constexpr int DetailsRole = Qt::UserRole + 1;
constexpr int DistanceRole = Qt::UserRole + 2;

const QColor Ink(0x2B, 0x2A, 0x28);
const QColor Quiet(0x6B, 0x66, 0x5E);

/// Two lines: the name, and under it what and where the place is; the distance at the other end.
class MatchPainter final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        return {QStyledItemDelegate::sizeHint(option, index).width(), RowHeight};
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const bool selectable = index.flags().testFlag(Qt::ItemIsSelectable);
        painter->save();
        if (selectable && option.state.testFlag(QStyle::State_Selected))
            painter->fillRect(option.rect, QColor(0xFB, 0xE3, 0xDA));
        const bool mirrored = option.direction == Qt::RightToLeft;
        const Qt::Alignment start = Qt::AlignAbsolute | (mirrored ? Qt::AlignRight : Qt::AlignLeft);
        const Qt::Alignment end = Qt::AlignAbsolute | (mirrored ? Qt::AlignLeft : Qt::AlignRight);
        QFont nameFont = option.font;
        nameFont.setPixelSize(14);
        nameFont.setBold(selectable);
        QFont detailFont = option.font;
        detailFont.setPixelSize(12);

        const QRect inner = option.rect.adjusted(12, 4, -12, -4);
        const QString distance = index.data(DistanceRole).toString();
        const int reserved =
            distance.isEmpty() ? 0 : QFontMetrics(detailFont).horizontalAdvance(distance) + 10;
        const QRect names = mirrored ? inner.adjusted(reserved, 0, 0, 0) : inner.adjusted(0, 0, -reserved, 0);
        const QString name = index.data(Qt::DisplayRole).toString();
        const QString details = index.data(DetailsRole).toString();
        const QRect top =
            details.isEmpty() ? names : QRect(names.left(), names.top(), names.width(), names.height() / 2);
        painter->setFont(nameFont);
        painter->setPen(selectable ? Ink : Quiet);
        painter->drawText(top, start | Qt::AlignVCenter,
                          QChar(0x2068) +
                              QFontMetrics(nameFont).elidedText(name, Qt::ElideRight, top.width()) +
                              QChar(0x2069)); // isolated: quotes of a Latin name stay in place in Persian
        painter->setFont(detailFont);
        painter->setPen(Quiet);
        painter->drawText(QRect(names.left(), top.bottom() + 1, names.width(), names.height() - top.height()),
                          start | Qt::AlignVCenter,
                          QFontMetrics(detailFont).elidedText(details, Qt::ElideRight, names.width()));
        painter->drawText(inner, end | Qt::AlignVCenter, distance);
        painter->restore();
    }
};

QIcon magnifier()
{
    constexpr int Size = 48;
    QPixmap pixmap(Size, Size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(Quiet, 5.0, Qt::SolidLine, Qt::RoundCap));
    painter.drawEllipse(QPointF(20, 20), 12.5, 12.5);
    painter.drawLine(QPointF(30, 30), QPointF(41, 41));
    return QIcon(pixmap);
}

} // namespace

PlaceSearch::PlaceSearch(QWidget* parent) : QWidget(parent)
{
    setCursor(Qt::ArrowCursor);
    setStyleSheet(QStringLiteral(R"(
QLineEdit { background: rgba(255, 255, 255, 245); color: #2B2A28; placeholder-text-color: #6B665E;
    border: 1px solid rgba(0, 0, 0, 60); border-radius: 8px; padding: 0 6px; font-size: 14px;
    selection-background-color: #E84A27; selection-color: white; }
QLineEdit:focus { border: 2px solid #E84A27; padding: 0 5px; }
QLineEdit QToolButton { background: transparent; border: none; padding: 0; min-height: 0; }
QListWidget { background: white; border: 1px solid rgba(0, 0, 0, 60); border-radius: 8px; padding: 4px 0; outline: none; }
QScrollBar:vertical { background: transparent; width: 8px; }
QScrollBar::handle:vertical { background: #C9C4BB; border-radius: 4px; min-height: 24px; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; }
)"));

    m_field = new QLineEdit(this);
    m_field->setObjectName(QStringLiteral("placeSearch"));
    m_field->setClearButtonEnabled(true);
    m_field->setFocusPolicy(Qt::ClickFocus); // never by itself when the window opens: the keys fly the glider
    m_field->addAction(magnifier(), QLineEdit::LeadingPosition);
    m_field->installEventFilter(this);

    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("placeMatches"));
    m_list->setItemDelegate(new MatchPainter(m_list));
    m_list->setFocusPolicy(Qt::ClickFocus); // a click must not give the keyboard to the map behind the list
    m_list->setFocusProxy(m_field);
    m_list->setMouseTracking(true);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->hide();

    m_delay.setSingleShot(true);
    m_delay.setInterval(DelayMs);
    connect(&m_delay, &QTimer::timeout, this, &PlaceSearch::search);
    connect(m_field, &QLineEdit::textChanged, this, [this](const QString& text) {
        if (!text.trimmed().isEmpty()) {
            m_delay.start();
            return;
        }
        hideList();
        if (m_chosen) {
            m_chosen.reset();
            emit cleared();
        }
    });
    connect(m_list, &QListWidget::itemEntered, m_list,
            [this](QListWidgetItem* item) { m_list->setCurrentItem(item); });
    connect(m_list, &QListWidget::itemClicked, this,
            [this](QListWidgetItem* item) { choose(m_list->row(item)); });
    retranslate();
}

void PlaceSearch::setArea(const QRect& area)
{
    m_area = area;
    const int wanted = m_list->isHidden() ? 0 : Gap + m_list->count() * RowHeight + 10;
    setGeometry(area.x(), area.y(), area.width(), std::min(BarHeight + wanted, area.height()));
}

void PlaceSearch::setFinder(std::shared_ptr<const PlaceFinder> finder)
{
    m_finder = std::move(finder);
    if (!m_list->isHidden())
        search(); // somebody was faster than the map
}

void PlaceSearch::setLanguage(const QString& code)
{
    m_language = code;
    if (m_chosen && !m_field->hasFocus()) // never replace what somebody is typing
        setText(m_chosen->name.text(code));
    if (!m_list->isHidden())
        search();
}

void PlaceSearch::start()
{
    m_field->setFocus(Qt::ShortcutFocusReason);
    m_field->selectAll();
}

void PlaceSearch::reset()
{
    m_chosen.reset();
    setText({});
    hideList();
}

void PlaceSearch::setText(const QString& text)
{
    const QSignalBlocker blocker(m_field);
    m_delay.stop();
    m_field->setText(text);
    m_field->setCursorPosition(0);
}

void PlaceSearch::search()
{
    m_delay.stop();
    m_matches.clear();
    m_list->clear();
    const QString text = m_field->text().trimmed();
    if (text.isEmpty()) {
        hideList();
        return;
    }
    const auto message = [this](const QString& line) {
        auto* item = new QListWidgetItem(line, m_list);
        item->setFlags(Qt::NoItemFlags);
    };
    if (!m_finder) {
        message(tr("The map is still loading…"));
    } else {
        m_matches = m_finder->find(text, m_position);
        if (m_matches.isEmpty())
            message(tr("No place found"));
        const LocalFormat format{QLocale()};
        for (const PlaceFinder::Entry& entry : std::as_const(m_matches)) {
            auto* item = new QListWidgetItem(entry.place.name.text(m_language), m_list);
            GeoPoint here = m_position;
            here.altitudeM = 0.0;
            item->setData(DetailsRole, detailsOf(entry));
            item->setData(DistanceRole, format.distance(Wgs84::chordDistanceM(here, entry.place.position)));
        }
        if (!m_matches.isEmpty())
            m_list->setCurrentRow(0);
    }
    showList();
}

QString PlaceSearch::detailsOf(const PlaceFinder::Entry& entry) const
{
    const QString category = categoryName(entry.category);
    const Place* district = m_finder->districtAt(entry.place.position);
    const QString where = district ? district->name.text(m_language) : QString();
    if (where.isEmpty() || where == entry.place.name.text(m_language))
        return category;
    return category.isEmpty() ? where : category + QStringLiteral(" · ") + where;
}

void PlaceSearch::choose(int row)
{
    if (row < 0 || row >= m_matches.size())
        return;
    const Place place = m_matches[row].place;
    m_chosen = place;
    setText(place.name.text(m_language));
    hideList();
    emit finished();
    emit placeChosen(place);
}

void PlaceSearch::showList()
{
    m_list->show();
    setArea(m_area);
    raise();
}

void PlaceSearch::hideList()
{
    m_delay.stop();
    m_matches.clear();
    m_list->clear();
    m_list->hide();
    setArea(m_area);
}

bool PlaceSearch::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != m_field)
        return QWidget::eventFilter(watched, event);
    if (event->type() == QEvent::FocusOut)
        hideList();
    if (event->type() != QEvent::KeyPress)
        return false;
    switch (static_cast<QKeyEvent*>(event)->key()) {
    case Qt::Key_Escape:
        if (m_chosen)
            setText(m_chosen->name.text(m_language)); // forget the unfinished search
        hideList();
        emit finished();
        return true;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (m_delay.isActive() || m_list->isHidden())
            search(); // Enter came faster than the list
        choose(m_list->currentRow());
        return true;
    case Qt::Key_Up:
    case Qt::Key_Down: {
        const int step = static_cast<QKeyEvent*>(event)->key() == Qt::Key_Up ? -1 : 1;
        if (m_list->isHidden())
            search();
        else if (const auto count = static_cast<int>(m_matches.size()); count > 0)
            m_list->setCurrentRow((m_list->currentRow() + step + count) % count);
        return true;
    }
    case Qt::Key_PageUp: // these would fly the glider
    case Qt::Key_PageDown:
        return true;
    default:
        return false;
    }
}

void PlaceSearch::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange)
        retranslate();
    QWidget::changeEvent(event);
}

void PlaceSearch::resizeEvent(QResizeEvent*)
{
    m_field->setGeometry(0, 0, width(), BarHeight);
    m_list->setGeometry(0, BarHeight + Gap, width(), std::max(0, height() - BarHeight - Gap));
}

void PlaceSearch::wheelEvent(QWheelEvent* event)
{
    event->accept(); // the list ends here; the map must not zoom under it
}

void PlaceSearch::retranslate()
{
    m_field->setPlaceholderText(tr("Search for a place"));
    m_field->setAccessibleName(tr("Search for a place"));
}

QString PlaceSearch::categoryName(PlaceFinder::Category category)
{
    using Category = PlaceFinder::Category;
    switch (category) {
    case Category::City:
        return tr("Town");
    case Category::District:
        return tr("District");
    case Category::Peak:
        return tr("Mountain");
    case Category::Sight:
        return tr("Sight");
    case Category::Park:
        return tr("Park");
    case Category::Street:
        return tr("Street");
    case Category::Station:
        return tr("Station");
    case Category::Culture:
        return tr("Culture");
    case Category::Education:
        return tr("Education");
    case Category::Health:
        return tr("Health");
    case Category::Hotel:
        return tr("Hotel");
    case Category::Food:
        return tr("Food and drink");
    case Category::Shop:
        return tr("Shop");
    case Category::Worship:
        return tr("Place of worship");
    case Category::Sport:
        return tr("Sport");
    case Category::Office:
        return tr("Office");
    case Category::Housing:
        return tr("Housing");
    case Category::Water:
        return tr("Water");
    case Category::Other:
        break;
    }
    return {};
}

} // namespace TerraGlide
