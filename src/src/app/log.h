#pragma once

#include <QFile>
#include <QString>
#include <QtLogging>
#include <memory>
#include <mutex>
#include <streambuf>

namespace fim::app {

// Append-only, thread-safe text log with a single rotated backup. Each
// Append() writes one line prefixed with a local ISO-8601 timestamp. When a
// line would push the file past max_bytes, the file is renamed to
// "<path>.1" (replacing any previous backup) and a fresh file is started.
class LogFile {
public:
    LogFile(const QString& path, qint64 max_bytes);

    void Append(const QString& message);
    QString Path() const;

private:
    void OpenLocked();
    void RotateLocked();

    const QString path_;
    const qint64 max_bytes_;
    std::mutex mutex_;
    QFile file_;
};

// Routes the process's diagnostics into a LogFile for its lifetime: Qt
// messages (qDebug, qWarning, ...) through qInstallMessageHandler, and
// std::cerr, which the DSP and engine layers write to, by swapping its
// stream buffer. Messages are still echoed to the original stderr. Restores
// both on destruction. At most one LogCapture may be alive at a time.
class LogCapture {
public:
    explicit LogCapture(LogFile* log);
    ~LogCapture();

    LogCapture(const LogCapture&) = delete;
    LogCapture& operator=(const LogCapture&) = delete;

private:
    class LineBuffer;

    std::unique_ptr<LineBuffer> cerr_buffer_;
    std::streambuf* original_cerr_ = nullptr;
    QtMessageHandler previous_handler_ = nullptr;
};

// Where the application log lives: <AppLocalDataLocation>/logs.
QString DefaultLogDirectory();

}  // namespace fim::app
