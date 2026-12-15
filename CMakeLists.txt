cmake_minimum_required(VERSION 3.22)

# Série espacial: lusVERB (agora), lusECHO e lusSPACE (depois), do mesmo código.
project(lusSPACE VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# O plugin roda sem instalar o Visual C++ Redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.10
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_binary_data(lusSPACE_Assets SOURCES
    assets/fonts/Satoshi-Light.otf
    assets/fonts/Satoshi-Regular.otf
    assets/fonts/Satoshi-Medium.otf
    assets/fonts/Satoshi-Bold.otf)

juce_add_plugin(lusVERB
    COMPANY_NAME "Lucas Lus Audio"
    BUNDLE_ID com.lucaslusaudio.lusverb
    PLUGIN_MANUFACTURER_CODE Lusa
    PLUGIN_CODE LsVb
    FORMATS VST3
    PRODUCT_NAME "lusVERB"
    VERSION ${PROJECT_VERSION}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Reverb)

target_sources(lusVERB PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(lusVERB PRIVATE Source)

target_compile_definitions(lusVERB PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_REPORT_APP_USAGE=0)

if(MSVC)
    target_compile_options(lusVERB PUBLIC /bigobj /utf-8)
endif()

target_link_libraries(lusVERB
    PRIVATE
        lusSPACE_Assets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Ferramentas de desenvolvimento (não vão para o plugin): foto da interface e testes.
option(LUS_BUILD_TOOLS "Build development tools" OFF)
if(LUS_BUILD_TOOLS)
    add_executable(lusverb_snapshot tools/snapshot.cpp)
    add_executable(lusverb_tests tests/plugin_test.cpp)
    foreach(tool lusverb_snapshot lusverb_tests)
        target_include_directories(${tool} PRIVATE Source $<TARGET_PROPERTY:lusVERB,INCLUDE_DIRECTORIES>)
        target_compile_definitions(${tool} PRIVATE $<TARGET_PROPERTY:lusVERB,COMPILE_DEFINITIONS>)
        target_link_libraries(${tool} PRIVATE lusVERB)
    endforeach()

    # Abre e descarrega um .vst3 como uma DAW faria.
    juce_add_console_app(lusverb_unload PRODUCT_NAME "lusverb_unload")
    target_sources(lusverb_unload PRIVATE tools/unload_test.cpp)
    target_compile_definitions(lusverb_unload PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(lusverb_unload PRIVATE juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags)
endif()
