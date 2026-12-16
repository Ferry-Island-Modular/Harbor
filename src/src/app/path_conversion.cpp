#include "app/path_conversion.h"

#include <QDir>

namespace fim::app {

std::filesystem::path PathFromQString(const QString& path) {
    return std::filesystem::path(QDir::toNativeSeparators(path).toStdU16String());
}

QString QStringFromPath(const std::filesystem::path& path) {
    return QDir::fromNativeSeparators(QString::fromStdU16String(path.u16string()));
}

}  // namespace fim::app
