# MIT-licensed upstream Mutable Instruments Plaits & Rings DSP subset (stmlib + plaits + rings).

add_library(mutable_dsp STATIC
    stmlib/dsp/atan.cc
    stmlib/dsp/units.cc
    stmlib/utils/random.cc
    plaits/resources.cc
    plaits/dsp/chords/chord_bank.cc
    plaits/dsp/engine/virtual_analog_engine.cc
    plaits/dsp/engine/wavetable_engine.cc
    plaits/dsp/engine/additive_engine.cc
    plaits/dsp/engine/grain_engine.cc
    plaits/dsp/engine/swarm_engine.cc
    plaits/dsp/engine/noise_engine.cc
    plaits/dsp/engine/particle_engine.cc
    plaits/dsp/engine2/string_machine_engine.cc
    rings/resources.cc
    rings/dsp/string.cc
    rings/dsp/part.cc
    rings/dsp/resonator.cc
    rings/dsp/fm_voice.cc
)

target_include_directories(mutable_dsp
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_compile_definitions(mutable_dsp
    PUBLIC
        TEST=1
)

target_compile_features(mutable_dsp
    PRIVATE
        cxx_std_17
)

set_target_properties(mutable_dsp PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)

if (MSVC)
    target_compile_options(mutable_dsp PRIVATE /W0)
else()
    target_compile_options(mutable_dsp PRIVATE -w)
endif()
