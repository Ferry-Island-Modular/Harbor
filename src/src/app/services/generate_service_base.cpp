#include "app/services/generate_service_base.h"

#include <QThreadPool>
#include <QtLogging>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <utility>

#include "app/path_conversion.h"
#include "app/services/export_writer.h"

namespace fim::app {

namespace {

std::filesystem::path UniqueSibling(const std::filesystem::path& destination, const char* label) {
    static std::atomic<std::uint64_t> counter{0};
    const auto id = counter.fetch_add(1, std::memory_order_relaxed);
    // Append to the path rather than via .string(): that throws on Windows
    // when the name has characters outside the ANSI code page.
    std::filesystem::path name = destination.filename();
    name += std::string(".") + label + "-" + std::to_string(id);
    return destination.parent_path() / name;
}

}  // namespace

GenerateServiceBase::GenerateServiceBase(QObject* parent) : QObject(parent) {}

GenerateServiceBase::~GenerateServiceBase() {
    // The worker only touches GenerateServiceBase after dispatch; all derived
    // state was copied into GenerationTask first. Waiting here therefore keeps
    // the base object and its signals alive until the final worker access.
    std::unique_lock lock(worker_mutex_);
    worker_finished_.wait(lock, [this]() { return !worker_active_; });
}

void GenerateServiceBase::SetInputFile(const QString& path) {
    input_file_ = path;
}

QString GenerateServiceBase::InputFile() const {
    return input_file_;
}

void GenerateServiceBase::SetOutputDirectory(const QString& path) {
    output_directory_ = path;
}

QString GenerateServiceBase::OutputDirectory() const {
    return output_directory_;
}

void GenerateServiceBase::SetPreviewCacheDirectory(const QString& path) {
    preview_cache_directory_ = path;
}

QString GenerateServiceBase::PreviewCacheDirectory() const {
    return preview_cache_directory_;
}

void GenerateServiceBase::SetSamplesPerFrame(int samples) {
    samples_per_frame_ = samples;
}

int GenerateServiceBase::SamplesPerFrame() const {
    return samples_per_frame_;
}

bool GenerateServiceBase::IsGenerating() const {
    return generating_.load(std::memory_order_relaxed);
}

void GenerateServiceBase::Generate() {
    if (generating_.exchange(true, std::memory_order_acq_rel)) {
        return;  // already running
    }

    const QString in_file = input_file_;
    const QString cache_dir = preview_cache_directory_;
    const QString user_export_dir = output_directory_;
    const int samples_per_frame = samples_per_frame_;
    GenerationTask task;
    QString prepare_error;
    try {
        task = CreateGenerationTask();
    } catch (const std::exception& e) {
        prepare_error = QString::fromUtf8(e.what());
    } catch (...) {
        prepare_error = "unknown error";
    }
    if (prepare_error.isEmpty() && (!task || cache_dir.isEmpty())) {
        prepare_error = "no generator or preview cache configured";
    }
    if (!prepare_error.isEmpty()) {
        generating_.store(false, std::memory_order_release);
        ReportFailure(QString("Unable to prepare wavetable generation: %1").arg(prepare_error));
        return;
    }

    {
        std::lock_guard lock(worker_mutex_);
        worker_active_ = true;
    }

    QThreadPool::globalInstance()->start(
        [this, task = std::move(task), in_file, cache_dir, user_export_dir, samples_per_frame]() {
            const std::filesystem::path input_path = PathFromQString(in_file);
            const std::filesystem::path cache_path = PathFromQString(cache_dir);
            const std::filesystem::path staging_path = UniqueSibling(cache_path, "staging");

            bool dsp_ok = false;
            bool publish_ok = false;
            bool export_ok = true;
            QString exception_text;

            try {
                std::error_code cleanup_ec;
                std::filesystem::remove_all(staging_path, cleanup_ec);

                dsp_ok = task(input_path, staging_path,
                              [this](int percent) { emit progressChanged(percent); });

                if (dsp_ok) {
                    publish_ok = PublishStagedBank(staging_path, cache_path);
                }

                // After successful publication, copy (and optionally
                // downsample) the bank to the user-facing export directory.
                if (dsp_ok && publish_ok && !user_export_dir.isEmpty() &&
                    user_export_dir != cache_dir) {
                    export_ok = WriteBankToExportDir(cache_dir, user_export_dir, samples_per_frame);
                }

                if (!publish_ok) {
                    std::filesystem::remove_all(staging_path, cleanup_ec);
                }
            } catch (const std::exception& e) {
                exception_text = QString::fromUtf8(e.what());
            } catch (...) {
                exception_text = "unknown error";
            }
            if (!exception_text.isEmpty()) {
                std::error_code cleanup_ec;
                std::filesystem::remove_all(staging_path, cleanup_ec);
                dsp_ok = false;
            }

            if (dsp_ok && publish_ok && export_ok) {
                qInfo("Generated wavetable bank from %s", qPrintable(in_file));
                emit generationFinished();
            } else if (!dsp_ok) {
                QString error = QString("Failed to generate wavetable bank from %1").arg(in_file);
                if (!exception_text.isEmpty()) {
                    error += ": " + exception_text;
                }
                ReportFailure(error);
            } else if (!publish_ok) {
                ReportFailure(QString("Generated bank, but failed to publish preview cache at %1")
                                  .arg(cache_dir));
            } else {
                ReportFailure(
                    QString("Generated bank, but failed to write to %1").arg(user_export_dir));
            }

            {
                std::lock_guard lock(worker_mutex_);
                // Publish availability and retire the lifetime guard together.
                // A new Generate() may win the atomic immediately afterward,
                // but it must take this mutex before marking its own worker active.
                generating_.store(false, std::memory_order_release);
                worker_active_ = false;
                worker_finished_.notify_all();
            }
        });
}

void GenerateServiceBase::ReportFailure(const QString& error) {
    qWarning("Generation failed: %s", qPrintable(error));
    emit generationFailed(error);
}

}  // namespace fim::app
