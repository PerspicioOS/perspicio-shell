// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "core/text.h"

#include <QRegularExpression>
#include <algorithm>

using namespace Qt::StringLiterals;

QString Text::normalized(const QString &text)
{
    // NFKD does not alter ASCII. Most command names and many application
    // names/keywords are ASCII, so avoid Unicode decomposition/category work.
    if (std::all_of(text.cbegin(), text.cend(), [](QChar c) { return c.unicode() < 128; }))
        return text.toLower().trimmed();

    QString decomposed = text.normalized(QString::NormalizationForm_KD).toLower();
    decomposed.removeIf([](QChar c) { return c.category() == QChar::Mark_NonSpacing; });
    return decomposed.trimmed();
}

static int fieldScore(const QString &word, const QString &field, int prefix, int wordStart, int inside)
{
    const qsizetype at = field.indexOf(word);
    if (at < 0)
        return 0;
    if (at == 0)
        return prefix;
    for (qsizetype i = at; i >= 0; i = field.indexOf(word, i + 1)) {
        if (!field.at(i - 1).isLetterOrNumber())
            return wordStart;
    }
    return inside;
}

int Text::matchScore(const QStringList &words, const AppText &app)
{
    int total = 0;
    for (const QString &word : words) {
        int best = fieldScore(word, app.name, 100, 80, 50);
        best = qMax(best, fieldScore(word, app.generic, 45, 40, 20));
        best = qMax(best, fieldScore(word, app.command, 30, 25, 0));
        for (const QString &keyword : app.keywords)
            best = qMax(best, fieldScore(word, keyword, 35, 30, 0));
        if (best == 0)
            return 0;
        total += best;
    }
    return total;
}

QString Text::plain(const QString &markup, int maxLength)
{
    QString text = markup.left(maxLength * 8);    // o que passa disso nunca seria mostrado
    static const QRegularExpression breaks(u"<\\s*(br|/p)\\s*/?\\s*>"_s, QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression tags(u"<\\s*/?\\s*(b|i|u|a|p|img|span|qt|html|body|strong|em|small|font)(\\s[^<>]*)?/?\\s*>"_s,
                                         QRegularExpression::CaseInsensitiveOption);
    text.replace(breaks, u"\n"_s);
    text.remove(tags);
    text.replace(u"&lt;"_s, u"<"_s).replace(u"&gt;"_s, u">"_s).replace(u"&quot;"_s, u"\""_s)
        .replace(u"&apos;"_s, u"'"_s).replace(u"&#39;"_s, u"'"_s).replace(u"&nbsp;"_s, u" "_s)
        .replace(u"&amp;"_s, u"&"_s);
    text = text.trimmed();
    if (text.size() > maxLength)
        text = text.left(maxLength - 1).trimmed() + u'…';
    return text;
}
