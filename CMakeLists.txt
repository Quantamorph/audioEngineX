cmake_minimum_required(VERSION 3.25)

project(audioEngine
	VERSION 1.1.14
	DESCRIPTION "Independent audio development framework and AI-powered plugin creation environment"
	HOMEPAGE_URL "https://audioengine.local"
	LANGUAGES CXX
)

# Objective-C++ is needed by generated-plugin templates (macOS editors)
# and some VST3 SDK sources. Enable at top level so the language rules
# are available in every directory below: enabling inside a function
# does not persist CMAKE_OBJCXX_COMPILE_OBJECT to the caller's
# directory and fails at generate time.
if(APPLE)
	enable_language(OBJCXX)
endif()

# ---------------------------------------------------------------------------
# Global settings
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Emit compile_commands.json so IDEs (Visual Studio / VS Code / clangd) get
# accurate include paths and defines for IntelliSense. Without this the IDE
# falls back to a generic parser and reports hundreds of false-positive errors.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
option(AE_BUILD_TESTS "Build audioEngine tests" ON)
option(AE_BUILD_DESIGNER "Build the Qt-based audioEngine Designer" OFF)
option(AE_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(AE_BUILD_SHARED "Build audioEngine SDK as shared libraries (OFF = static)" OFF)

# ---------------------------------------------------------------------------
# Public API visibility macro + common warning policy
# ---------------------------------------------------------------------------
add_library(ae_build_flags INTERFACE)

if(MSVC)
	# C4251 ("STL member needs dll-interface") is suppressed in a controlled,
	# documented way: only for our own exported classes that intentionally hold
	# STL members (e.g. ae::String). This is NOT a global, blanket disable of the
	# warning for third-party code. See documentation/abi-policy.md.
	target_compile_options(ae_build_flags INTERFACE
		/W4 /permissive- /Zc:__cplusplus /utf-8
		$<$<BOOL:${AE_WARNINGS_AS_ERRORS}>:/WX>
		$<$<STREQUAL:${AE_BUILD_SHARED},ON>:/wd4251>)
else()
	target_compile_options(ae_build_flags INTERFACE
		-Wall -Wextra -Wpedantic
		$<$<BOOL:${AE_WARNINGS_AS_ERRORS}>:-Werror>)
endif()

# ae_core is the visibility/definition hub for the whole SDK.
add_compile_definitions(AE_BUILDING_SDK)

# Static vs shared linkage is a global SDK decision. Consumers inherit the
# matching define transitively (PUBLIC) from each ae_* target.
if(AE_BUILD_SHARED)
    add_compile_definitions(AE_SHARED)
else()
    add_compile_definitions(AE_STATIC)
endif()

# ---------------------------------------------------------------------------
# Engine modules (only non-empty modules are added)
# ---------------------------------------------------------------------------
if(AE_BUILD_TESTS)
	enable_testing()
endif()

add_subdirectory(engine/Core)
add_subdirectory(engine/Audio)
add_subdirectory(engine/DSP)
add_subdirectory(engine/Graphics)
add_subdirectory(engine/GUI)
add_subdirectory(engine/Plugin)
add_subdirectory(engine/Project)
add_subdirectory(engine/AI)

# ---------------------------------------------------------------------------
# Examples (Gain/Synth/EQ sample plugins under examples/)
# ---------------------------------------------------------------------------
option(AE_BUILD_EXAMPLES "Build the example plugins" ON)
option(AE_BUILD_FUZZERS "Build the libFuzzer harness for the JSON parser (Clang)" OFF)
if(AE_BUILD_EXAMPLES)
	add_subdirectory(examples)
endif()

# ---------------------------------------------------------------------------
# Designer (Qt) is opt-in and isolated under designer/
# ---------------------------------------------------------------------------
if(AE_BUILD_DESIGNER)
	add_subdirectory(designer)
endif()

# ---------------------------------------------------------------------------
# SDK install + export (M13.2 hardening).
#
# Packages the engine modules as a reusable SDK: installs public headers, the
# built libraries, and a generated CMake package (aeConfig.cmake + version file)
# so downstream projects can `find_package(ae CONFIG)` and link `ae::core` etc.
# The plugin packaging helper (engine/Plugin/cmake/AEPlugin.cmake) is installed
# too so generated plugin projects get ae_add_plugin from the installed SDK.
#
# Guarded by AE_INSTALL_SDK (default ON): set OFF to skip install/export rules
# (e.g. when embedding the source tree directly). Fully testable via
# `cmake --install <build> --prefix <tmp>` + a find_package consumer project.
# ---------------------------------------------------------------------------
option(AE_INSTALL_SDK "Generate install + CMake package export rules for the SDK" ON)

if(AE_INSTALL_SDK)
	include(GNUInstallDirs)
	include(CMakePackageConfigHelpers)

	# The engine module targets exported as the audioEngine SDK. The optional
	# Qt designer app is intentionally NOT part of the SDK export.
	set(AE_SDK_TARGETS
		ae_core ae_audio ae_dsp ae_gfx ae_gui ae_plugin ae_project ae_ai)

	# ae_build_flags is an INTERFACE target the modules link PUBLIC; it must be
	# in the export set so the exported targets' link interface resolves.
	install(TARGETS ae_build_flags EXPORT aeTargets)

	# The Skia zlib shim (created by Graphics when the pinned prebuilt is
	# fetched) is linked PUBLIC by ae_gfx, so it must be exported too.
	if(TARGET ae_gfx_zlib_shim)
		install(TARGETS ae_gfx_zlib_shim EXPORT aeTargets
			ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
	endif()

	# Install every module's public headers (each module keeps <include>/ae/...).
	# EXPORT_NAME makes the installed targets ae::core, ae::audio, ... (matching
	# the in-tree ae::<mod> aliases) rather than ae::ae_<mod>.
	set(_ae_export_names
		ae_core:core ae_audio:audio ae_dsp:dsp ae_gfx:gfx ae_gui:gui
		ae_plugin:plugin ae_project:project ae_ai:ai)
	foreach(_pair ${_ae_export_names})
		string(REPLACE ":" ";" _p "${_pair}")
		list(GET _p 0 _t)
		list(GET _p 1 _short)
		set_target_properties(${_t} PROPERTIES EXPORT_NAME ${_short})
	endforeach()
	set_target_properties(ae_build_flags PROPERTIES EXPORT_NAME build_flags)

	foreach(_t ${AE_SDK_TARGETS})
		get_target_property(_inc ${_t} INTERFACE_INCLUDE_DIRECTORIES)
		if(_inc)
			install(TARGETS ${_t}
				EXPORT aeTargets
				ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
				LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
				RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
				INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
		endif()
	endforeach()

	# Public headers: collect each module's include/ tree and install it.
	set(_ae_header_dirs "")
	foreach(_t ${AE_SDK_TARGETS})
		get_target_property(_src ${_t} ALIASED_TARGET)
		if(NOT _src)
			set(_src ${_t})
		endif()
		get_target_property(_dir ${_src} SOURCE_DIR)
		if(_dir AND IS_DIRECTORY "${_dir}/include")
			list(APPEND _ae_header_dirs "${_dir}/include")
		endif()
	endforeach()
	foreach(_d ${_ae_header_dirs})
		install(DIRECTORY "${_d}/"
			DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
	endforeach()

	# Plugin packaging helper: ship AEPlugin.cmake so installed-SDK consumers
	# can call ae_add_plugin. Installed under lib/cmake/ae.
	install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/engine/Plugin/cmake/AEPlugin.cmake"
		DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ae)

	# Generate + install the CMake package config so consumers find_package(ae).
	install(EXPORT aeTargets
		FILE aeTargets.cmake
		NAMESPACE ae::
		DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ae)

	# Minimal package config: pulls in the exported targets and the plugin helper.
	# Targets are exported as ae::core, ae::audio, ... via EXPORT_NAME above.
	file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/aeConfig.cmake"
"include(\"\${CMAKE_CURRENT_LIST_DIR}/aeTargets.cmake\")
include(\"\${CMAKE_CURRENT_LIST_DIR}/AEPlugin.cmake\" OPTIONAL)
")
	write_basic_package_version_file(
		"${CMAKE_CURRENT_BINARY_DIR}/aeConfigVersion.cmake"
		VERSION ${PROJECT_VERSION}
		COMPATIBILITY SameMajorVersion)

	install(FILES
		"${CMAKE_CURRENT_BINARY_DIR}/aeConfig.cmake"
		"${CMAKE_CURRENT_BINARY_DIR}/aeConfigVersion.cmake"
		DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ae)

	# CPack packaging (M13.3): wraps the install tree into redistributable
	# archives (TGZ + ZIP on all platforms). `cpack --config CPackConfig.cmake`
	# produces audioEngine-<version>-<platform>.{zip,tgz}. Driven by the
	# ae_package_sdk ctest so packaging is verified automatically.
	set(CPACK_PACKAGE_NAME "audioEngine")
	# Use AE_VERSION env var (set by release workflow from git tag) if available,
	# otherwise fall back to PROJECT_VERSION.
	if(DEFINED ENV{AE_VERSION} AND NOT "$ENV{AE_VERSION}" STREQUAL "")
		set(AE_CPACK_VERSION "$ENV{AE_VERSION}")
	else()
		set(AE_CPACK_VERSION "${PROJECT_VERSION}")
	endif()
	set(CPACK_PACKAGE_VERSION "${AE_CPACK_VERSION}")
	set(CPACK_PACKAGE_VENDOR "audioEngine")
	set(CPACK_PACKAGE_DESCRIPTION_SUMMARY
		"Independent audio development framework and AI-powered plugin creation environment")
	set(CPACK_PACKAGE_INSTALL_DIRECTORY "audioEngine")
	set(CPACK_GENERATOR "TGZ;ZIP")
	set(CPACK_PACKAGE_FILE_NAME "audioEngineX-${AE_CPACK_VERSION}-${CMAKE_SYSTEM_NAME}")
	set(CPACK_INCLUDE_FILES
		"${CMAKE_CURRENT_BINARY_DIR}/aeConfig.cmake"
		"${CMAKE_CURRENT_BINARY_DIR}/aeConfigVersion.cmake")
	include(CPack)

	# Automated packaging test: run cpack into a temp dir and assert an archive
	# was produced. Runs as ctest ae_package_sdk.
	if(AE_BUILD_TESTS)
		add_test(NAME ae_package_sdk
			COMMAND ${CMAKE_COMMAND}
				-DCMAKE_COMMAND=${CMAKE_COMMAND}
				-DBUILD_DIR=${CMAKE_BINARY_DIR}
				-DPKG_DIR=${CMAKE_CURRENT_BINARY_DIR}/package-sdk
				-P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/AePackageSdk.cmake")
	endif()

	# Automated install-consumer test: install to a temp prefix, then configure +
	# build + run a tiny find_package(ae CONFIG) consumer. Proves the exported
	# SDK is self-contained and linkable. Runs as ctest ae_install_consumer.
	if(AE_BUILD_TESTS)
		set(_ae_ic "${CMAKE_CURRENT_BINARY_DIR}/install-consumer")
		file(MAKE_DIRECTORY "${_ae_ic}")
		file(WRITE "${_ae_ic}/CMakeLists.txt"
"cmake_minimum_required(VERSION 3.25)
project(ae_install_consumer LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(ae CONFIG REQUIRED)
add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE ae::core ae::project)
")
		file(WRITE "${_ae_ic}/main.cpp"
"#include <ae/core/Path.h>
#include <ae/project/Project.h>
#include <cstdio>
int main() {
\tae::Path p(\"a/b/c.txt\");
\tstd::printf(\"%s\\n\", p.Filename().CStr());
\tae::Project proj;
\tproj.description.name = \"Consumer\";
\tstd::printf(\"%s\\n\", proj.description.name.CStr());
\treturn 0;
}
")
		add_test(NAME ae_install_consumer
			COMMAND ${CMAKE_COMMAND}
				-DSDK_BUILD_DIR=${CMAKE_BINARY_DIR}
				-DSDK_BUILD_TYPE=${CMAKE_BUILD_TYPE}
				-DSDK_IC_DIR=${_ae_ic}
				-DCMAKE_COMMAND=${CMAKE_COMMAND}
				-P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/AeInstallConsumer.cmake")
	endif()
endif()