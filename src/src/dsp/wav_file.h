#pragma once

#include <filesystem>

#include "dr_wav.h"

namespace fim::dsp {

// dr_wav entry points that take a std::filesystem::path. On Windows these
// use the wide-character (_w) variants; the narrow ones decode the filename
// with the ANSI code page and cannot open paths outside it. Every dr_wav
// file open in the app goes through here.
bool OpenWavForRead(drwav* wav, const std::filesystem::path& path);
bool OpenWavForWrite(drwav* wav, const std::filesystem::path& path,
                     const drwav_data_format& format);

// Wrapper for drwav_open_file_and_read_pcm_frames_f32. Free the result with
// drwav_free(ptr, nullptr).
float* ReadWavFileF32(const std::filesystem::path& path, unsigned int* channels,
                      unsigned int* sample_rate, drwav_uint64* total_frames);

}  // namespace fim::dsp
