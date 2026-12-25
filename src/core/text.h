// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QString>
#include <QStringList>

// Funções puras de texto, sem estado e fáceis de testar.
namespace Text {

// Minúsculas e sem acentos: "Configuração" -> "configuracao"
QString normalized(const QString &text);

// O que a pesquisa conhece de um aplicativo (já normalizado)
struct AppText {
    QString name;
    QString generic;
    QStringList keywords;
    QString command;
};

// Quanto o aplicativo combina com a pesquisa (0 = não combina). Todas as palavras digitadas
// precisam ser encontradas; o começo do nome vale mais do que o meio, e o nome mais do que o resto.
int matchScore(const QStringList &words, const AppText &app);

// Texto de notificação sem marcação: tira as etiquetas (<b>, <a>…) e traduz as entidades (&amp;).
// Nada é interpretado como HTML, e textos muito longos são cortados.
QString plain(const QString &markup, int maxLength = 600);

}
