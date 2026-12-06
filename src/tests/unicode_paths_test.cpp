// Paths containing characters outside the Windows ANSI code page must work
// end to end. On Windows, std::filesystem::path(std::string) and the narrow
// dr_wav entry points interpret bytes in the ANSI code page, so a UTF-8
// string such as "波Ω" names a different (nonexistent) file. These tests
// only catch that on Windows CI; on POSIX narrow strings are already UTF-8.

#include <QFile>
#include <QString>
#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <filesystem>
#include <vector>

#include "app/path_conversion.h"
#include "app/services/export_writer.h"
#include "dsp/wav_file.h"
#include "dsp/wav_loader.h"
#include "engine/wav_loader.h"
#include "engine/wavetable_bank.h"

namespace fs = std::filesystem;

namespace {

// "波" and "Ω" are not in Windows-1252, the code page of the CI runners.
const QString kNonAsciiName = QString::fromUtf8(u8"harbor_波Ω");

void WriteMonoPcm16(const fs::path& path, std::size_t frames, std::int16_t value) {
    drwav_data_format format = {};
    format.container = drwav_container_riff;
    format.format = DR_WAVE_FORMAT_PCM;
    format.channels = 1;
    format.sampleRate = 44100;
    format.bitsPerSample = 16;
    drwav wav;
    REQUIRE(fim::dsp::OpenWavForWrite(&wav, path, format));
    const std::vector<std::int16_t> samples(frames, value);
    REQUIRE(drwav_write_pcm_frames(&wav, samples.size(), samples.data()) == frames);
    drwav_uninit(&wav);
}

class NonAsciiDirFixture {
protected:
    NonAsciiDirFixture() {
        REQUIRE(tmp_.isValid());
        qdir_ = tmp_.path() + "/" + kNonAsciiName;
        dir_ = fim::app::PathFromQString(qdir_);
        fs::create_directories(dir_);
    }

    QTemporaryDir tmp_;
    QString qdir_;
    fs::path dir_;
};

}  // namespace

TEST_CASE_METHOD(NonAsciiDirFixture, "PathFromQString names the same file Qt does",
                 "[unicode_paths]") {
    const QString qfile = qdir_ + "/marker.txt";
    QFile file(qfile);
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.close();

    CHECK(fs::exists(fim::app::PathFromQString(qfile)));
}

TEST_CASE_METHOD(NonAsciiDirFixture, "QStringFromPath round-trips a non-ASCII path",
                 "[unicode_paths]") {
    const fs::path path = dir_ / "marker.txt";
    CHECK(fim::app::QStringFromPath(path) == qdir_ + "/marker.txt");
}

TEST_CASE_METHOD(NonAsciiDirFixture, "dsp::LoadWav reads a file in a non-ASCII directory",
                 "[unicode_paths]") {
    const fs::path path = dir_ / "input.wav";
    WriteMonoPcm16(path, 100, 16384);

    const auto loaded = fim::dsp::LoadWav(path, /*normalize=*/false);
    REQUIRE(loaded.has_value());
    CHECK(loaded->samples.size() == 100);
}

TEST_CASE_METHOD(NonAsciiDirFixture, "engine::LoadWavMono reads a file in a non-ASCII directory",
                 "[unicode_paths]") {
    const fs::path path = dir_ / "page.wav";
    WriteMonoPcm16(path, 100, 16384);

    const auto loaded = fim::engine::LoadWavMono(path);
    REQUIRE(loaded.has_value());
    CHECK(loaded->size() == 100);
}

TEST_CASE_METHOD(NonAsciiDirFixture, "WavetableBank::Load reads a bank in a non-ASCII directory",
                 "[unicode_paths]") {
    for (int page = 1; page <= 8; ++page) {
        WriteMonoPcm16(dir_ / (std::to_string(page) + ".wav"), 2048 * 64, 8192);
    }

    CHECK(fim::engine::WavetableBank::Load(dir_) != nullptr);
}

TEST_CASE_METHOD(NonAsciiDirFixture, "WriteBankToExportDir handles non-ASCII source and dest",
                 "[unicode_paths]") {
    const fs::path src = dir_ / "src";
    fs::create_directories(src);
    for (int page = 1; page <= 8; ++page) {
        WriteMonoPcm16(src / (std::to_string(page) + ".wav"), 2048 * 64, 8192);
    }

    const QString qdest = qdir_ + "/dest";
    REQUIRE(fim::app::WriteBankToExportDir(qdir_ + "/src", qdest, 256));

    const fs::path dest = dir_ / "dest";
    for (int page = 1; page <= 8; ++page) {
        drwav wav;
        REQUIRE(fim::dsp::OpenWavForRead(&wav, dest / (std::to_string(page) + ".wav")));
        CHECK(wav.totalPCMFrameCount == 256 * 64);
        drwav_uninit(&wav);
    }
}
