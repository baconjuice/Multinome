cmake_minimum_required(VERSION 3.22)

project(Multinome VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

add_subdirectory(external/JUCE)

# Core: pages, session files, step timing and grid rendering. Uses juce_core
# only (strings, JSON), so the tests run without a GUI.
set(MN_CORE
    Source/core/Theory.cpp
    Source/core/Session.cpp
    Source/core/Sequencer.cpp
    Source/core/GridFrame.cpp)

set(MN_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_JACK=0)

# ---------------------------------------------------------------------------
# Tests (plain checks, no framework)
# ---------------------------------------------------------------------------
enable_testing()
juce_add_console_app(mn_tests PRODUCT_NAME "mn_tests")
target_sources(mn_tests PRIVATE Tests/CoreTests.cpp ${MN_CORE})
target_include_directories(mn_tests PRIVATE Source)
target_compile_definitions(mn_tests PRIVATE ${MN_DEFS})
target_link_libraries(mn_tests PRIVATE juce::juce_core
                      juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
add_test(NAME mn_tests COMMAND mn_tests)

# ---------------------------------------------------------------------------
# The app (standalone only)
# ---------------------------------------------------------------------------
juce_add_gui_app(Multinome
    PRODUCT_NAME "Multinome"
    COMPANY_NAME "Multinome"
    BUNDLE_ID "com.multinome.multinome"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png")

target_sources(Multinome PRIVATE
    ${MN_CORE}
    Source/app/Main.cpp
    Source/app/MainComponent.cpp
    Source/engine/Engine.cpp
    Source/engine/MidiPorts.cpp
    Source/engine/SerialOsc.cpp
    Source/engine/OscBridge.cpp
    Source/ui/Look.cpp
    Source/ui/GridView.cpp
    Source/ui/PageTabs.cpp
    Source/ui/PagePanel.cpp
    Source/ui/GridsPanel.cpp)
target_include_directories(Multinome PRIVATE Source)

target_compile_definitions(Multinome PRIVATE
    ${MN_DEFS}
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:Multinome,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:Multinome,JUCE_VERSION>")

target_link_libraries(Multinome
    PRIVATE
        juce::juce_gui_extra
        juce::juce_data_structures
        juce::juce_audio_devices
        juce::juce_osc
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

if(APPLE)
    add_custom_command(TARGET Multinome POST_BUILD
        COMMAND codesign --force --sign - --timestamp=none "$<TARGET_BUNDLE_DIR:Multinome>"
        VERBATIM)
endif()
