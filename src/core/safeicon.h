// SPDX-License-Identifier: MIT
#pragma once
#include <QIcon>
#include <QString>

namespace SafeIcon {
// Decode only regular, bounded local images. Never pass remote URLs or special
// files to a decoder, and retain only a small raster for an icon.
QIcon fromFile(const QString &path);
}
