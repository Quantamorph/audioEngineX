# ae_gfx - Graphics module. Depends on Core only.
#
# Skia is OPTIONAL but fetched by default where a pinned prebuilt exists:
# when AE_SKIA_DIR is unset and AE_SKIA_FETCH is ON, a hash-pinned prebuilt
# Skia (aseprite/skia m124) is downloaded into ${CMAKE_BINARY_DIR}/_deps/skia
# on macOS/Linux and AE_GFX_HAS_SKIA is defined. Windows has no fetchable /MD
# prebuilt (the available one is /MT, incompatible with /MD + Qt), so it uses
# the CPU fallback unless AE_SKIA_DIR points at a manual /MD Skia build.
# Without Skia the module builds against a CPU fallback so the architecture
# and tests are always green; any fetch failure degrades gracefully.
option(AE_SKIA_DIR "Path to a prebuilt Skia SDK root (optional)" "")
option(AE_SKIA_FETCH "Download a pinned prebuilt Skia when AE_SKIA_DIR is unset" ON)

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

# --- Resolve Skia: manual AE_SKIA_DIR wins; otherwise fetch a pinned prebuilt.
# macOS/Linux have hash-pinned prebuilt assets. Windows does not: the only
# readily available pinned prebuilt is built /MT, which cannot link into this
# project's /MD builds (and would mix CRTs with Qt in the Designer), so
# Windows keeps the CPU fallback unless AE_SKIA_DIR points at a manual /MD
# Skia build. Any failure degrades to the CPU fallback with a warning.
if(NOT AE_SKIA_DIR AND AE_SKIA_FETCH)
	set(_ae_skia_asset "")
	set(_ae_skia_hash "")
	if(APPLE)
		set(_ae_skia_arch "${CMAKE_SYSTEM_PROCESSOR}")
		if(CMAKE_OSX_ARCHITECTURES)
			list(GET CMAKE_OSX_ARCHITECTURES 0 _ae_skia_arch)
		endif()
		if(_ae_skia_arch STREQUAL "arm64")
			set(_ae_skia_asset "Skia-macOS-Release-arm64.zip")
			set(_ae_skia_hash "22663000967fc2c3f1a78190082228474955de02ffd13a352b39a48b204dac9a")
		elseif(_ae_skia_arch STREQUAL "x86_64")
			set(_ae_skia_asset "Skia-macOS-Release-x64.zip")
			set(_ae_skia_hash "c11c5fbfa3f8cdefa2255d37cdd1eca823d195ff61929f457a4714f1b6db500a")
		endif()
	elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
		if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
			set(_ae_skia_asset "Skia-Linux-Release-x64.zip")
			set(_ae_skia_hash "a327e89b244f24cecaa34eb37544bae00d447b96c583d26ed29d6a3ad2e8a8b8")
		endif()
	elseif(WIN32)
		message(STATUS "Skia: no pinned /MD prebuilt for Windows (the available prebuilt is /MT, "
			"incompatible with /MD + Qt); using the CPU fallback renderer. "
			"Set AE_SKIA_DIR to a /MD Skia build to enable Skia on Windows.")
	endif()

	if(_ae_skia_asset)
		string(REGEX REPLACE "\\.zip$" "" _ae_skia_tag "${_ae_skia_asset}")
		set(_ae_skia_deps "${CMAKE_BINARY_DIR}/_deps/skia")
		set(_ae_skia_zip "${_ae_skia_deps}/${_ae_skia_asset}")
		set(_ae_skia_root "${_ae_skia_deps}/${_ae_skia_tag}")
		if(NOT EXISTS "${_ae_skia_root}/include/core/SkCanvas.h")
			if(NOT EXISTS "${_ae_skia_zip}")
				file(DOWNLOAD
					"https://github.com/aseprite/skia/releases/download/m124-08a5439a6b/${_ae_skia_asset}"
					"${_ae_skia_zip}"
					EXPECTED_HASH "SHA256=${_ae_skia_hash}"
					STATUS _ae_skia_dl_status
					SHOW_PROGRESS)
				list(GET _ae_skia_dl_status 0 _ae_skia_dl_code)
				if(NOT _ae_skia_dl_code EQUAL 0)
					message(WARNING "Skia download failed (${_ae_skia_dl_status}); "
						"using the CPU fallback renderer.")
					file(REMOVE "${_ae_skia_zip}")
				endif()
			endif()
			if(EXISTS "${_ae_skia_zip}")
				file(ARCHIVE_EXTRACT INPUT "${_ae_skia_zip}" DESTINATION "${_ae_skia_root}")
			endif()
		endif()
		if(EXISTS "${_ae_skia_root}/include/core/SkCanvas.h")
			set(AE_SKIA_DIR "${_ae_skia_root}")
			set(_ae_skia_fetched TRUE)
			message(STATUS "Skia: using pinned prebuilt ${_ae_skia_asset} (${_ae_skia_root})")
		endif()
	elseif(NOT WIN32)
		message(STATUS "Skia: no pinned prebuilt for this platform/architecture; "
			"using the CPU fallback renderer.")
	endif()
