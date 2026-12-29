// SPDX-License-Identifier: MIT
#include "core/safeicon.h"
#include <QFile>
#include <QBuffer>
#include <QFileInfo>
#include <QImageReader>
#include <QPixmap>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

QIcon SafeIcon::fromFile(const QString &path)
{
    if (!path.startsWith(u'/') || path.size() > 4096 || path.contains(QChar(u'\0')))
        return {};
    const QString canonical = QFileInfo(path).canonicalFilePath();
    if (canonical.isEmpty() || !QFileInfo(canonical).isFile())
        return {};
    const int fd = ::open(QFile::encodeName(canonical).constData(), O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW);
    if (fd < 0)
        return {};
    struct stat info {};
    if (::fstat(fd, &info) < 0 || !S_ISREG(info.st_mode) || info.st_size <= 0 || info.st_size > 4 * 1024 * 1024) {
        ::close(fd);
        return {};
    }
    QFile file;
    if (!file.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        ::close(fd);
        return {};
    }
    // Bounded snapshot also prevents a concurrently growing file from evading the byte limit.
    const QByteArray bytes = file.read(4 * 1024 * 1024 + 1);
    if (bytes.size() > 4 * 1024 * 1024)
        return {};
    QBuffer buffer;
    buffer.setData(bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    const QSize size = reader.size();
    if (!size.isValid() || size.width() > 4096 || size.height() > 4096)
        return {};
    if (size.width() > 256 || size.height() > 256)
        reader.setScaledSize(size.scaled(256, 256, Qt::KeepAspectRatio));
    QImage image = reader.read();
    if (image.isNull() || image.width() > 256 || image.height() > 256)
        return {};
    return QIcon(QPixmap::fromImage(image));
}
