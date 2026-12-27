# Squeezer and its mono variant as WCLAPs, see circuit-forge/cmake/circuit-forge.cmake for the two configurations. One configuration
# builds one of the two (CIRCUIT_FORGE_BUNDLE). The original has a Projucer file and premake.
cmake_minimum_required(VERSION 3.25)
project(squeezer-wclap VERSION 2.5.4 LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CIRCUIT_FORGE "${CMAKE_CURRENT_LIST_DIR}/../../circuit-forge" CACHE PATH "circuit-forge checkout")
set(CIRCUIT_FORGE_BUNDLE "squeezer" CACHE STRING "squeezer or squeezer-mono")

if(CIRCUIT_FORGE_BUNDLE STREQUAL "squeezer")
    set(NAME "Squeezer (Stereo)")
    set(LAYOUT SQUEEZER_STEREO=1)
elseif(CIRCUIT_FORGE_BUNDLE STREQUAL "squeezer-mono")
    set(NAME "Squeezer (Mono)")
    set(LAYOUT SQUEEZER_MONO=1)
else()
    message(FATAL_ERROR "CIRCUIT_FORGE_BUNDLE is squeezer or squeezer-mono, not ${CIRCUIT_FORGE_BUNDLE}")
endif()

set(CIRCUIT_FORGE_JUCE_DEFINITIONS
    JucePlugin_Name="${NAME}" JucePlugin_Desc="Flexible general-purpose audio compressor with a touch of citrus"
    JucePlugin_Manufacturer="Martin Zuther" JucePlugin_VersionString="${PROJECT_VERSION}"
    JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0
    JucePlugin_EditorRequiresKeyboardFocus=0)
include("${CIRCUIT_FORGE}/cmake/circuit-forge-juce.cmake")

set(ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
set(SRC "${ROOT}/Source")
set(FRUT "${SRC}/frut/amalgamated")
set(BUNDLE "${CMAKE_BINARY_DIR}/${CIRCUIT_FORGE_BUNDLE}.wclap")
set(SOURCES "${SRC}/compressor.cpp" "${SRC}/gain_stage_fet.cpp" "${SRC}/gain_stage_optical.cpp"
    "${SRC}/side_chain.cpp" "${SRC}/plugin_parameters.cpp" "${SRC}/plugin_processor.cpp" "${FRUT}/include_frut_audio.cpp"
    "${FRUT}/include_frut_dsp.cpp" "${FRUT}/include_frut_math.cpp" "${FRUT}/include_frut_parameters.cpp")

if(CIRCUIT_FORGE_VARIANT STREQUAL "editor")
    circuit_forge_binary_data(WEB_FONTS WebFonts "${CIRCUIT_FORGE}/.toolchains/fonts/DejaVuSans.ttf"
        "${CIRCUIT_FORGE}/.toolchains/fonts/DejaVuSans-Bold.ttf")
    add_executable(plugin_editor editor.cpp ${SOURCES} ${WEB_FONTS} "${SRC}/plugin_editor.cpp" "${SRC}/skin.cpp" "${SRC}/meter_bar_level.cpp"
        "${SRC}/meter_bar_gain_reduction.cpp" "${FRUT}/include_frut_skin.cpp" "${FRUT}/include_frut_widgets.cpp")
    set(TARGET plugin_editor)
    set(PAGE "${CMAKE_CURRENT_BINARY_DIR}/page/index.html")
    configure_file("${CMAKE_CURRENT_LIST_DIR}/index.html.in" "${PAGE}" @ONLY)
    circuit_forge_editor(plugin_editor BUNDLE "${BUNDLE}" PAGE "${PAGE}")

    # The skin lies in the page's file system, where the original's editor looks for it
    target_compile_definitions(plugin_editor PRIVATE SQUEEZER_SKIN_DIRECTORY="/squeezer/skins")
    foreach(path Default.skin Default/backgrounds Default/buttons Default/meters Default/sliders)
        target_link_options(plugin_editor PRIVATE "SHELL:--embed-file \"${ROOT}/skins/${path}@/squeezer/skins/${path}\"")
    endforeach()
    file(GLOB_RECURSE SKIN CONFIGURE_DEPENDS "${ROOT}/skins/Default.skin" "${ROOT}/skins/Default/*.png")
    set_property(TARGET plugin_editor PROPERTY LINK_DEPENDS ${SKIN})
else()
    add_executable(plugin_module module.cpp ${SOURCES} "${CIRCUIT_FORGE}/modules/wclap_juce/plugin.cpp")
    target_compile_definitions(plugin_module PRIVATE SQUEEZER_HEADLESS=1)
    set(TARGET plugin_module)
    circuit_forge_module(plugin_module BUNDLE "${BUNDLE}")
    add_custom_command(TARGET plugin_module POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy "${ROOT}/LICENSE" "${BUNDLE}/LICENSE" VERBATIM)
endif()

target_include_directories(${TARGET} PRIVATE "${CMAKE_CURRENT_LIST_DIR}/shim" "${SRC}" "${SRC}/frut"
    "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_compile_definitions(${TARGET} PRIVATE ${LAYOUT} SQUEEZER_EXTERNAL_SIDECHAIN=1)
target_compile_options(${TARGET} PRIVATE -w)
target_link_libraries(${TARGET} PRIVATE circuit_forge_juce)
