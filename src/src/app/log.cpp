#include "app/log.h"

#include <QDateTime>
#include <QDir>
#include <QStandardPaths>
#include <atomic>
#include <iostream>
#include <string>

namespace fim::app {

namespace {

std::atomic<LogFile*> g_capture_target{nullptr};
std::streambuf* g_original_cerr = nullptr;

const char* LevelName(QtMsgType type) {
    switch (type) {
        case QtDebugMsg:
            return "debug";
        case QtInfoMsg:
            return "info";
        case QtWarningMsg:
            return "warning";
        case QtCriticalMsg:
            return "critical";
        case QtFatalMsg:
            return "fatal";
    }
    return "unknown";
}

void EchoToStderr(const QString& line) {
    if (g_original_cerr != nullptr) {
        const QByteArray bytes = line.toUtf8() + '\n';
        g_original_cerr->sputn(bytes.constData(), bytes.size());
        g_original_cerr->pubsync();
    }
}

void QtMessageToLog(QtMsgType type, const QMessageLogContext& /*context*/, const QString& msg) {
    const QString line = QString("[%1] %2").arg(LevelName(type), msg);
    if (LogFile* log = g_capture_target.load()) {
        log->Append(line);
    }
    EchoToStderr(line);
}

}  // namespace

LogFile::LogFile(const QString& path, qint64 max_bytes) : path_(path), max_bytes_(max_bytes) {
    QDir().mkpath(QFileInfo(path_).absolutePath());
    std::lock_guard lock(mutex_);
    OpenLocked();
}

QString LogFile::Path() const {
    return path_;
}

void LogFile::Append(const QString& message) {
    const QByteArray line =
        (QDateTime::currentDateTime().toString(Qt::ISODateWithMs) + ' ' + message + '\n').toUtf8();

    std::lock_guard lock(mutex_);
    if (file_.isOpen() && file_.size() > 0 && file_.size() + line.size() > max_bytes_) {
        RotateLocked();
    }
    if (!file_.isOpen()) {
        return;
    }
    file_.write(line);
    file_.flush();
}

void LogFile::OpenLocked() {
    file_.setFileName(path_);
    // Failing to open is not fatal: the app must keep working without a log.
    (void)file_.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
}

void LogFile::RotateLocked() {
    file_.close();
    const QString backup = path_ + ".1";
    QFile::remove(backup);
    QFile::rename(path_, backup);
    OpenLocked();
}

// Collects characters written to std::cerr and forwards each completed
// line (and any trailing partial line, at destruction) to the log.
class LogCapture::LineBuffer : public std::streambuf {
public:
    explicit LineBuffer(LogFile* log) : log_(log) {}

    ~LineBuffer() override { FlushPending(); }

protected:
    int_type overflow(int_type ch) override {
        if (traits_type::eq_int_type(ch, traits_type::eof())) {
            return traits_type::not_eof(ch);
        }
        std::lock_guard lock(mutex_);
        if (traits_type::to_char_type(ch) == '\n') {
            EmitLocked();
        } else {
            pending_.push_back(traits_type::to_char_type(ch));
        }
        return ch;
    }

private:
    void FlushPending() {
        std::lock_guard lock(mutex_);
        if (!pending_.empty()) {
            EmitLocked();
        }
    }

    void EmitLocked() {
        const QString line = QString::fromStdString(pending_);
        pending_.clear();
        log_->Append(line);
        EchoToStderr(line);
    }

    LogFile* const log_;
    std::mutex mutex_;
    std::string pending_;
};

LogCapture::LogCapture(LogFile* log) : cerr_buffer_(std::make_unique<LineBuffer>(log)) {
    g_capture_target.store(log);
    original_cerr_ = std::cerr.rdbuf(cerr_buffer_.get());
    g_original_cerr = original_cerr_;
    previous_handler_ = qInstallMessageHandler(QtMessageToLog);
}

LogCapture::~LogCapture() {
    qInstallMessageHandler(previous_handler_);
    std::cerr.rdbuf(original_cerr_);
    cerr_buffer_.reset();  // flushes any partial line while the log is still set
    g_original_cerr = nullptr;
    g_capture_target.store(nullptr);
}

QString DefaultLogDirectory() {
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
        .filePath("logs");
}

}  // namespace fim::app
