cmake_minimum_required(VERSION 3.22)
project(Euphoria VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
include(FetchContent)
FetchContent_Declare(JUCE URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(Euphoria PRODUCT_NAME "Euphoria" COMPANY_NAME "Dylan"
  PLUGIN_MANUFACTURER_CODE Dyln PLUGIN_CODE Euph
  FORMATS VST3 AU COPY_PLUGIN_AFTER_BUILD TRUE)
juce_generate_juce_header(Euphoria)
target_sources(Euphoria PRIVATE Source/Plugin.cpp)
target_compile_definitions(Euphoria PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Euphoria PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags)
