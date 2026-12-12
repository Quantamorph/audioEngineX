# examples/ - Gain / Synth / EQ sample plugins.
#
# Dual-mode:
#   * Standalone (this directory is the CMake source root): builds the
#     minimal engine subset (Core/Audio/DSP/Plugin) from ../engine plus the
#     three example plugins. Configure with the presets in CMakePresets.json,
#     e.g. `cmake --preset windows-vs2026-x64-release`.
#   * In-tree (add_subdirectory from the root CMakeLists, AE_BUILD_EXAMPLES):
#     the engine targets already exist; only the examples are added. The
#     processor tests register in CTest as ae_examples_test.
#
# Each plugin is built with ae_add_plugin (engine/Plugin/cmake/AEPlugin.cmake)
# in binary mode: CLAP always builds (headers vendored with the SDK); VST3
# builds when AE_VST3_SDK_DIR points at a VST3 SDK checkout. Bundles land in
# <build>/bundles/.

cmake_minimum_required(VERSION 3.25)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
	# --- Standalone mode -----------------------------------------------------
	project(ae_examples
		VERSION 1.0.0
		DESCRIPTION "audioEngine example plugins (Gain/Synth/EQ)"
		LANGUAGES CXX)

	# Top-level OBJCXX enable (see root CMakeLists): function-scope
	# enable_language does not persist language rules to this directory.
	if(APPLE)
		enable_language(OBJCXX)
	endif()

	set(CMAKE_CXX_STANDARD 20)
	set(CMAKE_CXX_STANDARD_REQUIRED ON)
	set(CMAKE_CXX_EXTENSIONS OFF)

	if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
		set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Build type" FORCE)
	endif()

	set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
	set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
	set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

	option(AE_BUILD_SHARED "Build audioEngine SDK as shared libraries (OFF = static)" OFF)
	option(AE_EXAMPLES_BUILD_TESTS "Build the example processor tests" ON)
	set(AE_EXAMPLES_TESTS ${AE_EXAMPLES_BUILD_TESTS})

	# Minimal stand-in for the root build's ae_build_flags interface target
	# (the engine modules link it PUBLIC).
	if(NOT TARGET ae_build_flags)
		add_library(ae_build_flags INTERFACE)
		if(MSVC)
			target_compile_options(ae_build_flags INTERFACE /W4 /permissive- /utf-8)
		else()
			target_compile_options(ae_build_flags INTERFACE -Wall -Wextra -Wpedantic)
		endif()
	endif()

	add_compile_definitions(AE_BUILDING_SDK)
	if(NOT AE_BUILD_SHARED)
		add_compile_definitions(AE_STATIC)
	endif()

	# Engine subset the examples need. AE_BUILD_TESTS stays OFF here so the
	# engine's own test suites are not built in a standalone examples build
	# (the example tests below still register when enabled).
	set(AE_BUILD_TESTS OFF)
	add_subdirectory(../engine/Core ${CMAKE_BINARY_DIR}/ae_engine/Core)
	add_subdirectory(../engine/Audio ${CMAKE_BINARY_DIR}/ae_engine/Audio)
	add_subdirectory(../engine/DSP ${CMAKE_BINARY_DIR}/ae_engine/DSP)
	add_subdirectory(../engine/Plugin ${CMAKE_BINARY_DIR}/ae_engine/Plugin)

	if(AE_EXAMPLES_TESTS)
		enable_testing()
	endif()
else()
	# --- In-tree mode (root CMakeLists already added the engine) -------------
	set(AE_EXAMPLES_TESTS ${AE_BUILD_TESTS})
endif()

# Link the DSP/Plugin SDK targets into whichever per-format targets
# ae_add_plugin created (VST3 only exists when AE_VST3_SDK_DIR is set).
function(ae_examples_link base_target)
	foreach(_fmt clap vst3 aax au standalone)
		if(TARGET ${base_target}_${_fmt})
			target_link_libraries(${base_target}_${_fmt} PRIVATE ae::dsp ae::plugin)
		endif()
	endforeach()
