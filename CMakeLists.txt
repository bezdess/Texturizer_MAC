cmake_minimum_required(VERSION 3.22)
project(Texturizer VERSION 7.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE" CACHE PATH "Path to JUCE 8")
add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)

if(APPLE)
    set(TX_FORMATS VST3 AU)
elseif(WIN32)
    set(TX_FORMATS VST3)
else()
    set(TX_FORMATS VST3 Standalone)
endif()

juce_add_plugin(Texturizer
    COMPANY_NAME "Glinki Audio"
    BUNDLE_ID com.glinkiaudio.texturizer
    PLUGIN_MANUFACTURER_CODE Glka
    PLUGIN_CODE Txtz
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    FORMATS ${TX_FORMATS}
    PRODUCT_NAME "Texturizer"
    DESCRIPTION "Dynamic noise-texture overlay"
    VST3_CATEGORIES Fx)

juce_add_binary_data(TexturizerFonts
    HEADER_NAME BinaryData.h
    NAMESPACE BinaryData
    SOURCES
        resources/fonts/CormorantGaramond-SemiBold.ttf
        resources/fonts/CormorantGaramond-MediumItalic.ttf
        resources/fonts/JosefinSans-Regular.ttf
        resources/fonts/JosefinSans-SemiBold.ttf
        resources/fonts/DMMono-Regular.ttf
        resources/fonts/DMMono-Medium.ttf)
set_target_properties(TexturizerFonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(TX_CORE Source/Dsp.cpp Source/TextureLibrary.cpp Source/Gatx.cpp Source/PackPath.cpp Source/third_party/monocypher.c)
set(TX_PLUGIN Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Theme.cpp Source/Meadow.cpp Source/SpecimenWheel.cpp Source/Controls.cpp Source/Biomes.cpp Source/TextureBrowser.cpp Source/Scenery.cpp Source/PackPrompt.cpp Source/FfmpegDecode.cpp)
target_sources(Texturizer PRIVATE ${TX_CORE} ${TX_PLUGIN})
set(TX_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_REPORT_APP_USAGE=0 JUCE_USE_MP3AUDIOFORMAT=1)
target_compile_definitions(Texturizer PUBLIC ${TX_DEFS})
target_include_directories(Texturizer PRIVATE Source)
if(MSVC)
    target_compile_options(Texturizer PRIVATE /utf-8)
endif()
target_link_libraries(Texturizer
    PRIVATE TexturizerFonts juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(UNIX AND NOT APPLE)
    target_link_libraries(Texturizer PRIVATE freetype fontconfig png z)
endif()

# Linux-only test tools: offline render + engine checks (console) and the UI snapshot renderer.
if(UNIX AND NOT APPLE)
    foreach(tool TexturizerRender TexturizerSnapshot TexturizerEngineTest)
        string(REPLACE "Texturizer" "" short ${tool})
        juce_add_console_app(${tool} PRODUCT_NAME "${tool}")
        target_compile_definitions(${tool} PRIVATE ${TX_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1)
        target_include_directories(${tool} PRIVATE Source)
        target_link_libraries(${tool} PRIVATE TexturizerFonts juce::juce_audio_utils juce::juce_dsp freetype fontconfig png z
            PUBLIC juce::juce_recommended_config_flags)
    endforeach()
    target_sources(TexturizerRender PRIVATE tests/Render.cpp ${TX_CORE} ${TX_PLUGIN})
    target_sources(TexturizerSnapshot PRIVATE tests/Snapshot.cpp ${TX_CORE} ${TX_PLUGIN})
    target_sources(TexturizerEngineTest PRIVATE tests/EngineTest.cpp ${TX_CORE} ${TX_PLUGIN})

    juce_add_console_app(TexturizerDiag PRODUCT_NAME "TexturizerDiag")
    target_compile_definitions(TexturizerDiag PRIVATE ${TX_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1)
    target_include_directories(TexturizerDiag PRIVATE Source)
    target_sources(TexturizerDiag PRIVATE tests/Diag.cpp ${TX_CORE} ${TX_PLUGIN})
    target_link_libraries(TexturizerDiag PRIVATE TexturizerFonts juce::juce_audio_utils juce::juce_dsp freetype fontconfig png z
        PUBLIC juce::juce_recommended_config_flags)

    foreach(cmp TexturizerCompare TexturizerCompareV6)
        juce_add_console_app(${cmp} PRODUCT_NAME "${cmp}")
        target_compile_definitions(${cmp} PRIVATE ${TX_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1)
        target_link_libraries(${cmp} PRIVATE juce::juce_audio_formats juce::juce_events juce::juce_audio_processors juce::juce_dsp freetype fontconfig png z
            PUBLIC juce::juce_recommended_config_flags)
    endforeach()
    target_include_directories(TexturizerCompare PRIVATE Source)
    target_sources(TexturizerCompare PRIVATE tests/Compare.cpp Source/Dsp.cpp Source/Gatx.cpp Source/third_party/monocypher.c)
    target_include_directories(TexturizerCompareV6 PRIVATE tests/v6ref Source)
    target_compile_definitions(TexturizerCompareV6 PRIVATE TX_V6=1)
    target_sources(TexturizerCompareV6 PRIVATE tests/Compare.cpp tests/v6ref/Dsp.cpp Source/Gatx.cpp Source/third_party/monocypher.c)

    juce_add_console_app(TexturizerPack PRODUCT_NAME "TexturizerPack")
    target_compile_definitions(TexturizerPack PRIVATE ${TX_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1)
    target_include_directories(TexturizerPack PRIVATE Source)
    target_sources(TexturizerPack PRIVATE tools/PackBuilder.cpp Source/Gatx.cpp Source/Dsp.cpp Source/third_party/monocypher.c)
    target_link_libraries(TexturizerPack PRIVATE juce::juce_audio_formats juce::juce_events juce::juce_dsp freetype fontconfig png z
        PUBLIC juce::juce_recommended_config_flags)
endif()
