add_executable(fim-tests
    smoke_test.cpp
    wav_loader_test.cpp
    wavetable_bank_test.cpp
    wavetable_voice_test.cpp
    realtime_audio_engine_test.cpp
    settings_test.cpp
    dsp_window_test.cpp
    dsp_wav_loader_test.cpp
    dsp_real_fft_test.cpp
    dsp_stft_test.cpp
    dsp_fft_resampler_test.cpp
    dsp_spectral_modifier_test.cpp
    dsp_source_frame_selector_test.cpp
    dsp_cycle_extractor_test.cpp
    dsp_post_effects_test.cpp
    dsp_generator_contract_test.cpp
    dsp_serum_loader_test.cpp
    dsp_serum_morpher_test.cpp
    dsp_resample_test.cpp
    app_export_writer_test.cpp
    unicode_paths_test.cpp
    app_log_test.cpp
    app_generate_service_test.cpp
    dsp_generator_diagnostics_test.cpp
    ../src/engine/single_header_impls.cpp
    ../src/engine/wav_loader.cpp
    ../src/engine/wavetable_bank.cpp
    ../src/engine/wavetable_voice.cpp
    ../src/engine/realtime_audio_engine.cpp
    ../src/app/settings.cpp
    ../src/app/path_conversion.cpp
    ../src/app/log.cpp
    ../src/dsp/window.cpp
    ../src/dsp/wav_loader.cpp
    ../src/dsp/wav_file.cpp
    ../src/dsp/resample.cpp
    ../src/app/services/export_writer.cpp
    ../src/app/services/generate_service_base.cpp
    ../src/dsp/real_fft.cpp
    ../src/dsp/stft.cpp
    ../src/dsp/fft_resampler.cpp
    ../src/dsp/spectral_modifier.cpp
    ../src/dsp/source_frame_selector.cpp
    ../src/dsp/cycle_extractor.cpp
    ../src/dsp/post_effects.cpp
    ../src/dsp/serum_loader.cpp
    ../src/dsp/serum_morpher.cpp
    ../src/dsp/serum_generator.cpp
    ../src/dsp/three_wav_generator.cpp
    ../src/dsp/single_wav_generator.cpp
)

target_include_directories(fim-tests PRIVATE
    ../src
)

target_link_libraries(fim-tests PRIVATE
    Catch2::Catch2WithMain
    Qt6::Core
    fourseas_engine
    pffft
    miniaudio_headers
    dr_wav_headers
    SampleRate::samplerate
)

# AUTOMOC is needed for GenerateServiceBase, the one Q_OBJECT under test.
set_target_properties(fim-tests PROPERTIES AUTOMOC ON AUTORCC OFF AUTOUIC OFF)

include(Catch)
catch_discover_tests(fim-tests)

# Widget-level tests. These need a QApplication and the compiled style sheet,
# so they live in their own executable with its own main().
add_executable(fim-ui-tests
    ui/ui_test_main.cpp
    ui/message_box_test.cpp
    ../src/ui/theme.cpp
)

target_include_directories(fim-ui-tests PRIVATE
    ../src
)

target_link_libraries(fim-ui-tests PRIVATE
    Catch2::Catch2
    Qt6::Widgets
)

qt_add_resources(fim-ui-tests "ui_test_styles"
    PREFIX "/"
    BASE   "${CMAKE_BINARY_DIR}/generated"
    FILES  "${QSS_OUTPUT}"
)
qt_add_resources(fim-ui-tests "ui_test_fonts"
    PREFIX "/fonts"
    BASE   "${CMAKE_SOURCE_DIR}/resources/fonts"
    FILES  "${CMAKE_SOURCE_DIR}/resources/fonts/InterVariable.ttf"
)
add_dependencies(fim-ui-tests transpile_qss)

catch_discover_tests(fim-ui-tests)
