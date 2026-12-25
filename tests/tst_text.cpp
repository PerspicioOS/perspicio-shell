// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "core/text.h"

#include <QTest>

using namespace Qt::StringLiterals;

class TestText : public QObject
{
    Q_OBJECT
private slots:
    void normalizes()
    {
        QCOMPARE(Text::normalized(u"  Configuração É Ótima "_s), u"configuracao e otima"_s);
        QCOMPARE(Text::normalized(u"ÇÃO"_s), u"cao"_s);
    }

    void ranksNameFirst()
    {
        const Text::AppText firefox{u"firefox"_s, u"navegador web"_s, {u"internet"_s}, u"firefox"_s};
        const Text::AppText fine{u"fine"_s, u"gerenciador de arquivos"_s, {u"pastas"_s}, u"fine"_s};
        QVERIFY(Text::matchScore({u"fi"_s}, firefox) > 0);
        QVERIFY(Text::matchScore({u"fine"_s}, firefox) == 0);
        QVERIFY(Text::matchScore({u"arquivos"_s}, fine) > 0);
        QVERIFY(Text::matchScore({u"fine"_s}, fine) > Text::matchScore({u"pastas"_s}, fine));
        QVERIFY(Text::matchScore({u"internet"_s}, firefox) > 0);
        // Todas as palavras precisam combinar, em qualquer ordem
        QVERIFY(Text::matchScore({u"web"_s, u"fire"_s}, firefox) > 0);
        QCOMPARE(Text::matchScore({u"web"_s, u"arquivos"_s}, firefox), 0);
    }

    void prefersPrefixThenWordStart()
    {
        const auto score = [](const QString &name) { return Text::matchScore({u"doc"_s}, {name, {}, {}, {}}); };
        QVERIFY(score(u"documentos"_s) > score(u"meus documentos"_s));
        QVERIFY(score(u"meus documentos"_s) > score(u"addoc"_s));
        QVERIFY(score(u"addoc"_s) > 0);
        // A segunda ocorrência está no começo de uma palavra
        QCOMPARE(score(u"addoc doc"_s), score(u"meus documentos"_s));
    }

    void stripsNotificationMarkup()
    {
        QCOMPARE(Text::plain(u"<b>Oi</b> &amp; <a href=\"http://x\">tchau</a>"_s), u"Oi & tchau"_s);
        QCOMPARE(Text::plain(u"1 < 2 e 3 > 2"_s), u"1 < 2 e 3 > 2"_s);
        QCOMPARE(Text::plain(u"a<br/>b"_s), u"a\nb"_s);
        QCOMPARE(Text::plain(u"&amp;lt;b&amp;gt;"_s), u"&lt;b&gt;"_s);    // traduz uma vez só
        QCOMPARE(Text::plain(u"<img src=\"http://rastreador/x.png\">texto"_s), u"texto"_s);
        QCOMPARE(Text::plain(QString(5000, u'x'), 100).size(), 100);
    }
};

QTEST_GUILESS_MAIN(TestText)
#include "tst_text.moc"
