cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")
project(Vocal08 VERSION 0.1.0 LANGUAGES C CXX)
if(APPLE)
    enable_language(OBJC OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# Pass -DJUCE_DIR_OVERRIDE=/path/to/JUCE to build against a local checkout.
set(JUCE_DIR_OVERRIDE "" CACHE PATH "Optional local JUCE checkout")
if(JUCE_DIR_OVERRIDE)
    add_subdirectory("${JUCE_DIR_OVERRIDE}" JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(Vocal08
    COMPANY_NAME "08"
    BUNDLE_ID "com.zeroeight.vocal"
    PLUGIN_MANUFACTURER_CODE Zero
    PLUGIN_CODE Voc8
    FORMATS AU VST3 Standalone
    VST3_CATEGORIES Fx Tools
    AU_MAIN_TYPE kAudioUnitType_Effect
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "08 Vocal captures audio to turn it into a riser."
    PRODUCT_NAME "08 Vocal")

target_sources(Vocal08 PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp)

target_compile_definitions(Vocal08 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

juce_add_binary_data(Vocal08Assets SOURCES
    assets/ChakraPetch-Medium.ttf
    assets/ChakraPetch-Bold.ttf)

target_link_libraries(Vocal08
    PRIVATE juce::juce_audio_utils Vocal08Assets
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# The engine is plain C++ with no JUCE dependency, so its tests build in seconds.
enable_testing()
add_executable(engine_tests tests/engine_tests.cpp)
target_include_directories(engine_tests PRIVATE src)
add_test(NAME engine_tests COMMAND engine_tests)

add_executable(plugin_tests tests/plugin_tests.cpp)
target_link_libraries(plugin_tests PRIVATE Vocal08 juce::juce_audio_utils)
add_test(NAME plugin_tests COMMAND plugin_tests)
