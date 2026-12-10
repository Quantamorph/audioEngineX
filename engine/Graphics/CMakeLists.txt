# ae_gfx - Graphics module. Depends on Core only.
#
# Skia is OPTIONAL. When a prebuilt Skia SDK is configured (AE_SKIA_DIR points
# at an extracted binaries.skia.org package), AE_GFX_HAS_SKIA is defined and
# the Skia-backed code paths compile. Without it the module builds against a
# CPU fallback so the architecture and tests are always green. This keeps the
# heavyweight dependency reversible and CI fast.
option(AE_SKIA_DIR "Path to a prebuilt Skia SDK root (optional)" "")

if(AE_BUILD_SHARED)
	add_library(ae_gfx SHARED
		src/Graphics.cpp
	)
else()
	add_library(ae_gfx STATIC
		src/Graphics.cpp
	)
endif()

add_library(ae::gfx ALIAS ae_gfx)

target_link_libraries(ae_gfx
	PUBLIC
		ae::core
		ae_build_flags
)

target_compile_definitions(ae_gfx PUBLIC AE_BUILDING_SDK)
if(NOT AE_BUILD_SHARED)
	target_compile_definitions(ae_gfx PUBLIC AE_STATIC)
endif()

if(AE_SKIA_DIR)
	target_compile_definitions(ae_gfx PUBLIC AE_GFX_HAS_SKIA)
	target_include_directories(ae_gfx PUBLIC "${AE_SKIA_DIR}/include")
	target_link_libraries(ae_gfx PUBLIC "${AE_SKIA_DIR}/lib/skia.lib")
endif()

target_include_directories(ae_gfx
	PUBLIC
		$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
		$<INSTALL_INTERFACE:include>
)

set_target_properties(ae_gfx PROPERTIES
	OUTPUT_NAME "ae_gfx"
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN YES
)

# --- Tests ---
if(AE_BUILD_TESTS)
	add_executable(ae_gfx_test_geometry tests/test_geometry.cpp)
	target_link_libraries(ae_gfx_test_geometry PRIVATE ae::gfx)
	add_test(NAME ae_gfx_test_geometry COMMAND ae_gfx_test_geometry)

	add_executable(ae_gfx_test_canvas tests/test_canvas.cpp)
	target_link_libraries(ae_gfx_test_canvas PRIVATE ae::gfx)
	add_test(NAME ae_gfx_test_canvas COMMAND ae_gfx_test_canvas)
endif()