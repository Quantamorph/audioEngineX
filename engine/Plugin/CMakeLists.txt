# ae_plugin - Plugin Engine module. Depends on Core + Audio.
#
# The plugin model (description/parameters/processor) is SDK-independent and
# always builds. The VST3 wrapper is OPTIONAL: when AE_VST3_SDK_DIR points at
# the VST3 SDK, AE_PLUGIN_HAS_VST3 is defined and the real wrapper compiles;
# otherwise a stub keeps the module green. This isolates the VST3 dependency.
set(AE_VST3_SDK_DIR "" CACHE PATH "Path to the VST3 SDK root (optional)")

# Plugin packaging helpers (ae_add_plugin).
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(AEPlugin)

if(AE_BUILD_SHARED)
	add_library(ae_plugin SHARED
		src/Plugin.cpp
		src/PluginMetadata.cpp
	)
else()
	add_library(ae_plugin STATIC
		src/Plugin.cpp
		src/PluginMetadata.cpp
	)
endif()

add_library(ae::plugin ALIAS ae_plugin)

target_link_libraries(ae_plugin
	PUBLIC
		ae::core
		ae::audio
		ae_build_flags
)

target_compile_definitions(ae_plugin PUBLIC AE_BUILDING_SDK)
if(NOT AE_BUILD_SHARED)
	target_compile_definitions(ae_plugin PUBLIC AE_STATIC)
endif()

if(AE_VST3_SDK_DIR)
	target_compile_definitions(ae_plugin PUBLIC AE_PLUGIN_HAS_VST3)
	target_include_directories(ae_plugin PUBLIC $<BUILD_INTERFACE:${AE_VST3_SDK_DIR}>)
endif()

target_include_directories(ae_plugin
	PUBLIC
		$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
		$<INSTALL_INTERFACE:include>
)

set_target_properties(ae_plugin PROPERTIES
	OUTPUT_NAME "ae_plugin"
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN YES
)

# Vendored CLAP headers (MIT, see third_party/clap/LICENSE): installed with
# the SDK so ae_add_plugin binary mode can build .clap targets anywhere.
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/third_party/clap/include/"
	DESTINATION include)

# Vendored miniaudio (MIT, see third_party/miniaudio/miniaudio.h header):
# installed with the SDK so exported Standalone apps can build with live
# audio I/O anywhere. ExportBundle derives this path as a sibling of the
# CLAP include dir (include/miniaudio/ next to include/clap/).
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/miniaudio/miniaudio.h"
	DESTINATION include/miniaudio)

# --- Tests ---
if(AE_BUILD_TESTS)
	add_executable(ae_plugin_test_plugin tests/test_plugin.cpp)
	target_link_libraries(ae_plugin_test_plugin PRIVATE ae::plugin)
	add_test(NAME ae_plugin_test_plugin COMMAND ae_plugin_test_plugin)

	add_executable(ae_plugin_test_bundle tests/test_bundle.cpp)
	target_link_libraries(ae_plugin_test_bundle PRIVATE ae::plugin)
	add_test(NAME ae_plugin_test_bundle COMMAND ae_plugin_test_bundle)

	add_executable(ae_plugin_test_registry tests/test_registry.cpp)
	target_link_libraries(ae_plugin_test_registry PRIVATE ae::plugin)
	add_test(NAME ae_plugin_test_registry COMMAND ae_plugin_test_registry)

	# CMake packaging test (ae_add_plugin + pure helpers). The script configures
	# a mini-project that calls ae_add_plugin on a dummy target (writes the build
	# manifest), then runs the helper + manifest assertions.
	add_test(NAME ae_plugin_test_aeplugin
		COMMAND "${CMAKE_COMMAND}"
			-DAE_PLUGIN_CMAKE=${CMAKE_CURRENT_SOURCE_DIR}/cmake/AEPlugin.cmake
			-DAE_MANIFEST_DIR=${CMAKE_BINARY_DIR}/ae_plugin_pkg_test
			-P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/test_aeplugin.cmake)
endif()