endif()

if(AE_SKIA_DIR)
	# Locate the static libraries: legacy manual layout (<root>/lib) or the
	# prebuilt layout (<root>/out/Release-<arch>).
	set(_ae_skia_libdir "")
	set(_ae_skia_prefix "")
	if(WIN32)
		set(_ae_skia_ext ".lib")
		set(_ae_skia_libnames skia skcms zlib libpng libjpeg libwebp libwebp_sse41
			freetype2 harfbuzz icu expat wuffs bentleyottmann)
		if(EXISTS "${AE_SKIA_DIR}/lib/skia.lib")
			set(_ae_skia_libdir "${AE_SKIA_DIR}/lib")
		elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$"
				AND EXISTS "${AE_SKIA_DIR}/out/Release-x64/skia.lib")
			set(_ae_skia_libdir "${AE_SKIA_DIR}/out/Release-x64")
		elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|ARM64|aarch64)$"
				AND EXISTS "${AE_SKIA_DIR}/out/Release-arm64/skia.lib")
			set(_ae_skia_libdir "${AE_SKIA_DIR}/out/Release-arm64")
		endif()
	else()
		set(_ae_skia_ext ".a")
		set(_ae_skia_prefix "lib")
		set(_ae_skia_libnames skia skcms zlib png jpeg webp webp_sse41 freetype2
			harfbuzz icu expat wuffs bentleyottmann dng_sdk piex)
		if(EXISTS "${AE_SKIA_DIR}/lib/libskia.a")
			set(_ae_skia_libdir "${AE_SKIA_DIR}/lib")
		elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$"
				AND EXISTS "${AE_SKIA_DIR}/out/Release-arm64/libskia.a")
			set(_ae_skia_libdir "${AE_SKIA_DIR}/out/Release-arm64")
		elseif(EXISTS "${AE_SKIA_DIR}/out/Release-x64/libskia.a")
			set(_ae_skia_libdir "${AE_SKIA_DIR}/out/Release-x64")
		endif()
	endif()

	if(_ae_skia_libdir)
		target_compile_definitions(ae_gfx PUBLIC AE_GFX_HAS_SKIA)
		# Skia headers include each other as <include/core/...>, so the SDK
		# root (not <root>/include) goes on the include path.
		target_include_directories(ae_gfx PUBLIC $<BUILD_INTERFACE:${AE_SKIA_DIR}>)
		set(_ae_skia_libs "")
		foreach(_l IN LISTS _ae_skia_libnames)
			set(_p "${_ae_skia_libdir}/${_ae_skia_prefix}${_l}${_ae_skia_ext}")
			if(EXISTS "${_p}")
				list(APPEND _ae_skia_libs "${_p}")
			endif()
		endforeach()
		target_link_libraries(ae_gfx PUBLIC ${_ae_skia_libs})
		if(_ae_skia_fetched)
			# The fetched prebuilt bundles Chrome's Cr_z_-prefixed zlib while
			# freetype inside libskia.a references unprefixed inflate symbols;
			# the shim forwards the four symbols freetype needs. Link it as
			# a separate archive AFTER libskia: as a member of libae_gfx.a
			# (before libskia.a on the link line) GNU ld discards it.
			add_library(ae_gfx_zlib_shim STATIC "${CMAKE_CURRENT_SOURCE_DIR}/src/SkiaZlibShim.cpp")
			target_link_libraries(ae_gfx PUBLIC ae_gfx_zlib_shim)
		endif()

		if(APPLE)
			foreach(_fw IN ITEMS Foundation CoreGraphics CoreText CoreServices)
				find_library(_ae_fw_${_fw} ${_fw})
				if(_ae_fw_${_fw})
					target_link_libraries(ae_gfx PUBLIC "${_ae_fw_${_fw}}")
				endif()
			endforeach()
		elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
			find_library(_ae_fontconfig fontconfig)
			if(_ae_fontconfig)
				target_link_libraries(ae_gfx PUBLIC "${_ae_fontconfig}")
			else()
				message(WARNING "Skia: fontconfig not found (install libfontconfig1-dev); "
					"text rendering may be unavailable.")
			endif()
			target_link_libraries(ae_gfx PUBLIC ${CMAKE_DL_LIBS})
			find_package(Threads REQUIRED)
			target_link_libraries(ae_gfx PUBLIC Threads::Threads)
		endif()
	else()
		message(WARNING "Skia: AE_SKIA_DIR='${AE_SKIA_DIR}' has no recognizable Skia library "
			"layout; disabling Skia (CPU fallback renderer).")
	endif()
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