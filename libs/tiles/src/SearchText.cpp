// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#include "terraglide/tiles/SearchText.h"

#include <QHash>
#include <QSet>

namespace TerraGlide {

namespace {

QChar sameLetter(QChar c)
{
    switch (c.unicode()) {
    case 0x064A: // Arabic yeh, alef maksura, yeh with hamza
    case 0x0649:
    case 0x0626:
        return QChar(0x06CC);
    case 0x0643:
        return QChar(0x06A9); // Arabic kaf
    case 0x0622:              // alef with madda or hamza
    case 0x0623:
    case 0x0625:
    case 0x0671:
        return QChar(0x0627);
    case 0x0629: // teh marbuta, heh with yeh
    case 0x06C0:
        return QChar(0x0647);
    case 0x0624:
        return QChar(0x0648); // waw with hamza
    default:
        return c;
    }
}

/// Letters of all three scripts by sound. Vowels, h, v and y are missing: they are written too differently.
const QHash<char16_t, char>& sounds()
{
    static const QHash<char16_t, char> table = [] {
        QHash<char16_t, char> result;
        const auto add = [&result](char sound, QStringView letters) {
            for (const QChar c : letters)
                result.insert(c.unicode(), sound);
        };
        // Voiced and voiceless letters share a sound: Armenian names change them between the dialects.
        add('p', u"pbپبպբփ");
        add('t', u"tdتطدտդթ");
        add('k', u"kcqgکقگغկգքղ");
        add('x', u"خխ");
        add('s', u"szسصثزذضظսզ");
        add('c', u"شژչճջժշچجj"); // sh, zh, ch, j
        add('w', u"ցծձ");        // ts, dz
        add('f', u"fفֆ");
        add('l', u"lلլ");
        add('m', u"mمմ");
        add('n', u"nنն");
        add('r', u"rرրռ");
        return result;
    }();
    return table;
}

} // namespace

QString searchText(const QString& text)
{
    QString result;
    result.reserve(text.size());
    const QString decomposed = text.normalized(QString::NormalizationForm_KC).toLower();
    for (QChar c : decomposed) {
        c = sameLetter(c);
        if (c.unicode() == 0x0582 && result.endsWith(QChar(0x0565)))
            c = QChar(0x057E); // the Armenian ligature "ev" is written with another letter in capitals
        if (const QString parts = c.decomposition();
            !parts.isEmpty() && c.decompositionTag() == QChar::Canonical)
            c = parts.front(); // é = e
        if (c.isMark() || c.unicode() == 0x0640)
            continue; // vowel signs, tatweel
        if (c.isDigit())
            result += QChar(u'0' + c.digitValue());
        else if (c.isLetter())
            result += c;
        else if (c != u'\'' && c.unicode() != 0x2019 && !result.isEmpty() && !result.endsWith(u' '))
            result += u' ';
    }
    return result.trimmed();
}

QString soundOf(const QString& word)
{
    static const QHash<QString, char> pairs{{QStringLiteral("sh"), 'c'}, {QStringLiteral("ch"), 'c'},
                                            {QStringLiteral("zh"), 'c'}, {QStringLiteral("kh"), 'x'},
                                            {QStringLiteral("gh"), 'k'}, {QStringLiteral("ph"), 'f'},
                                            {QStringLiteral("ts"), 'w'}, {QStringLiteral("tz"), 'w'},
                                            {QStringLiteral("dz"), 'w'}, {QStringLiteral("تس"), 'w'}};
    QString result;
    const auto add = [&result](QChar sound) {
        if (!result.endsWith(sound))
            result += sound;
    };
    for (qsizetype i = 0; i < word.size(); ++i) {
        if (const auto pair = pairs.constFind(word.mid(i, 2)); pair != pairs.constEnd()) {
            add(QLatin1Char(*pair));
            ++i;
        } else if (word[i] == u'x') {
            add(u'k');
            add(u's');
        } else if (word[i] == u'c' && i + 1 < word.size() && QStringLiteral("eiy").contains(word[i + 1])) {
            add(u's');
        } else if (const auto sound = sounds().constFind(word[i].unicode()); sound != sounds().constEnd()) {
            add(QLatin1Char(*sound));
        } else if (word[i].isDigit()) {
            result += word[i];
        } else if (i == 0) {
            result += u'a'; // that a word starts with a vowel is worth knowing
        }
    }
    return result;
}

QString withoutKindWords(const QString& searchText)
{
    static const QSet<QString> kinds = [] {
        QSet<QString> result;
        for (const char16_t* word :
             {u"street",  u"st",       u"avenue",     u"ave",      u"road",   u"boulevard", u"blvd",
              u"square",  u"highway",  u"expressway", u"alley",    u"lane",   u"park",      u"tower",
              u"bridge",  u"the",      u"of",         u"خیابان",   u"میدان",  u"بلوار",     u"کوچه",
              u"بزرگراه", u"اتوبان",   u"پارک",       u"بوستان",   u"برج",    u"پل",        u"փողոց",
              u"պողոտա",  u"հրապարակ", u"այգի",       u"զբոսայգի", u"խճուղի", u"նրբանցք",   u"կամուրջ"})
            result.insert(QString::fromUtf16(word));
        return result;
    }();
    QStringList result = searchText.split(u' ', Qt::SkipEmptyParts);
    result.removeIf([](const QString& word) { return kinds.contains(word); });
    return result.join(u' ');
}

QString soundsOf(const QString& searchText)
{
    QStringList result;
    for (const QString& word : withoutKindWords(searchText).split(u' ', Qt::SkipEmptyParts)) {
        if (const QString sound = soundOf(word); !sound.isEmpty())
            result.append(sound);
    }
    return result.join(u' ');
}

} // namespace TerraGlide
