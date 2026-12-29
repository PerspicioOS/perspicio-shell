// SPDX-License-Identifier: MIT
#pragma once
#include <QString>
#include <QStringList>

namespace SessionEnvironment {
bool save(const QString &file, const QStringList &keys);
bool restore(const QString &file);
}
