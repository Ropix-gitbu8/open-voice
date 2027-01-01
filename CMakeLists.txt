cmake_minimum_required(VERSION 3.25.0)

project(OpenVoice
    VERSION 1.0.0
    DESCRIPTION "Open Voice VST3 noise cleanup"
)

set(vst3sdk_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/vst3sdk")
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VSTGUI_SUPPORT OFF CACHE BOOL "" FORCE)
set(SMTG_CREATE_PLUGIN_LINK OFF CACHE BOOL "" FORCE)
set(SMTG_RUN_VST_VALIDATOR OFF CACHE BOOL "" FORCE)

add_subdirectory(${vst3sdk_SOURCE_DIR} ${PROJECT_BINARY_DIR}/vst3sdk)
smtg_enable_vst3_sdk()

set(RNNOISE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/rnnoise")

set(rnnoise_sources
    ${RNNOISE_DIR}/src/denoise.c
    ${RNNOISE_DIR}/src/rnn.c
    ${RNNOISE_DIR}/src/pitch.c
    ${RNNOISE_DIR}/src/kiss_fft.c
    ${RNNOISE_DIR}/src/celt_lpc.c
    ${RNNOISE_DIR}/src/nnet.c
    ${RNNOISE_DIR}/src/nnet_default.c
    ${RNNOISE_DIR}/src/parse_lpcnet_weights.c
    ${RNNOISE_DIR}/src/rnnoise_data.c
    ${RNNOISE_DIR}/src/rnnoise_tables.c
)

set(voicefocus_sources
    source/voicefocus_cids.h
    source/voicefocus_ids.h
    source/version.h
    source/voice_engine.h
    source/voice_engine.cpp
    source/voicefocus_processor.h
    source/voicefocus_processor.cpp
    source/voicefocus_controller.h
    source/voicefocus_controller.cpp
    source/voicefocus_view.h
    source/voicefocus_view.cpp
    source/voicefocus_entry.cpp
    ${rnnoise_sources}
)

smtg_add_vst3plugin(OpenVoice PACKAGE_NAME "OpenVoice" SOURCES_LIST ${voicefocus_sources})
smtg_target_configure_version_file(OpenVoice)

target_include_directories(OpenVoice
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/source
        ${RNNOISE_DIR}/include
        ${RNNOISE_DIR}/src
)

target_compile_features(OpenVoice PUBLIC cxx_std_17)

target_compile_definitions(OpenVoice
    PRIVATE
        _USE_MATH_DEFINES
)

if(MINGW)
    target_compile_options(OpenVoice PRIVATE -O2 -Wno-multichar -msse4.1)
    set_source_files_properties(${RNNOISE_DIR}/src/rnnoise_data.c PROPERTIES COMPILE_FLAGS "-O0")
    target_link_libraries(OpenVoice PRIVATE sdk user32 gdi32 msimg32)
    target_link_options(OpenVoice PRIVATE -static -static-libgcc -static-libstdc++)
else()
    target_link_libraries(OpenVoice PRIVATE sdk)
endif()

if(SMTG_WIN)
    target_sources(OpenVoice PRIVATE resource/win32resource.rc)
endif()
