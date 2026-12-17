# SPDX-License-Identifier: Unlicense

target_sources( ${PROJECT_NAME}
    PRIVATE
        StreamWeaver.cpp
        StreamWeaver.h
        StreamWeaverFFT.cpp
        StreamWeaverFFT.h
        GrainsDatabaseResource.cpp
        GrainsDatabaseResource.h
        DroneSynthPatch.cpp
        DroneSynthPatch.h
        DroneSynthMutable.cpp
        DroneSynthMutable.h
        DroneSynthEngine.cpp
        DroneSynthEngine.h
        DroneSynthNode.cpp
        DroneSynthNode.h
        AudioEffectNode.cpp
        AudioEffectNode.h
        LazyAudioLoader.cpp
        LazyAudioLoader.h
        MusicNodes.cpp
        MusicNodes.h
        RegisterExtension.cpp
)

target_include_directories( ${PROJECT_NAME}
    PRIVATE
        "src"
)
