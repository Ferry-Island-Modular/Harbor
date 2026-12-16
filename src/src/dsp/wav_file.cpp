#include "dsp/wav_file.h"

#include <cerrno>
#include <iostream>
#include <system_error>

#include "dsp/path_utf8.h"

namespace fim::dsp {

namespace {

// dr_wav reports only success or failure; the C runtime's errno from the
// underlying fopen carries the reason (permission denied, no such file...).
void ReportOpenFailure(const char* action, const std::filesystem::path& path, int error) {
    std::cerr << "Cannot open " << PathToUtf8(path) << " for " << action;
    if (error != 0) {
        std::cerr << ": " << std::generic_category().message(error);
    }
    std::cerr << "\n";
}

}  // namespace

bool OpenWavForRead(drwav* wav, const std::filesystem::path& path) {
    errno = 0;
#ifdef _WIN32
    const bool ok = drwav_init_file_w(wav, path.c_str(), nullptr) == DRWAV_TRUE;
#else
    const bool ok = drwav_init_file(wav, path.c_str(), nullptr) == DRWAV_TRUE;
#endif
    if (!ok) {
        ReportOpenFailure("reading", path, errno);
    }
    return ok;
}

bool OpenWavForWrite(drwav* wav, const std::filesystem::path& path,
                     const drwav_data_format& format) {
    errno = 0;
#ifdef _WIN32
    const bool ok = drwav_init_file_write_w(wav, path.c_str(), &format, nullptr) == DRWAV_TRUE;
#else
    const bool ok = drwav_init_file_write(wav, path.c_str(), &format, nullptr) == DRWAV_TRUE;
#endif
    if (!ok) {
        ReportOpenFailure("writing", path, errno);
    }
    return ok;
}

float* ReadWavFileF32(const std::filesystem::path& path, unsigned int* channels,
                      unsigned int* sample_rate, drwav_uint64* total_frames) {
    errno = 0;
#ifdef _WIN32
    float* samples = drwav_open_file_and_read_pcm_frames_f32_w(path.c_str(), channels, sample_rate,
                                                               total_frames, nullptr);
#else
    float* samples = drwav_open_file_and_read_pcm_frames_f32(path.c_str(), channels, sample_rate,
                                                             total_frames, nullptr);
#endif
    if (samples == nullptr) {
        ReportOpenFailure("reading", path, errno);
    }
    return samples;
}

}  // namespace fim::dsp
