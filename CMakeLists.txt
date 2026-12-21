cmake_minimum_required(VERSION 3.22)
project(ChannelBrowser VERSION 0.3.0 LANGUAGES C CXX)
if(NOT WIN32)
    message(FATAL_ERROR "Channel Browser currently targets Windows x64.")
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(CHANNEL_BROWSER_VST2_SDK "" CACHE PATH "Optional licensed VST2 SDK directory")
set(vst2_enabled 0)
if(CHANNEL_BROWSER_VST2_SDK)
    juce_set_vst2_sdk_path("${CHANNEL_BROWSER_VST2_SDK}")
    set(vst2_enabled 1)
endif()

juce_add_plugin(ChannelBrowser
    COMPANY_NAME "Channel Browser"
    BUNDLE_ID "audio.channelbrowser.plugin"
    PLUGIN_MANUFACTURER_CODE ChBr PLUGIN_CODE Cb01
    PRODUCT_NAME "Channel Browser" FORMATS VST3
    IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(ChannelBrowser PRIVATE
    Source/PluginProcessor.cpp Source/PluginProcessor.h
    Source/PluginEditor.cpp Source/PluginEditor.h
    Source/Catalog.cpp Source/Catalog.h
    Source/HostedWindow.cpp Source/HostedWindow.h Source/WindowCapture.h)

juce_add_console_app(ChannelBrowserScanner PRODUCT_NAME "ChannelBrowserScanner")
target_sources(ChannelBrowserScanner PRIVATE Source/ScannerMain.cpp)
foreach(target ChannelBrowser ChannelBrowserScanner)
    target_compile_definitions(${target} PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_PLUGINHOST_VST3=1
        JUCE_PLUGINHOST_VST=${vst2_enabled} CHANNEL_BROWSER_VST2=${vst2_enabled}
        NOMINMAX WIN32_LEAN_AND_MEAN JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(${target} PRIVATE juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags)
    if(vst2_enabled)
        target_link_libraries(${target} PRIVATE juce_vst2_sdk)
    endif()
endforeach()
target_link_libraries(ChannelBrowser PRIVATE user32 gdi32)
target_link_libraries(ChannelBrowserScanner PRIVATE shell32 user32 gdi32)

add_dependencies(ChannelBrowser_VST3 ChannelBrowserScanner)
add_custom_command(TARGET ChannelBrowser_VST3 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ChannelBrowser_VST3>/../Resources"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ChannelBrowserScanner>"
        "$<TARGET_FILE_DIR:ChannelBrowser_VST3>/../Resources/ChannelBrowserScanner.exe"
    VERBATIM)

option(CHANNEL_BROWSER_BUILD_TESTS "Build the test instrument and host verification" OFF)
if(CHANNEL_BROWSER_BUILD_TESTS)
    juce_add_plugin(ChannelBrowserFixture
        COMPANY_NAME "Channel Browser Tests" BUNDLE_ID "audio.channelbrowser.fixture"
        PLUGIN_MANUFACTURER_CODE CbTs PLUGIN_CODE CbTf
        PRODUCT_NAME "Channel Browser Test Tone" FORMATS VST3
        IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(ChannelBrowserFixture PRIVATE Tests/TestInstrument.cpp)
    target_link_libraries(ChannelBrowserFixture PRIVATE juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags)
    target_compile_definitions(ChannelBrowserFixture PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    juce_add_console_app(ChannelBrowserIntegration PRODUCT_NAME "ChannelBrowserIntegration")
    target_sources(ChannelBrowserIntegration PRIVATE Tests/HostIntegration.cpp)
    target_include_directories(ChannelBrowserIntegration PRIVATE Source)
    target_compile_definitions(ChannelBrowserIntegration PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_VST=${vst2_enabled} CHANNEL_BROWSER_VST2=${vst2_enabled}
        JUCE_MODAL_LOOPS_PERMITTED=1 NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(ChannelBrowserIntegration PRIVATE ChannelBrowser juce::juce_audio_utils user32 gdi32 shell32)
    if(vst2_enabled)
        target_link_libraries(ChannelBrowserIntegration PRIVATE juce_vst2_sdk)
    endif()
    juce_add_console_app(ChannelBrowserCaptureTest PRODUCT_NAME "ChannelBrowserCaptureTest")
    target_sources(ChannelBrowserCaptureTest PRIVATE Tests/CaptureIntegration.cpp)
    target_compile_definitions(ChannelBrowserCaptureTest PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(ChannelBrowserCaptureTest PRIVATE juce::juce_gui_basics user32 gdi32)
    enable_testing()
    set(fixture "${CMAKE_BINARY_DIR}/ChannelBrowserFixture_artefacts/$<CONFIG>/VST3/Channel Browser Test Tone.vst3")
    add_test(NAME HostInstrument COMMAND ChannelBrowserScanner --verify "${fixture}")
    add_test(NAME HostRouting COMMAND ChannelBrowserIntegration "${fixture}")
    add_test(NAME NativeCapture COMMAND ChannelBrowserCaptureTest "$<TARGET_FILE:ChannelBrowserScanner>")
    set_tests_properties(HostInstrument HostRouting NativeCapture PROPERTIES TIMEOUT 45)
endif()