endfunction()

# --- Gain: stereo gain (dB) with one-pole smoothing --------------------------
ae_add_plugin(ae_example_gain
	PLUGIN_NAME "Gain"
	FORMATS vst3 clap standalone
	SOURCES Gain/PluginEntry.cpp
	VENDOR "audioEngine"
	VERSION "1.0.0"
	BUNDLE_ID "com.audioengine.examples.gain"
	UNIQUE_ID "AeGnEx"
	DESCRIPTION "Example gain plugin built with the audioEngine DSP module"
	COPYRIGHT "audioEngine"
	WEBSITE "https://audioengine.local"
	EMAIL ""
	VST3_CATEGORY "Fx"
	NUM_INPUTS 2
	NUM_OUTPUTS 2
	IS_SYNTH OFF
	MIDI_INPUT OFF
	MIDI_OUTPUT OFF)
ae_examples_link(ae_example_gain)

# --- Synth: monophonic sine voice (oscillator + ADSR), MIDI-driven ----------
ae_add_plugin(ae_example_synth
	PLUGIN_NAME "Synth"
	FORMATS vst3 clap standalone
	SOURCES Synth/PluginEntry.cpp
	VENDOR "audioEngine"
	VERSION "1.0.0"
	BUNDLE_ID "com.audioengine.examples.synth"
	UNIQUE_ID "AeSyEx"
	DESCRIPTION "Example synth plugin built with the audioEngine DSP module"
	COPYRIGHT "audioEngine"
	WEBSITE "https://audioengine.local"
	EMAIL ""
	VST3_CATEGORY "Instrument"
	NUM_INPUTS 0
	NUM_OUTPUTS 2
	IS_SYNTH ON
	MIDI_INPUT ON
	MIDI_OUTPUT OFF)
ae_examples_link(ae_example_synth)

# --- EQ: stereo lowpass biquad (cutoff + resonance) --------------------------
ae_add_plugin(ae_example_eq
	PLUGIN_NAME "EQ"
	FORMATS vst3 clap standalone
	SOURCES EQ/PluginEntry.cpp
	VENDOR "audioEngine"
	VERSION "1.0.0"
	BUNDLE_ID "com.audioengine.examples.eq"
	UNIQUE_ID "AeEqEx"
	DESCRIPTION "Example lowpass EQ plugin built with the audioEngine DSP module"
	COPYRIGHT "audioEngine"
	WEBSITE "https://audioengine.local"
	EMAIL ""
	VST3_CATEGORY "Fx, EQ"
	NUM_INPUTS 2
	NUM_OUTPUTS 2
	IS_SYNTH OFF
	MIDI_INPUT OFF
	MIDI_OUTPUT OFF)
ae_examples_link(ae_example_eq)

# --- Processor tests (CTest: ae_examples_test) -------------------------------
if(AE_EXAMPLES_TESTS)
	add_executable(ae_examples_test tests/test_examples.cpp)
	target_link_libraries(ae_examples_test PRIVATE ae::dsp ae::plugin)
	add_test(NAME ae_examples_test COMMAND ae_examples_test)
endif()

# --- Standalone smoke tests: run each console app (demo render) -------------
if(AE_EXAMPLES_TESTS)
	foreach(_ex gain synth eq)
		if(TARGET ae_example_${_ex}_standalone)
			set(_run_dir "${CMAKE_BINARY_DIR}/ae_examples_run/${_ex}")
			file(MAKE_DIRECTORY "${_run_dir}")
			add_test(NAME ae_examples_standalone_${_ex}
				COMMAND ${CMAKE_COMMAND}
					-DEXE=$<TARGET_FILE:ae_example_${_ex}_standalone>
					-DWORKDIR=${_run_dir}
					-P ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_standalone.cmake)
		endif()
	endforeach()
endif()
