#pragma once

#include <QString>
#include <filesystem>

namespace fim::app {

// Lossless conversions between Qt paths and std::filesystem paths.
//
// Never go through QString::toStdString() / std::string to build a path: on
// Windows, std::filesystem::path(std::string) decodes the bytes with the
// ANSI code page rather than UTF-8, so any character outside it names a
// different, nonexistent file.
std::filesystem::path PathFromQString(const QString& path);
QString QStringFromPath(const std::filesystem::path& path);

}  // namespace fim::app
