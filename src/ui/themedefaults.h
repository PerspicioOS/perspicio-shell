// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QString>

// Tema para quem nunca abriu o Plasma. No primeiro login, o startplasma copia as cores, os ícones e
// o cursor do tema do sistema para ~/.config/kdedefaults. Aqui o mesmo é feito, mas numa pasta
// temporária da sessão, sem criar nada na configuração do usuário.
namespace ThemeDefaults {
// Escreve em "folder" os padrões do tema global atual. Falso se não havia nada a fazer.
bool prepare(const QString &folder);
}
