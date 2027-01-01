cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version") # before project(), or the newest macOS wins
project(Clinkey VERSION 0.1.0 LANGUAGES C CXX)
if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CLINKEY_JUCE_PATH "" CACHE PATH "Path to a JUCE checkout (optional; otherwise 8.0.9 is fetched)")
option(CLINKEY_INSTALL "Copy the plug-ins to ~/Library after a build" OFF)
option(CLINKEY_LTO "Link-time optimisation, for release builds" OFF)
if(CLINKEY_JUCE_PATH)
    add_subdirectory("${CLINKEY_JUCE_PATH}" juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(CLINKEY_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND CLINKEY_FORMATS AU)
endif()

# PLUGIN_CODE, PLUGIN_MANUFACTURER_CODE and BUNDLE_ID never change, even in a rename: projects find the plug-in by them.
juce_add_plugin(Clinkey
    PRODUCT_NAME "Clinkey"
    COMPANY_NAME "Fintonlabs"
    BUNDLE_ID "com.fintonlabs.clinkey"
    PLUGIN_MANUFACTURER_CODE Fntl
    PLUGIN_CODE Clky
    FORMATS ${CLINKEY_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${CLINKEY_INSTALL}
    VST3_CATEGORIES Fx
    AU_MAIN_TYPE kAudioUnitType_Effect)

target_sources(Clinkey PRIVATE plugin/Processor.cpp plugin/Editor.cpp)
if(APPLE)
    target_sources(Clinkey PRIVATE plugin/ReduceMotion.mm)       # reads the system's reduce-motion setting
endif()
juce_add_binary_data(ClinkeyData SOURCES assets/Kanit-Regular.ttf assets/Kanit-SemiBold.ttf assets/Kanit-Black.ttf)
target_include_directories(Clinkey PUBLIC core plugin)
target_compile_definitions(Clinkey PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Clinkey
    PRIVATE juce::juce_audio_utils ClinkeyData
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(CLINKEY_LTO)
    target_link_libraries(Clinkey PUBLIC juce::juce_recommended_lto_flags)
endif()

enable_testing()
add_executable(clinkey_engine_tests tests/engine_tests.cpp)
target_include_directories(clinkey_engine_tests PRIVATE core)
if(NOT MSVC)
    target_compile_options(clinkey_engine_tests PRIVATE -O2)
endif()
add_test(NAME engine COMMAND clinkey_engine_tests)
juce_add_console_app(clinkey_plugin_tests PRODUCT_NAME "clinkey_plugin_tests")
target_sources(clinkey_plugin_tests PRIVATE tests/plugin_tests.cpp)
target_link_libraries(clinkey_plugin_tests PRIVATE Clinkey ClinkeyData juce::juce_audio_utils)
add_test(NAME plugin COMMAND clinkey_plugin_tests)
