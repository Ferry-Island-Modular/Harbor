#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QtLogging>
#include <catch2/catch_test_macros.hpp>
#include <iostream>
#include <thread>
#include <vector>

#include "app/log.h"

namespace {

QString ReadAll(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

QStringList ReadLines(const QString& path) {
    return ReadAll(path).split('\n', Qt::SkipEmptyParts);
}

class LogFixture {
protected:
    LogFixture() {
        REQUIRE(tmp_.isValid());
        path_ = tmp_.filePath("harbor.log");
    }

    QTemporaryDir tmp_;
    QString path_;
};

}  // namespace

TEST_CASE_METHOD(LogFixture, "LogFile appends each message as its own line", "[app][log]") {
    fim::app::LogFile log(path_, /*max_bytes=*/1024 * 1024);
    log.Append("first");
    log.Append("second");

    const QStringList lines = ReadLines(path_);
    REQUIRE(lines.size() == 2);
    CHECK(lines[0].endsWith(" first"));
    CHECK(lines[1].endsWith(" second"));
}

TEST_CASE_METHOD(LogFixture, "LogFile prefixes lines with an ISO-8601 timestamp", "[app][log]") {
    fim::app::LogFile log(path_, 1024 * 1024);
    log.Append("hello");

    const QString line = ReadLines(path_).value(0);
    // e.g. "2026-12-07T10:15:30.123 hello"
    REQUIRE(line.size() > 24);
    CHECK(line[4] == '-');
    CHECK(line[7] == '-');
    CHECK(line[10] == 'T');
    CHECK(line[13] == ':');
}

TEST_CASE_METHOD(LogFixture, "LogFile keeps appending across instances", "[app][log]") {
    {
        fim::app::LogFile log(path_, 1024 * 1024);
        log.Append("from first run");
    }
    {
        fim::app::LogFile log(path_, 1024 * 1024);
        log.Append("from second run");
    }

    CHECK(ReadLines(path_).size() == 2);
}

TEST_CASE_METHOD(LogFixture, "LogFile rotates to a single .1 backup past max_bytes", "[app][log]") {
    fim::app::LogFile log(path_, /*max_bytes=*/200);
    for (int i = 0; i < 40; ++i) {
        log.Append(QString("line %1 padding padding").arg(i));
    }

    CHECK(QFileInfo(path_).size() <= 200);
    const QString backup = ReadAll(path_ + ".1");
    CHECK_FALSE(backup.isEmpty());
    CHECK_FALSE(QFile::exists(path_ + ".2"));
    // The newest line is in the live file; the very first was rotated away
    // entirely after more than one rotation.
    CHECK(ReadAll(path_).contains("line 39 "));
    CHECK_FALSE(ReadAll(path_).contains("line 0 "));
    CHECK_FALSE(backup.contains("line 0 "));
}

TEST_CASE_METHOD(LogFixture, "LogFile does not interleave lines written from several threads",
                 "[app][log]") {
    fim::app::LogFile log(path_, 1024 * 1024);
    constexpr int kThreads = 4;
    constexpr int kLinesEach = 200;
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&log, t]() {
            for (int i = 0; i < kLinesEach; ++i) {
                log.Append(QString("thread-%1 message-%2 end").arg(t).arg(i));
            }
        });
    }
    for (auto& thread : threads) {
        thread.join();
    }

    const QStringList lines = ReadLines(path_);
    REQUIRE(lines.size() == kThreads * kLinesEach);
    for (const QString& line : lines) {
        REQUIRE(line.endsWith(" end"));
        REQUIRE(line.count("thread-") == 1);
    }
}

TEST_CASE_METHOD(LogFixture, "LogCapture routes Qt warnings into the log", "[app][log]") {
    fim::app::LogFile log(path_, 1024 * 1024);
    {
        fim::app::LogCapture capture(&log);
        qWarning("disk is on fire");
    }

    const QString contents = ReadAll(path_);
    CHECK(contents.contains("disk is on fire"));
    CHECK(contents.contains("warning"));
}

TEST_CASE_METHOD(LogFixture, "LogCapture routes std::cerr lines into the log", "[app][log]") {
    fim::app::LogFile log(path_, 1024 * 1024);
    {
        fim::app::LogCapture capture(&log);
        std::cerr << "WavetableBank::Load: failed to read " << 42 << "\n";
        std::cerr << "partial line without newline";
    }

    const QStringList lines = ReadLines(path_);
    REQUIRE(lines.size() == 2);
    CHECK(lines[0].endsWith(" WavetableBank::Load: failed to read 42"));
    CHECK(lines[1].endsWith(" partial line without newline"));
}

TEST_CASE_METHOD(LogFixture, "LogCapture restores std::cerr and the Qt handler on destruction",
                 "[app][log]") {
    fim::app::LogFile log(path_, 1024 * 1024);
    std::streambuf* const original = std::cerr.rdbuf();
    {
        fim::app::LogCapture capture(&log);
    }

    CHECK(std::cerr.rdbuf() == original);
    qWarning("after capture ended");
    CHECK_FALSE(ReadAll(path_).contains("after capture ended"));
}
