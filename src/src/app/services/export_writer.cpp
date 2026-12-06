#include "app/services/export_writer.h"

#include <QUuid>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <system_error>
#include <vector>

#include "app/path_conversion.h"
#include "dr_wav.h"
#include "dsp/path_utf8.h"
#include "dsp/resample.h"
#include "dsp/wav_file.h"

namespace fim::app {

namespace {

constexpr int kNumPages = 8;
constexpr int kCellsPerPage = 64;
constexpr int kSourceCycleSamples = 2048;
constexpr std::uint32_t kSampleRate = 44100;

std::filesystem::path UniqueSibling(const std::filesystem::path& destination, const char* label) {
    const std::string id = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
    // Append to the path rather than via .string(): that throws on Windows
    // when the name has characters outside the ANSI code page.
    std::filesystem::path name = destination.filename();
    name += std::string(".") + label + "-" + id;
    return destination.parent_path() / name;
}

bool ReadWavMono16(const std::filesystem::path& path, std::vector<float>& out) {
    drwav wav;
    if (!fim::dsp::OpenWavForRead(&wav, path)) {
        return false;
    }
    const drwav_uint64 total_frames = wav.totalPCMFrameCount;
    const drwav_uint16 channels = wav.channels;
    std::vector<float> interleaved(total_frames * channels);
    const drwav_uint64 read = drwav_read_pcm_frames_f32(&wav, total_frames, interleaved.data());
    drwav_uninit(&wav);
    if (read != total_frames) {
        std::cerr << "Short read from " << fim::dsp::PathToUtf8(path) << ": " << read << " of "
                  << total_frames << " frames\n";
        return false;
    }
    if (channels == 1) {
        out = std::move(interleaved);
    } else {
        // Average down to mono.
        out.resize(read);
        for (drwav_uint64 i = 0; i < read; ++i) {
            float sum = 0.0f;
            for (drwav_uint16 c = 0; c < channels; ++c) {
                sum += interleaved[i * channels + c];
            }
            out[i] = sum / static_cast<float>(channels);
        }
    }
    return true;
}

bool WriteWavMono16(const std::filesystem::path& path, const std::vector<float>& samples) {
    drwav_data_format format = {};
    format.container = drwav_container_riff;
    format.format = DR_WAVE_FORMAT_PCM;
    format.channels = 1;
    format.sampleRate = kSampleRate;
    format.bitsPerSample = 16;
    drwav wav;
    if (!fim::dsp::OpenWavForWrite(&wav, path, format)) {
        return false;
    }
    std::vector<std::int16_t> int_samples(samples.size());
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const float clamped = std::max(-1.0f, std::min(1.0f, samples[i]));
        int_samples[i] = static_cast<std::int16_t>(clamped * 32767.0f);
    }
    const drwav_uint64 written =
        drwav_write_pcm_frames(&wav, int_samples.size(), int_samples.data());
    drwav_uninit(&wav);
    if (written != int_samples.size()) {
        std::cerr << "Short write to " << fim::dsp::PathToUtf8(path) << ": " << written << " of "
                  << int_samples.size() << " frames\n";
        return false;
    }
    return true;
}

void ReportError(const char* action, const std::filesystem::path& path, const std::error_code& ec) {
    std::cerr << action << " " << fim::dsp::PathToUtf8(path) << ": " << ec.message() << "\n";
}

}  // namespace

