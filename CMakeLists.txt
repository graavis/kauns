cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # Windows: nothing extra to install

project(Kauns VERSION 0.3.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
  add_compile_options(/utf-8 /bigobj)
endif()

# Where new versions are published, as "owner/name" on GitHub. Empty: the update check is off and nothing touches the network.
set(KAUNS_UPDATE_REPO "graavis/kauns")

set(JUCE_PATH "" CACHE PATH "Local JUCE checkout (downloaded if empty)")
if(JUCE_PATH)
  add_subdirectory(${JUCE_PATH} juce EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE GIT_TAG 9.0.7 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND FORMATS AU)
endif()
option(COPY_PLUGIN "Install into the user plugin folders after building" OFF)

# The IDs must never change after the first release.
juce_add_plugin(Kauns
  NEEDS_CURL TRUE   # Linux only: https for the update check
  PRODUCT_NAME "Kauns" COMPANY_NAME "Dāvis" BUNDLE_ID "com.davis.kauns"
  PLUGIN_MANUFACTURER_CODE Dvis PLUGIN_CODE Kaun
  FORMATS ${FORMATS} VST3_CATEGORIES Fx Dynamics Reverb AU_MAIN_TYPE kAudioUnitType_Effect
  COPY_PLUGIN_AFTER_BUILD ${COPY_PLUGIN} MICROPHONE_PERMISSION_ENABLED TRUE)

file(GLOB PRESETS CONFIGURE_DEPENDS presets/*.preset)
juce_add_binary_data(KaunsData SOURCES ${PRESETS} assets/font/Montserrat-Regular.ttf assets/font/Montserrat-Bold.ttf)

set(DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=$<PLATFORM_ID:Linux> JUCE_LOAD_CURL_SO_LAZILY=1 JUCE_VST3_CAN_REPLACE_VST2=0
         KAUNS_VERSION="${PROJECT_VERSION}")
set(LIBS KaunsData juce::juce_audio_utils juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
target_sources(Kauns PRIVATE src/PluginProcessor.cpp src/PluginEditor.cpp)
target_include_directories(Kauns PRIVATE dsp)
target_compile_definitions(Kauns PUBLIC ${DEFS} PRIVATE KAUNS_UPDATE_REPO="${KAUNS_UPDATE_REPO}")   # only the plugin: the tests never ask GitHub
target_link_libraries(Kauns PRIVATE ${LIBS} PUBLIC juce::juce_recommended_warning_flags)

if(MSVC)
  add_custom_command(TARGET Kauns_VST3 POST_BUILD VERBATIM COMMAND "${CMAKE_COMMAND}"
    "-DFILE=$<TARGET_FILE_DIR:Kauns_VST3>/../Resources/moduleinfo.json" -P "${CMAKE_CURRENT_SOURCE_DIR}/packaging/win/maker-name.cmake")
endif()

option(BUILD_TESTS "Build the test program" OFF)
if(BUILD_TESTS)
  juce_add_console_app(Tests NEEDS_CURL TRUE)
  target_sources(Tests PRIVATE tests/Tests.cpp src/PluginProcessor.cpp src/PluginEditor.cpp)
  target_include_directories(Tests PRIVATE dsp src)
  target_compile_definitions(Tests PRIVATE ${DEFS} JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Name="Kauns")
  target_link_libraries(Tests PRIVATE ${LIBS})

  # The update check against a fake server on this computer.
  juce_add_console_app(UpdateTests NEEDS_CURL TRUE)
  target_sources(UpdateTests PRIVATE tests/UpdateTests.cpp)
  target_compile_definitions(UpdateTests PRIVATE ${DEFS})
  target_link_libraries(UpdateTests PRIVATE juce::juce_events juce::juce_recommended_config_flags)
endif()
