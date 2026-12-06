#include "dsp/wav_file.h"

namespace fim::dsp {

bool OpenWavForRead(drwav* wav, const std::filesystem::path& path) {
#ifdef _WIN32
    return drwav_init_file_w(wav, path.c_str(), nullptr) == DRWAV_TRUE;
#else
    return drwav_init_file(wav, path.c_str(), nullptr) == DRWAV_TRUE;
#endif
}

bool OpenWavForWrite(drwav* wav, const std::filesystem::path& path,
                     const drwav_data_format& format) {
#ifdef _WIN32
    return drwav_init_file_write_w(wav, path.c_str(), &format, nullptr) == DRWAV_TRUE;
#else
    return drwav_init_file_write(wav, path.c_str(), &format, nullptr) == DRWAV_TRUE;
#endif
}

float* ReadWavFileF32(const std::filesystem::path& path, unsigned int* channels,
                      unsigned int* sample_rate, drwav_uint64* total_frames) {
#ifdef _WIN32
    return drwav_open_file_and_read_pcm_frames_f32_w(path.c_str(), channels, sample_rate,
                                                     total_frames, nullptr);
#else
    return drwav_open_file_and_read_pcm_frames_f32(path.c_str(), channels, sample_rate,
                                                   total_frames, nullptr);
#endif
}

}  // namespace fim::dsp