bool PublishStagedBank(const std::filesystem::path& staging,
                       const std::filesystem::path& destination) {
    if (staging.empty() || destination.empty() || destination.filename().empty()) {
        return false;
    }

    std::error_code ec;
    const auto parent = destination.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, ec);
        if (ec) {
            ReportError("Cannot create", parent, ec);
            return false;
        }
    }

    const auto backup = UniqueSibling(destination, "backup");
    const bool had_previous = std::filesystem::exists(destination, ec);
    if (ec) {
        ReportError("Cannot check", destination, ec);
        return false;
    }

    if (had_previous) {
        std::filesystem::rename(destination, backup, ec);
        if (ec) {
            ReportError("Cannot move aside", destination, ec);
            return false;
        }
    }

    std::filesystem::rename(staging, destination, ec);
    if (ec) {
        ReportError("Cannot publish into", destination, ec);
        if (had_previous) {
            std::error_code restore_ec;
            std::filesystem::rename(backup, destination, restore_ec);
        }
        return false;
    }

    if (had_previous) {
        std::filesystem::remove_all(backup, ec);
    }
    return true;
}

bool WriteBankToExportDir(const QString& source_dir, const QString& dest_dir,
                          int target_samples_per_cycle) {
    if (target_samples_per_cycle <= 0 || target_samples_per_cycle > kSourceCycleSamples) {
        std::cerr << "Unsupported export cycle length " << target_samples_per_cycle << "\n";
        return false;
    }
    const std::filesystem::path src = PathFromQString(source_dir);
    const std::filesystem::path dest = PathFromQString(dest_dir);
    if (!std::filesystem::exists(src)) {
        std::cerr << "Preview bank " << fim::dsp::PathToUtf8(src) << " does not exist\n";
        return false;
    }
    std::error_code ec;
    std::filesystem::create_directories(dest, ec);
    if (ec) {
        ReportError("Cannot create", dest, ec);
        return false;
    }

    for (int p = 1; p <= kNumPages; ++p) {
        const auto src_path = src / (std::to_string(p) + ".wav");
        const auto dest_path = dest / (std::to_string(p) + ".wav");
        if (!std::filesystem::exists(src_path)) {
            std::cerr << "Preview bank page " << fim::dsp::PathToUtf8(src_path) << " is missing\n";
            return false;
        }

        if (target_samples_per_cycle == kSourceCycleSamples) {
            // Identity copy — no resample, no quality loss.
            std::error_code copy_ec;
            std::filesystem::copy_file(src_path, dest_path,
                                       std::filesystem::copy_options::overwrite_existing, copy_ec);
            if (copy_ec) {
                ReportError("Cannot copy to", dest_path, copy_ec);
                return false;
            }
            continue;
        }

        // Read source bank, decimate per-cycle, write destination.
        std::vector<float> source_samples;
        if (!ReadWavMono16(src_path, source_samples)) {
            return false;
        }
        const std::size_t expected_source = kCellsPerPage * kSourceCycleSamples;
        if (source_samples.size() != expected_source) {
            std::cerr << "Preview bank page " << fim::dsp::PathToUtf8(src_path) << " has "
                      << source_samples.size() << " samples; expected " << expected_source << "\n";
            return false;
        }

        std::vector<float> dest_samples;
        dest_samples.reserve(kCellsPerPage * target_samples_per_cycle);
        for (int cell = 0; cell < kCellsPerPage; ++cell) {
            std::vector<float> cycle(source_samples.begin() + cell * kSourceCycleSamples,
                                     source_samples.begin() + (cell + 1) * kSourceCycleSamples);
            // Use ResampleTo with synthetic rates that produce the desired
            // ratio. e.g. 2048 -> 256 is an 8:1 downsample.
            const std::uint32_t in_rate = kSourceCycleSamples;
            const std::uint32_t out_rate = static_cast<std::uint32_t>(target_samples_per_cycle);
            auto resampled = fim::dsp::ResampleTo(cycle, in_rate, out_rate);
            // libsamplerate may produce off-by-one frames; trim or pad to
            // exactly target_samples_per_cycle.
            resampled.resize(target_samples_per_cycle, 0.0f);
            dest_samples.insert(dest_samples.end(), resampled.begin(), resampled.end());
        }

        if (!WriteWavMono16(dest_path, dest_samples)) {
            return false;
        }
    }
    return true;
}

}  // namespace fim::app
