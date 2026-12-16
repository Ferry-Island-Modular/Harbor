#include <QFile>
#include <QString>
#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <filesystem>
#include <functional>
#include <future>
#include <stdexcept>
#include <utility>

#include "app/log.h"
#include "app/services/generate_service_base.h"

namespace {

using Task = std::function<bool(const std::filesystem::path&, const std::filesystem::path&,
                                const std::function<void(int)>&)>;

// Runs a caller-supplied task in place of real DSP so failure paths can be
// driven directly.
class FakeService : public fim::app::GenerateServiceBase {
public:
    explicit FakeService(Task task) : task_(std::move(task)) {}

protected:
    GenerationTask CreateGenerationTask() const override { return task_; }

private:
    Task task_;
};

class ThrowingTaskFactoryService : public fim::app::GenerateServiceBase {
protected:
    GenerationTask CreateGenerationTask() const override {
        throw std::invalid_argument("unsupported frame size 999");
    }
};

QString ReadAll(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

class GenerateServiceFixture {
protected:
    GenerateServiceFixture() { REQUIRE(tmp_.isValid()); }

    // Runs Generate() and blocks until it reports. Returns the failure text,
    // or an empty string on success. Signals are received with a direct
    // connection, on the worker thread, so no event loop is needed.
    QString Run(fim::app::GenerateServiceBase& service) {
        service.SetInputFile(tmp_.filePath("input.wav"));
        service.SetPreviewCacheDirectory(tmp_.filePath("cache"));

        auto result = std::make_shared<std::promise<QString>>();
        QObject::connect(
            &service, &fim::app::GenerateServiceBase::generationFailed, &service,
            [result](const QString& error) { result->set_value(error); }, Qt::DirectConnection);
        QObject::connect(
            &service, &fim::app::GenerateServiceBase::generationFinished, &service,
            [result]() { result->set_value(QString()); }, Qt::DirectConnection);

        auto future = result->get_future();
        service.Generate();
        REQUIRE(future.wait_for(std::chrono::seconds(10)) == std::future_status::ready);
        return future.get();
    }

    QTemporaryDir tmp_;
};

}  // namespace

TEST_CASE_METHOD(GenerateServiceFixture,
                 "Generation failure message includes the exception's explanation",
                 "[app][generate_service]") {
    FakeService service([](const auto&, const auto&, const auto&) -> bool {
        throw std::runtime_error("input has no audio frames");
    });

    const QString error = Run(service);
    CHECK(error.contains("input has no audio frames"));
}

TEST_CASE_METHOD(GenerateServiceFixture,
                 "Failure while preparing the task includes the exception's explanation",
                 "[app][generate_service]") {
    ThrowingTaskFactoryService service;

    const QString error = Run(service);
    CHECK(error.contains("unsupported frame size 999"));
}

TEST_CASE_METHOD(GenerateServiceFixture, "Generation failures are written to the log",
                 "[app][generate_service]") {
    const QString log_path = tmp_.filePath("harbor.log");
    fim::app::LogFile log(log_path, 1024 * 1024);
    QString error;
    {
        fim::app::LogCapture capture(&log);
        FakeService service([](const auto&, const auto&, const auto&) { return false; });
        error = Run(service);
    }

    REQUIRE_FALSE(error.isEmpty());
    CHECK(ReadAll(log_path).contains(error));
}

TEST_CASE_METHOD(GenerateServiceFixture, "Export failure names the export directory",
                 "[app][generate_service]") {
    // A regular file where the export directory's parent should be cannot be
    // written into, whatever the platform or user privileges.
    const QString blocked = tmp_.filePath("blocked");
    {
        QFile file(blocked);
        REQUIRE(file.open(QIODevice::WriteOnly));
    }
    FakeService service([](const auto&, const std::filesystem::path& out, const auto&) {
        std::filesystem::create_directories(out);
        return true;
    });
    service.SetOutputDirectory(blocked + "/bank");

    CHECK(Run(service).contains(blocked + "/bank"));
}
