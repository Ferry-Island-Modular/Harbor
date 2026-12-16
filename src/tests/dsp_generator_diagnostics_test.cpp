// When a generator gives up it must say why on std::cerr, which the app
// routes into its log file. A bare `false` leaves users with nothing to act
// on and us with nothing to debug.

#include <QTemporaryDir>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "dsp/serum_generator.h"
#include "dsp/single_wav_generator.h"
#include "dsp/three_wav_generator.h"
#include "dsp/wav_file.h"

namespace fs = std::filesystem;

namespace {

class CerrCapture {
public:
    CerrCapture() : previous_(std::cerr.rdbuf(buffer_.rdbuf())) {}
    ~CerrCapture() { std::cerr.rdbuf(previous_); }
    bool Contains(const std::string& text) const {
        return buffer_.str().find(text) != std::string::npos;
    }

private:
    std::ostringstream buffer_;
    std::streambuf* previous_;
};

class GeneratorDiagnosticsFixture {
protected:
    GeneratorDiagnosticsFixture() : dir_(tmp_.path().toStdString()) { REQUIRE(tmp_.isValid()); }

    fs::path WriteSine(const std::string& name, std::size_t frames) {
        const fs::path path = dir_ / name;
        drwav_data_format format = {};
        format.container = drwav_container_riff;
        format.format = DR_WAVE_FORMAT_IEEE_FLOAT;
        format.channels = 1;
        format.sampleRate = 44100;
        format.bitsPerSample = 32;
        std::vector<float> samples(frames);
        for (std::size_t i = 0; i < frames; ++i) {
            samples[i] = 0.5f * std::sin(0.05f * static_cast<float>(i));
        }
        drwav wav;
        REQUIRE(fim::dsp::OpenWavForWrite(&wav, path, format));
        drwav_write_pcm_frames(&wav, frames, samples.data());
        drwav_uninit(&wav);
        return path;
    }

    // A regular file where the output directory's parent should be, so
    // creating the output directory fails on every platform. Returns the
    // output directory and the error creating it produces.
    std::pair<fs::path, std::error_code> BlockedOutputDir() {
        std::ofstream(dir_ / "blocked") << "x";
        const fs::path out = dir_ / "blocked" / "bank";
        std::error_code ec;
        fs::create_directories(out, ec);
        REQUIRE(ec);
        return {out, ec};
    }

    QTemporaryDir tmp_;
    fs::path dir_;
};

}  // namespace

TEST_CASE_METHOD(GeneratorDiagnosticsFixture,
                 "SingleWavGenerator says the input is too short when it is",
                 "[dsp][diagnostics]") {
    const fs::path input = WriteSine("tiny_input.wav", 100);

    CerrCapture cerr;
    REQUIRE_FALSE(fim::dsp::SingleWavGenerator{}.Generate(input, dir_ / "out"));

    CHECK(cerr.Contains("tiny_input.wav"));
    CHECK(cerr.Contains("too short"));
}

TEST_CASE_METHOD(GeneratorDiagnosticsFixture,
                 "SingleWavGenerator reports why it cannot create the output directory",
                 "[dsp][diagnostics]") {
    const fs::path input = WriteSine("input.wav", 44100);
    const auto [out, expected] = BlockedOutputDir();

    CerrCapture cerr;
    REQUIRE_FALSE(fim::dsp::SingleWavGenerator{}.Generate(input, out));

    CHECK(cerr.Contains("bank"));
    CHECK(cerr.Contains(expected.message()));
}

TEST_CASE_METHOD(GeneratorDiagnosticsFixture,
                 "SingleWavGenerator reports an input file that cannot be opened",
                 "[dsp][diagnostics]") {
    CerrCapture cerr;
    REQUIRE_FALSE(fim::dsp::SingleWavGenerator{}.Generate(dir_ / "missing.wav", dir_ / "out"));

    CHECK(cerr.Contains("missing.wav"));
}

TEST_CASE_METHOD(GeneratorDiagnosticsFixture,
                 "SerumGenerator says when the input is not a whole number of frames",
                 "[dsp][diagnostics]") {
    const fs::path input = WriteSine("ragged_serum.wav", 2048 * 3 + 5);

    CerrCapture cerr;
    REQUIRE_FALSE(fim::dsp::SerumGenerator{}.Generate(input, dir_ / "out"));

    CHECK(cerr.Contains("ragged_serum.wav"));
    CHECK(cerr.Contains("2048"));
}

TEST_CASE_METHOD(GeneratorDiagnosticsFixture,
                 "SerumGenerator reports why it cannot create the output directory",
                 "[dsp][diagnostics]") {
    const fs::path input = WriteSine("serum.wav", 2048 * 4);
    const auto [out, expected] = BlockedOutputDir();

    CerrCapture cerr;
    REQUIRE_FALSE(fim::dsp::SerumGenerator{}.Generate(input, out));

    CHECK(cerr.Contains(expected.message()));
}

TEST_CASE_METHOD(GeneratorDiagnosticsFixture, "ThreeWavGenerator names the input that is too short",
                 "[dsp][diagnostics]") {
    const std::array<fs::path, 3> inputs = {
        WriteSine("a.wav", 44100), WriteSine("short_b.wav", 100), WriteSine("c.wav", 44100)};

    CerrCapture cerr;
    REQUIRE_FALSE(fim::dsp::ThreeWavGenerator{}.Generate(inputs, dir_ / "out"));

    CHECK(cerr.Contains("short_b.wav"));
    CHECK(cerr.Contains("too short"));
}

TEST_CASE_METHOD(GeneratorDiagnosticsFixture,
                 "ThreeWavGenerator reports why it cannot create the output directory",
                 "[dsp][diagnostics]") {
    const std::array<fs::path, 3> inputs = {WriteSine("a.wav", 44100), WriteSine("b.wav", 44100),
                                            WriteSine("c.wav", 44100)};
    const auto [out, expected] = BlockedOutputDir();

    CerrCapture cerr;
    REQUIRE_FALSE(fim::dsp::ThreeWavGenerator{}.Generate(inputs, out));

    CHECK(cerr.Contains(expected.message()));
}
