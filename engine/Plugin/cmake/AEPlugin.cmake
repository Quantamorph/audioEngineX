# AEPlugin.cmake - audioEngine plugin packaging helpers.
#
# ae_add_plugin(<target> [FORMATS vst3 clap ...] [PLUGIN_NAME <name>]
#               [VENDOR <vendor>] [BUNDLE_ID <id>] [UNIQUE_ID <id>])
#
# Registers a plugin target, computes its per-format bundle layouts for the
# current platform, and writes:
#   <build>/bundles/<name>.<fmt>/bundle.manifest   (per format, POST_BUILD)
#   <build>/bundles/build-manifest.json            (configure time, all formats)
#
# Two modes: packaging mode (no SOURCES, target must already exist) writes
# bundle skeletons + manifests. Binary mode (SOURCES <files>...) creates real
# per-format targets: a CLAP module (<name>.clap, headers vendored with the
# SDK) and, when AE_VST3_SDK_DIR points at a VST3 SDK checkout, a real .vst3
# bundle via the SDK's smtg_add_vst3plugin. Without the VST3 SDK the .vst3
# target is skipped with a warning; CLAP still builds. Likewise, when
# AE_AAX_SDK_DIR points at an AAX SDK checkout, a real .aaxplugin bundle
# is built (AAXLibrary compiled from the SDK sources); without it the
# .aaxplugin target is skipped with a warning. On macOS, AE_AU_SDK_DIR
# pointing at an AudioUnitSDK checkout likewise enables a real AUv2
# .component bundle; elsewhere AU is skipped.
#
# Code signing is opt-in: set AE_SIGN_WINDOWS_CERT (Authenticode thumbprint)
# on Windows, or AE_SIGN_IDENTITY (+ AE_SIGN_NOTARIZE) on macOS, and built
# bundles are signed POST_BUILD. AAX additionally needs PACE Eden signing
# (see the generated README) - this module only signs the binary.
#
# The pure helpers below (ae_plugin_bundle_name / ae_plugin_format_buildable /
# ae_plugin_build_manifest) have no target dependency and are unit-tested in
# script mode (tests/cmake/test_aeplugin.cmake).

include_guard(GLOBAL)

# Optional override for the CLAP headers location (directory containing
# clap/clap.h). By default the vendored copy next to this file is used.
set(AE_CLAP_INCLUDE_DIR "" CACHE PATH "Path to CLAP headers (dir containing clap/clap.h)")

# Optional VST3 SDK root (directory containing public.sdk/). When unset,
# a vendored copy at <source>/third_party/vst3sdk is auto-detected (the
# audioEngine repo layout); exported bundles without a vendored SDK rely
# on AE_VST3_SDK_DIR from the preset/project settings or the environment.
set(AE_VST3_SDK_DIR "" CACHE PATH "Path to VST3 SDK root (dir containing public.sdk)")
if(NOT AE_VST3_SDK_DIR AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/vst3sdk/CMakeLists.txt")
	set(AE_VST3_SDK_DIR "${CMAKE_SOURCE_DIR}/third_party/vst3sdk" CACHE PATH "Path to VST3 SDK root (dir containing public.sdk)" FORCE)
endif()

# Optional AAX SDK root (directory containing Interfaces/AAX.h). When set,
# ae_add_plugin builds a real .aaxplugin bundle (AAXLibrary is compiled
# from the SDK sources). A vendored copy at <source>/third_party/aaxsdk
# is auto-detected when unset (audioEngine repo layout).
set(AE_AAX_SDK_DIR "" CACHE PATH "Path to AAX SDK root (dir containing Interfaces/AAX.h)")
if(NOT AE_AAX_SDK_DIR AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/aaxsdk/Interfaces/AAX.h")
	set(AE_AAX_SDK_DIR "${CMAKE_SOURCE_DIR}/third_party/aaxsdk" CACHE PATH "Path to AAX SDK root (dir containing Interfaces/AAX.h)" FORCE)
endif()

# Optional AudioUnitSDK root (macOS). When set (and building on macOS),
# ae_add_plugin builds a real AUv2 .component bundle from the AUBase
# sources in the SDK.
set(AE_AU_SDK_DIR "" CACHE PATH "Path to AudioUnitSDK root (AUBase sources)")

# Optional Skia for the editor (GPU/CPU raster, shaders, gradients).
# AE_SKIA_DIR points at a prebuilt Skia SDK root (include/core/SkCanvas.h
# + lib/skia.lib or out/Release-<arch>/skia.lib). When unset and
# AE_SKIA_FETCH is ON, a hash-pinned prebuilt (aseprite/skia m124) is
# downloaded on macOS/Linux. Windows has no fetchable /MD prebuilt (the
# available one is /MT, incompatible with /MD builds), so Windows uses
# the native canvas unless AE_SKIA_DIR points at a manual /MD Skia build.
# When Skia resolves, plugin targets get AE_GFX_HAS_SKIA and the template
# replays its display list through Skia; otherwise the native replay is
# used and the build is unaffected.
set(AE_SKIA_DIR "" CACHE PATH "Path to a prebuilt Skia SDK root (optional)")
set(AE_SKIA_FETCH ON CACHE BOOL "Download a pinned prebuilt Skia when AE_SKIA_DIR is unset")

# Optional code signing. Windows: AE_SIGN_WINDOWS_CERT is the Authenticode
# certificate thumbprint (SHA-1) passed to signtool /sha1;
# AE_SIGN_WINDOWS_TIMESTAMP_URL is the RFC3161 timestamp server.
# macOS: AE_SIGN_IDENTITY is the codesign identity; AE_SIGN_NOTARIZE=ON
# additionally runs notarytool submit + stapler staple, using
# AE_NOTARY_PROFILE (keychain profile, recommended) or the
# AE_NOTARY_APPLE_ID / AE_NOTARY_TEAM_ID / AE_NOTARY_PASSWORD triple.
set(AE_SIGN_WINDOWS_CERT "" CACHE STRING "Windows Authenticode cert thumbprint (signtool /sha1)")
set(AE_SIGN_WINDOWS_TIMESTAMP_URL "http://timestamp.digicert.com" CACHE STRING "RFC3161 timestamp URL for signtool")
set(AE_SIGN_IDENTITY "" CACHE STRING "macOS codesign identity")
set(AE_SIGN_NOTARIZE OFF CACHE BOOL "Submit macOS bundles to notarytool after codesigning")
set(AE_NOTARY_PROFILE "" CACHE STRING "Keychain profile for notarytool (recommended)")
set(AE_NOTARY_APPLE_ID "" CACHE STRING "Apple ID for notarytool (alternative to profile)")
set(AE_NOTARY_TEAM_ID "" CACHE STRING "Apple Team ID for notarytool")
set(AE_NOTARY_PASSWORD "" CACHE STRING "App-specific password for notarytool")

# ae_plugin_editor_deps(<target>)
# Links the platform libraries the generated editor scaffold needs and
# defines AE_EDITOR_HAS_X11 on Linux when X11+Cairo dev libraries exist:
#   Windows: user32/gdi32 (HWND + GDI+ replay; gdiplus via pragma lib)
#   macOS:   Cocoa/CoreGraphics/CoreText/ImageIO (NSView + CG replay).
#            Sources containing "@interface" are compiled as Objective-C++
#            so the NSView subclass in the template works; plain C++
#            sources (examples) are untouched.
#   Linux:   X11 + Cairo when found (libx11-dev libcairo2-dev); otherwise
#            a warning and the editor falls back to a stub (audio builds).
# Reads AE_SOURCES from the calling ae_add_plugin scope.
function(ae_plugin_editor_deps _tgt)
	if(WIN32)
		target_link_libraries(${_tgt} PRIVATE user32 gdi32)
	elseif(APPLE)
		target_link_libraries(${_tgt} PRIVATE
			"-framework Cocoa" "-framework CoreGraphics"
			"-framework CoreText" "-framework ImageIO")
		if(NOT CMAKE_OBJCXX_COMPILER)
			enable_language(OBJCXX)
		endif()
		foreach(_src IN LISTS AE_SOURCES)
			set(_ae_src_path "${_src}")
			if(NOT IS_ABSOLUTE "${_ae_src_path}" AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_src}")
				set(_ae_src_path "${CMAKE_CURRENT_SOURCE_DIR}/${_src}")
			endif()
			if(EXISTS "${_ae_src_path}")
				file(READ "${_ae_src_path}" _ae_src_text)
				string(FIND "${_ae_src_text}" "@interface" _ae_at)
				if(NOT _ae_at EQUAL -1)
					set_source_files_properties("${_src}" PROPERTIES LANGUAGE OBJCXX)
				endif()
			endif()
		endforeach()
	elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
		find_package(X11 QUIET)
		find_package(PkgConfig QUIET)
		set(_ae_cairo_found OFF)
		if(X11_FOUND AND PkgConfig_FOUND)
			pkg_check_modules(_ae_cairo QUIET cairo)
			if(_ae_cairo_FOUND)
				set(_ae_cairo_found ON)
			endif()
		endif()
		if(X11_FOUND AND _ae_cairo_found)
			target_compile_definitions(${_tgt} PRIVATE AE_EDITOR_HAS_X11)
			target_include_directories(${_tgt} PRIVATE ${_ae_cairo_INCLUDE_DIRS})
			target_link_libraries(${_tgt} PRIVATE X11::X11 ${_ae_cairo_LIBRARIES} ${CMAKE_DL_LIBS})
		else()
			message(WARNING "ae_add_plugin: X11/Cairo dev libraries not found - Linux editor disabled for ${_tgt} (install libx11-dev libcairo2-dev to enable)")
		endif()
	endif()
endfunction()

# ae_plugin_skia_deps(<target>)
# Links Skia into a plugin target when a Skia SDK resolves (AE_SKIA_DIR
# or the pinned prebuilt fetch on macOS/Linux) and defines
# AE_GFX_HAS_SKIA so the template replays its display list through
# Skia. No-op (native canvas) when Skia is unavailable. The fetched
# prebuilt needs the zlib shim (freetype's inflate symbols) linked
# AFTER libskia; the shim source is generated once per configure.
function(ae_plugin_skia_deps _tgt)
	if(NOT AE_SKIA_RESOLVED)
		return()
	endif()
	# Skia m124 headers need C++20 (std::remove_cvref_t, concepts).
	target_compile_features(${_tgt} PRIVATE cxx_std_20)
	target_compile_definitions(${_tgt} PRIVATE AE_GFX_HAS_SKIA)
	target_include_directories(${_tgt} PRIVATE ${AE_SKIA_INCLUDE_DIR})
	target_link_libraries(${_tgt} PRIVATE ${AE_SKIA_LIBRARIES})
	if(AE_SKIA_NEEDS_ZLIB_SHIM)
		target_link_libraries(${_tgt} PRIVATE ae_plugin_skia_zlib_shim)
	endif()
	if(APPLE)
		target_link_libraries(${_tgt} PRIVATE
			"-framework Foundation" "-framework CoreGraphics"
			"-framework CoreText" "-framework CoreServices")
	elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
		find_package(Threads QUIET)
		find_package(PkgConfig QUIET)
		set(_ae_fc_found OFF)
		if(PkgConfig_FOUND)
			pkg_check_modules(_ae_fc QUIET fontconfig)
			if(_ae_fc_FOUND)
				set(_ae_fc_found ON)
			endif()
		endif()
		if(_ae_fc_found)
			target_include_directories(${_tgt} PRIVATE ${_ae_fc_INCLUDE_DIRS})
			target_link_libraries(${_tgt} PRIVATE ${_ae_fc_LIBRARIES})
		endif()
		target_link_libraries(${_tgt} PRIVATE ${CMAKE_DL_LIBS})
		if(Threads_FOUND)
			target_link_libraries(${_tgt} PRIVATE Threads::Threads)
		endif()
	endif()
endfunction()

# ae_plugin_bundle_name(<fmt> <plugin_name> <out_var>)
# Sets <out_var> to the bundle file name for a format, e.g. "Gain.vst3".
function(ae_plugin_bundle_name fmt plugin_name out_var)
	string(TOLOWER "${fmt}" f)
	if(f STREQUAL "vst3")
		set(n "${plugin_name}.vst3")
	elseif(f STREQUAL "clap")
		set(n "${plugin_name}.clap")
	elseif(f STREQUAL "au")
		set(n "${plugin_name}.component")
	elseif(f STREQUAL "aax")
		set(n "${plugin_name}.aaxplugin")
	elseif(f STREQUAL "standalone")
		set(n "${plugin_name}")
	else()
		set(n "${plugin_name}.${f}")
	endif()
	set(${out_var} "${n}" PARENT_SCOPE)
endfunction()

# ae_plugin_format_buildable(<fmt> <out_var>)
# Sets <out_var> to ON when a real binary can be produced for the format in
# this build. VST3 and AAX have wired SDK seams; AU additionally requires
# macOS (APPLE). CLAP and Standalone need no SDK but do need plugin SOURCES;
# ae_plugin_build_manifest accounts for that (sources_given).
function(ae_plugin_format_buildable fmt out_var)
	string(TOLOWER "${fmt}" f)
	if((f STREQUAL "vst3" AND AE_VST3_SDK_DIR) OR (f STREQUAL "aax" AND AE_AAX_SDK_DIR) OR (f STREQUAL "au" AND AE_AU_SDK_DIR AND APPLE))
		set(b ON)
	else()
		set(b OFF)
	endif()
	set(${out_var} "${b}" PARENT_SCOPE)
endfunction()

# ae_plugin_windows_sign_command(<out_var> <file> [signtool])
# Sets <out_var> to the signtool command list for <file>, or "" when Windows
# signing is not configured (non-Windows, no cert, or signtool missing).
# The optional third argument overrides the signtool lookup (used by tests).
function(ae_plugin_windows_sign_command out_var file)
	set(cmd "")
	if(WIN32 AND AE_SIGN_WINDOWS_CERT)
		set(_tool "")
		if(ARGC GREATER 2)
			set(_tool "${ARGV2}")
		else()
			find_program(AE_SIGNTOOL_EXECUTABLE NAMES signtool)
			set(_tool "${AE_SIGNTOOL_EXECUTABLE}")
		endif()
		if(_tool AND NOT _tool MATCHES "-NOTFOUND$")
			set(cmd "${_tool}" sign /fd SHA256 /sha1 "${AE_SIGN_WINDOWS_CERT}")
			if(AE_SIGN_WINDOWS_TIMESTAMP_URL)
				list(APPEND cmd /tr "${AE_SIGN_WINDOWS_TIMESTAMP_URL}" /td SHA256)
			endif()
			list(APPEND cmd "${file}")
		endif()
	endif()
	set(${out_var} "${cmd}" PARENT_SCOPE)
endfunction()

# ae_plugin_macos_codesign_command(<out_var> <bundle>)
# Sets <out_var> to the codesign command list for <bundle>, or "" when macOS
# signing is not configured (non-macOS or no AE_SIGN_IDENTITY).
function(ae_plugin_macos_codesign_command out_var bundle)
	set(cmd "")
	if(APPLE AND AE_SIGN_IDENTITY)
		set(cmd "/usr/bin/codesign" --force --sign "${AE_SIGN_IDENTITY}"
			--options runtime --timestamp "${bundle}")
	endif()
	set(${out_var} "${cmd}" PARENT_SCOPE)
endfunction()

# ae_plugin_sign_target(<target> <path>)
# Adds POST_BUILD signing commands to <target> for <path> (a file on Windows,
# a bundle on macOS) when signing is configured for the current platform.
# No-op otherwise. macOS notarization (submit + staple) is added when
# AE_SIGN_NOTARIZE=ON and notary credentials are configured.
function(ae_plugin_sign_target target path)
	if(WIN32)
		ae_plugin_windows_sign_command(_cmd "${path}")
		if(_cmd)
			add_custom_command(TARGET ${target} POST_BUILD
				COMMAND ${_cmd}
				COMMENT "Signing ${path} (Authenticode)"
				VERBATIM)
		elseif(AE_SIGN_WINDOWS_CERT)
			message(WARNING "ae_add_plugin: AE_SIGN_WINDOWS_CERT set but signtool not found - skipping Authenticode for ${path}")
		endif()
	elseif(APPLE)
		ae_plugin_macos_codesign_command(_cmd "${path}")
		if(_cmd)
			add_custom_command(TARGET ${target} POST_BUILD
				COMMAND ${_cmd}
				COMMENT "Signing ${path} (codesign)"
				VERBATIM)
			if(AE_SIGN_NOTARIZE)
				set(_notary "")
				if(AE_NOTARY_PROFILE)
					set(_notary "/usr/bin/xcrun" notarytool submit "${path}"
						--keychain-profile "${AE_NOTARY_PROFILE}" --wait)
				elseif(AE_NOTARY_APPLE_ID AND AE_NOTARY_TEAM_ID AND AE_NOTARY_PASSWORD)
					set(_notary "/usr/bin/xcrun" notarytool submit "${path}"
						--apple-id "${AE_NOTARY_APPLE_ID}"
						--team-id "${AE_NOTARY_TEAM_ID}"
						--password "${AE_NOTARY_PASSWORD}" --wait)
				else()
					message(WARNING "ae_add_plugin: AE_SIGN_NOTARIZE=ON but neither AE_NOTARY_PROFILE nor AE_NOTARY_APPLE_ID/AE_NOTARY_TEAM_ID/AE_NOTARY_PASSWORD set - skipping notarization for ${path}")
				endif()
				if(_notary)
					add_custom_command(TARGET ${target} POST_BUILD
						COMMAND ${_notary}
						COMMAND /usr/bin/xcrun stapler staple "${path}"
						COMMENT "Notarizing ${path}"
						VERBATIM)
				endif()
			endif()
		endif()
	endif()
endfunction()

# ae_plugin_build_manifest(<plugin_name> <target> <formats_list> <out_var>)
# Builds the build-manifest.json text (pure). <formats_list> is a CMake list.
# Optional metadata (vendor/bundleId/uniqueId) is read from the AE_* cache vars
# set by the enclosing ae_add_plugin call, when present.
function(ae_plugin_build_manifest plugin_name target formats out_var)
	# Optional 5th arg: TRUE when ae_add_plugin was given SOURCES (real
	# per-format targets are created; CLAP is then buildable).
	set(sources_given FALSE)
	if(ARGC GREATER 4)
		set(sources_given "${ARGV4}")
	endif()
	if(AE_VST3_SDK_DIR)
		set(sdk_json "true")
	else()
		set(sdk_json "false")
	endif()
	if(AE_AAX_SDK_DIR)
		set(aax_sdk_json "true")
	else()
		set(aax_sdk_json "false")
	endif()
	if(AE_AU_SDK_DIR AND APPLE)
		set(au_sdk_json "true")
	else()
		set(au_sdk_json "false")
	endif()

	set(items "")
	foreach(f IN LISTS formats)
		ae_plugin_bundle_name("${f}" "${plugin_name}" bn)
		ae_plugin_format_buildable("${f}" buildable)
		string(TOLOWER "${f}" f_l)
		if(sources_given AND (f_l STREQUAL "clap" OR f_l STREQUAL "standalone"))
			set(buildable ON)
		endif()
		if(buildable)
			set(buildable_json "true")
		else()
			set(buildable_json "false")
		endif()
		string(APPEND items
			"    {\"format\": \"${f}\", \"bundle\": \"${bn}\", \"buildable\": ${buildable_json}},\n")
	endforeach()
	# Trim the trailing comma+newline from the last item.
	string(REGEX REPLACE ",\n$" "\n" items "${items}")

	set(json
"{\n")
	string(APPEND json
"  \"plugin\": \"${plugin_name}\",\n")
	string(APPEND json
"  \"target\": \"${target}\",\n")
	string(APPEND json
"  \"vendor\": \"${AE_VENDOR}\",\n")
	string(APPEND json
"  \"bundleId\": \"${AE_BUNDLE_ID}\",\n")
	string(APPEND json
"  \"uniqueId\": \"${AE_UNIQUE_ID}\",\n")
	string(APPEND json
"  \"vst3Sdk\": ${sdk_json},\n")
	string(APPEND json
"  \"aaxSdk\": ${aax_sdk_json},\n")
	string(APPEND json
"  \"auSdk\": ${au_sdk_json},\n")
	string(APPEND json
"  \"formats\": [\n")
	string(APPEND json "${items}")
	string(APPEND json
"  ]\n")
	string(APPEND json
"}\n")

	set(${out_var} "${json}" PARENT_SCOPE)
endfunction()

# ---------------------------------------------------------------------------
# Skia resolution (editor rendering). Mirrors the audioEngine SDK's
# engine/Graphics/CMakeLists.txt: AE_SKIA_DIR wins; otherwise a
# hash-pinned prebuilt (aseprite/skia m124) is fetched on macOS/Linux.
# Windows has no fetchable /MD prebuilt, so it stays on the native
# canvas unless AE_SKIA_DIR points at a manual /MD Skia build.
# Sets AE_SKIA_RESOLVED / AE_SKIA_INCLUDE_DIR / AE_SKIA_LIBRARIES /
# AE_SKIA_NEEDS_ZLIB_SHIM in the including scope.
# ---------------------------------------------------------------------------
set(AE_SKIA_RESOLVED OFF)
set(AE_SKIA_INCLUDE_DIR "")
set(AE_SKIA_LIBRARIES "")
set(AE_SKIA_NEEDS_ZLIB_SHIM OFF)
if(AE_SKIA_DIR AND EXISTS "${AE_SKIA_DIR}/include/core/SkCanvas.h")
	set(AE_SKIA_INCLUDE_DIR "${AE_SKIA_DIR}")
	set(AE_SKIA_RESOLVED ON)
	# Locate libs: legacy lib/ or prebuilt out/Release-<arch>/.
	set(_ae_skia_libdir "")
	if(WIN32)
		if(EXISTS "${AE_SKIA_DIR}/lib/skia.lib")
			set(_ae_skia_libdir "${AE_SKIA_DIR}/lib")
		elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$"
				AND EXISTS "${AE_SKIA_DIR}/out/Release-x64/skia.lib")
			set(_ae_skia_libdir "${AE_SKIA_DIR}/out/Release-x64")
		elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|ARM64|aarch64)$"
				AND EXISTS "${AE_SKIA_DIR}/out/Release-arm64/skia.lib")
			set(_ae_skia_libdir "${AE_SKIA_DIR}/out/Release-arm64")
		endif()
		if(_ae_skia_libdir)
			set(AE_SKIA_LIBRARIES
				"${_ae_skia_libdir}/skia.lib"
				"${_ae_skia_libdir}/skcms.lib"
				"${_ae_skia_libdir}/zlib.lib"
				"${_ae_skia_libdir}/libpng.lib"
				"${_ae_skia_libdir}/libjpeg.lib"
				"${_ae_skia_libdir}/libwebp.lib"
				"${_ae_skia_libdir}/libwebp_sse41.lib"
				"${_ae_skia_libdir}/freetype2.lib"
				"${_ae_skia_libdir}/harfbuzz.lib"
				"${_ae_skia_libdir}/icu.lib"
				"${_ae_skia_libdir}/expat.lib"
				"${_ae_skia_libdir}/wuffs.lib"
				"${_ae_skia_libdir}/bentleyottmann.lib")
		endif()
	else()
		if(EXISTS "${AE_SKIA_DIR}/lib/libskia.a")
			set(_ae_skia_libdir "${AE_SKIA_DIR}/lib")
		elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$"
				AND EXISTS "${AE_SKIA_DIR}/out/Release-arm64/libskia.a")
			set(_ae_skia_libdir "${AE_SKIA_DIR}/out/Release-arm64")
		elseif(EXISTS "${AE_SKIA_DIR}/out/Release-x64/libskia.a")
			set(_ae_skia_libdir "${AE_SKIA_DIR}/out/Release-x64")
		endif()
		if(_ae_skia_libdir)
			set(AE_SKIA_LIBRARIES
				"${_ae_skia_libdir}/libskia.a"
				"${_ae_skia_libdir}/libskcms.a"
				"${_ae_skia_libdir}/libzlib.a"
				"${_ae_skia_libdir}/libpng.a"
				"${_ae_skia_libdir}/libjpeg.a"
				"${_ae_skia_libdir}/libwebp.a"
				"${_ae_skia_libdir}/libwebp_sse41.a"
				"${_ae_skia_libdir}/libfreetype2.a"
				"${_ae_skia_libdir}/libharfbuzz.a"
				"${_ae_skia_libdir}/libicu.a"
				"${_ae_skia_libdir}/libexpat.a"
				"${_ae_skia_libdir}/libwuffs.a"
				"${_ae_skia_libdir}/libbentleyottmann.a"
				"${_ae_skia_libdir}/libdng_sdk.a"
				"${_ae_skia_libdir}/libpiex.a")
		endif()
	endif()
	if(NOT _ae_skia_libdir)
		set(AE_SKIA_RESOLVED OFF)
		message(WARNING "ae_add_plugin: Skia libs not found in ${AE_SKIA_DIR} - editor uses the native canvas")
	endif()
elseif(AE_SKIA_FETCH AND NOT WIN32)
	set(_ae_skia_tag "m124-08a5439a6b")
	set(_ae_skia_base "https://github.com/aseprite/skia/releases/download/${_ae_skia_tag}")
	set(_ae_skia_asset "")
	set(_ae_skia_hash "")
	if(APPLE AND (CMAKE_OSX_ARCHITECTURES MATCHES "arm64" OR CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$"))
		set(_ae_skia_asset "Skia-macOS-Release-arm64.zip")
		set(_ae_skia_hash "22663000967fc2c3f1a78190082228474955de02ffd13a352b39a48b204dac9a")
	elseif(APPLE)
		set(_ae_skia_asset "Skia-macOS-Release-x64.zip")
		set(_ae_skia_hash "c11c5fbfa3f8cdefa2255d37cdd1eca823d195ff61929f457a4714f1b6db500a")
	elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
		set(_ae_skia_asset "Skia-Linux-Release-x64.zip")
		set(_ae_skia_hash "a327e89b244f24cecaa34eb37544bae00d447b96c583d26ed29d6a3ad2e8a8b8")
	endif()
	if(_ae_skia_asset)
		set(_ae_skia_root "${CMAKE_BINARY_DIR}/_deps/skia/${_ae_skia_tag}")
		set(_ae_skia_zip "${_ae_skia_root}/${_ae_skia_asset}")
		if(NOT EXISTS "${_ae_skia_root}/include/core/SkCanvas.h")
			message(STATUS "ae_add_plugin: fetching Skia prebuilt ${_ae_skia_asset} ...")
			file(MAKE_DIRECTORY "${_ae_skia_root}")
			file(DOWNLOAD "${_ae_skia_base}/${_ae_skia_asset}" "${_ae_skia_zip}"
				EXPECTED_HASH "SHA256=${_ae_skia_hash}"
				STATUS _ae_skia_dl)
			list(GET _ae_skia_dl 0 _ae_skia_code)
			if(NOT _ae_skia_code EQUAL 0)
				message(WARNING "ae_add_plugin: Skia download failed - editor uses the native canvas")
			else()
				file(ARCHIVE_EXTRACT INPUT "${_ae_skia_zip}" DESTINATION "${_ae_skia_root}")
			endif()
		endif()
		if(EXISTS "${_ae_skia_root}/include/core/SkCanvas.h")
			set(AE_SKIA_INCLUDE_DIR "${_ae_skia_root}")
			set(AE_SKIA_RESOLVED ON)
			set(AE_SKIA_NEEDS_ZLIB_SHIM ON)
			# Locate libs: legacy lib/ or prebuilt out/Release-<arch>/.
			set(_ae_skia_libdir "")
			if(EXISTS "${_ae_skia_root}/lib/libskia.a")
				set(_ae_skia_libdir "${_ae_skia_root}/lib")
			elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$"
					AND EXISTS "${_ae_skia_root}/out/Release-arm64/libskia.a")
				set(_ae_skia_libdir "${_ae_skia_root}/out/Release-arm64")
			elseif(EXISTS "${_ae_skia_root}/out/Release-x64/libskia.a")
				set(_ae_skia_libdir "${_ae_skia_root}/out/Release-x64")
			endif()
			if(_ae_skia_libdir)
				set(AE_SKIA_LIBRARIES
					"${_ae_skia_libdir}/libskia.a"
					"${_ae_skia_libdir}/libskcms.a"
					"${_ae_skia_libdir}/libzlib.a"
					"${_ae_skia_libdir}/libpng.a"
					"${_ae_skia_libdir}/libjpeg.a"
					"${_ae_skia_libdir}/libwebp.a"
					"${_ae_skia_libdir}/libwebp_sse41.a"
					"${_ae_skia_libdir}/libfreetype2.a"
					"${_ae_skia_libdir}/libharfbuzz.a"
					"${_ae_skia_libdir}/libicu.a"
					"${_ae_skia_libdir}/libexpat.a"
					"${_ae_skia_libdir}/libwuffs.a"
					"${_ae_skia_libdir}/libbentleyottmann.a"
					"${_ae_skia_libdir}/libdng_sdk.a"
					"${_ae_skia_libdir}/libpiex.a")
			else()
				set(AE_SKIA_RESOLVED OFF)
				message(WARNING "ae_add_plugin: Skia libs not found in ${_ae_skia_root} - editor uses the native canvas")
			endif()
		endif()
	endif()
endif()
if(AE_SKIA_RESOLVED)
	# Keep only libs that actually exist: a from-source build (ninja skia)
	# compiles icu/bentleyottmann into skia.lib instead of shipping them as
	# separate archives, while the prebuilt ships them separately. Mirrors
	# the SDK's engine/Graphics/CMakeLists.txt EXISTS filter.
	set(_ae_skia_existing "")
	foreach(_ae_lib IN LISTS AE_SKIA_LIBRARIES)
		if(EXISTS "${_ae_lib}")
			list(APPEND _ae_skia_existing "${_ae_lib}")
		endif()
	endforeach()
	set(AE_SKIA_LIBRARIES "${_ae_skia_existing}")
	message(STATUS "ae_add_plugin: Skia enabled for the editor (AE_GFX_HAS_SKIA)")
	# The fetched prebuilt's freetype needs 4 inflate symbols that the
	# prebuilt zlib does not export; the shim forwards them to the real
	# zlib. It must link AFTER libskia (static link order).
	if(AE_SKIA_NEEDS_ZLIB_SHIM AND NOT TARGET ae_plugin_skia_zlib_shim)
		# enable_language/add_library are not scriptable: the
		# ae_plugin_test_aeplugin script includes this file with cmake -P
		# (pure-helper checks only; the mini-project configure in project
		# mode creates the shim target).
		if(NOT CMAKE_SCRIPT_MODE_FILE)
			# The shim is C; make sure C is enabled (the SDK is CXX-only,
			# the ae_plugin_test_aeplugin mini-project is C-only).
			if(NOT CMAKE_C_COMPILER)
				enable_language(C)
			endif()
			set(_ae_shim_dir "${CMAKE_BINARY_DIR}/_deps/skia/zlib_shim")
			file(MAKE_DIRECTORY "${_ae_shim_dir}")
			file(WRITE "${_ae_shim_dir}/SkiaZlibShim.c"
"/* Forwards the inflate symbols freetype needs to the prebuilt zlib. */\n"
"/* The pinned prebuilt bundles Chrome's zlib with Cr_z_-prefixed symbols; */\n"
"/* freetype references unprefixed symbols. These forwards bridge the gap. */\n"
"int Cr_z_inflateInit2_(void* strm, int windowBits, const char* version, int stream_size);\n"
"int Cr_z_inflateEnd(void* strm);\n"
"int Cr_z_inflateReset(void* strm);\n"
"int Cr_z_inflate(void* strm, int flush);\n"
"int inflateInit2_(void* strm, int windowBits, const char* version, int stream_size) {\n"
"	return Cr_z_inflateInit2_(strm, windowBits, version, stream_size);\n"
"}\n"
"int inflateEnd(void* strm) { return Cr_z_inflateEnd(strm); }\n"
"int inflateReset(void* strm) { return Cr_z_inflateReset(strm); }\n"
"int inflate(void* strm, int flush) { return Cr_z_inflate(strm, flush); }\n")
			if(EXISTS "${_ae_shim_dir}/SkiaZlibShim.c")
				add_library(ae_plugin_skia_zlib_shim STATIC "${_ae_shim_dir}/SkiaZlibShim.c")
			endif()
		endif()
	endif()
endif()

# ae_plugin_add_format_targets(<target> <formats_list> <bundle_root>)
# Binary mode: creates the real per-format library targets from AE_SOURCES
# (read from the enclosing ae_add_plugin call). CLAP always builds (vendored
# headers); VST3 builds when AE_VST3_SDK_DIR is configured; AAX builds when
# AE_AAX_SDK_DIR is configured; AU builds on macOS when AE_AU_SDK_DIR is
# configured.
function(ae_plugin_add_format_targets target formats bundle_root)
	foreach(fmt IN LISTS formats)
		string(TOLOWER "${fmt}" fmt_l)
		if(fmt_l STREQUAL "clap")
			# Locate CLAP headers: explicit override, bundle-local copy, then
			# SDK-relative layouts (repo tree and installed SDK).
			set(_clap_inc "")
			foreach(_cand
					"${AE_CLAP_INCLUDE_DIR}"
					"${CMAKE_CURRENT_LIST_DIR}/third_party/clap/include"
					"${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../third_party/clap/include"
					"${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../../include")
				if(_cand AND EXISTS "${_cand}/clap/clap.h")
					set(_clap_inc "${_cand}")
					break()
				endif()
			endforeach()
			if(NOT _clap_inc)
				message(FATAL_ERROR
					"ae_add_plugin: CLAP headers not found. Copy them to "
					"<bundle>/third_party/clap/include or set AE_CLAP_INCLUDE_DIR "
					"to the directory containing clap/clap.h.")
			endif()
			add_library(${target}_clap MODULE ${AE_SOURCES})
			target_include_directories(${target}_clap PRIVATE "${_clap_inc}")
			target_compile_definitions(${target}_clap PRIVATE AE_FORMAT_CLAP)
			target_compile_features(${target}_clap PRIVATE cxx_std_17)
			# Editor scaffold (clap.gui): HWND/GDI+ (Windows), NSView/CG
			# (macOS), X11/Cairo (Linux) - see ae_plugin_editor_deps.
			ae_plugin_editor_deps(${target}_clap)
			ae_plugin_skia_deps(${target}_clap)
			if(APPLE)
				set(_clap_out "${bundle_root}/${AE_PLUGIN_NAME}.clap/Contents/MacOS")
			else()
				set(_clap_out "${bundle_root}")
			endif()
			# Per-target implib dir: CLAP/VST3/AAX share OUTPUT_NAME, so the
			# default lib/<name>.lib would collide under parallel builds.
			set_target_properties(${target}_clap PROPERTIES
				OUTPUT_NAME "${AE_PLUGIN_NAME}"
				PREFIX ""
				SUFFIX ".clap"
				LIBRARY_OUTPUT_DIRECTORY "${_clap_out}"
				RUNTIME_OUTPUT_DIRECTORY "${_clap_out}"
				ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/ae_implib/${target}_clap")
			# Ship the sliced-UI assets next to the .clap so the editor can
			# resolve them module-relatively (installed bundles included).
			foreach(_ae_asset_sub "Ui Backgrounds" "Custom Ui Elements")
				if(EXISTS "${CMAKE_SOURCE_DIR}/UI Generation/${_ae_asset_sub}")
					add_custom_command(TARGET ${target}_clap POST_BUILD
						COMMAND ${CMAKE_COMMAND} -E copy_directory
							"${CMAKE_SOURCE_DIR}/UI Generation/${_ae_asset_sub}"
							"$<TARGET_FILE_DIR:${target}_clap>/UI Generation/${_ae_asset_sub}"
						COMMENT "Copying UI Generation/${_ae_asset_sub} for ${AE_PLUGIN_NAME} (CLAP)"
						VERBATIM)
				endif()
			endforeach()
			message(STATUS "ae_add_plugin: CLAP target ${target}_clap -> ${_clap_out}/${AE_PLUGIN_NAME}.clap")
			if(WIN32)
				ae_plugin_sign_target(${target}_clap "$<TARGET_FILE:${target}_clap>")
			elseif(APPLE)
				if(CMAKE_CONFIGURATION_TYPES)
					ae_plugin_sign_target(${target}_clap "${bundle_root}/$<CONFIG>/${AE_PLUGIN_NAME}.clap")
				else()
					ae_plugin_sign_target(${target}_clap "${bundle_root}/${AE_PLUGIN_NAME}.clap")
				endif()
			endif()
		elseif(fmt_l STREQUAL "vst3")
			if(NOT AE_VST3_SDK_DIR)
				message(WARNING "ae_add_plugin: VST3 SDK not configured (set AE_VST3_SDK_DIR to the VST3 SDK root) - skipping .vst3 target for ${AE_PLUGIN_NAME}")
			else()
				if(NOT TARGET sdk)
					set(SMTG_ENABLE_VSTGUI_SUPPORT OFF CACHE BOOL "" FORCE)
					set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF CACHE BOOL "" FORCE)
					set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES OFF CACHE BOOL "" FORCE)
					set(SMTG_RUN_VST_VALIDATOR OFF CACHE BOOL "" FORCE)
					if(NOT DEFINED SMTG_CREATE_BUNDLE_FOR_WINDOWS)
						set(SMTG_CREATE_BUNDLE_FOR_WINDOWS ON CACHE BOOL "" FORCE)
					endif()
					add_subdirectory("${AE_VST3_SDK_DIR}" "${CMAKE_BINARY_DIR}/vst3sdk" EXCLUDE_FROM_ALL)
				endif()
				smtg_add_vst3plugin(${target}_vst3 PACKAGE_NAME "${AE_PLUGIN_NAME}" SOURCES_LIST ${AE_SOURCES})
				# smtg_target_add_library_main only adds the platform entry
				# file (linuxmain/macmain/dllmain: ModuleEntry/bundleEntry)
				# when public_sdk_SOURCE_DIR is visible in the caller's
				# directory scope. The SDK sets it in its own child scope
				# during add_subdirectory above, so it is empty here and
				# the entry file is silently skipped - hosts then fail to
				# load the bundle. Add it ourselves in that case.
				if(NOT public_sdk_SOURCE_DIR)
					if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
						target_sources(${target}_vst3 PRIVATE
							"${AE_VST3_SDK_DIR}/public.sdk/source/main/linuxmain.cpp")
					elseif(APPLE)
						target_sources(${target}_vst3 PRIVATE
							"${AE_VST3_SDK_DIR}/public.sdk/source/main/macmain.cpp")
					elseif(WIN32)
						target_sources(${target}_vst3 PRIVATE
							"${AE_VST3_SDK_DIR}/public.sdk/source/main/dllmain.cpp")
					endif()
				endif()
				if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
					# Belt and braces: ModuleEntry/GetPluginFactory must be
					# exported for hosts and moduleinfotool validation.
					set_target_properties(${target}_vst3 PROPERTIES
						CXX_VISIBILITY_PRESET default
						C_VISIBILITY_PRESET default
						VISIBILITY_INLINES_HIDDEN OFF)
				endif()
				set_target_properties(${target}_vst3 PROPERTIES
					ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/ae_implib/${target}_vst3")
				target_link_libraries(${target}_vst3 PRIVATE sdk)
				# SingleComponentEffect (used by the export template) is not
				# part of the sdk lib; add its implementation, like the
				# SDK's again_simple example does.
				if(EXISTS "${AE_VST3_SDK_DIR}/public.sdk/source/vst/vstsinglecomponenteffect.cpp")
					target_sources(${target}_vst3 PRIVATE
						"${AE_VST3_SDK_DIR}/public.sdk/source/vst/vstsinglecomponenteffect.cpp")
				endif()
				# The SDK sets LIBRARY_OUTPUT_DIRECTORY_<CONFIG> by iterating
				# CMAKE_CONFIGURATION_TYPES, which is empty for single-config
				# generators (Ninja): the .vst3 DLL then lands outside the
				# bundle and moduleinfotool cannot load it. Set it for the
				# active build type, mirroring the SDK's per-config path.
				if(WIN32 AND NOT CMAKE_CONFIGURATION_TYPES AND CMAKE_BUILD_TYPE)
					get_target_property(_ae_bin_dir ${target}_vst3 SMTG_PLUGIN_BINARY_DIR)
					get_target_property(_ae_pkg_name ${target}_vst3 SMTG_PLUGIN_PACKAGE_NAME)
					get_target_property(_ae_win_arch ${target}_vst3 SMTG_WIN_ARCHITECTURE_NAME)
					if(_ae_bin_dir AND _ae_pkg_name AND _ae_win_arch)
						string(TOUPPER "${CMAKE_BUILD_TYPE}" _ae_cfg_upper)
						set_target_properties(${target}_vst3 PROPERTIES
							LIBRARY_OUTPUT_DIRECTORY_${_ae_cfg_upper}
								"${_ae_bin_dir}/${CMAKE_BUILD_TYPE}/${_ae_pkg_name}/Contents/${_ae_win_arch}")
					endif()
				endif()
				target_compile_definitions(${target}_vst3 PRIVATE AE_FORMAT_VST3)
				target_compile_features(${target}_vst3 PRIVATE cxx_std_17)
				# Editor scaffold view (IPlugView): platform editor deps
				# (see ae_plugin_editor_deps).
				ae_plugin_editor_deps(${target}_vst3)
				ae_plugin_skia_deps(${target}_vst3)
				get_target_property(_pkg_path ${target}_vst3 SMTG_PLUGIN_PACKAGE_PATH)
				if(_pkg_path)
					# Mirror the CLAP layout: bundles/<CONFIG>/<name>.vst3 for
					# multi-config generators, bundles/<name>.vst3 otherwise.
					if(CMAKE_CONFIGURATION_TYPES)
						set(_vst3_dest "${bundle_root}/$<CONFIG>/${AE_PLUGIN_NAME}.vst3")
					else()
						set(_vst3_dest "${bundle_root}/${AE_PLUGIN_NAME}.vst3")
					endif()
					add_custom_command(TARGET ${target}_vst3 POST_BUILD
						COMMAND ${CMAKE_COMMAND} -E copy_directory "${_pkg_path}" "${_vst3_dest}"
						COMMENT "Copying VST3 bundle for ${AE_PLUGIN_NAME} -> ${bundle_root}"
						VERBATIM)
					# Ship the sliced-UI assets inside the .vst3 bundle so
					# the editor resolves them module-relatively anywhere.
					# Copy to BOTH the bundles/ destination and the SMTG
					# package path: hosts often load via the SMTG user
					# folder link, whose tree otherwise has no assets and
					# whose walk-up can never reach the project folder.
					foreach(_ae_asset_sub "Ui Backgrounds" "Custom Ui Elements")
						if(EXISTS "${CMAKE_SOURCE_DIR}/UI Generation/${_ae_asset_sub}")
							add_custom_command(TARGET ${target}_vst3 POST_BUILD
								COMMAND ${CMAKE_COMMAND} -E copy_directory
									"${CMAKE_SOURCE_DIR}/UI Generation/${_ae_asset_sub}"
									"${_vst3_dest}/UI Generation/${_ae_asset_sub}"
								COMMENT "Copying UI Generation/${_ae_asset_sub} for ${AE_PLUGIN_NAME} (VST3)"
								VERBATIM)
							add_custom_command(TARGET ${target}_vst3 POST_BUILD
								COMMAND ${CMAKE_COMMAND} -E copy_directory
									"${CMAKE_SOURCE_DIR}/UI Generation/${_ae_asset_sub}"
									"${_pkg_path}/UI Generation/${_ae_asset_sub}"
								COMMENT "Copying UI Generation/${_ae_asset_sub} for ${AE_PLUGIN_NAME} (VST3 package)"
								VERBATIM)
						endif()
					endforeach()
				endif()
				if(WIN32)
					get_target_property(_ae_sign_arch ${target}_vst3 SMTG_WIN_ARCHITECTURE_NAME)
					if(NOT _ae_sign_arch)
						set(_ae_sign_arch "x86_64-win")
					endif()
					if(CMAKE_CONFIGURATION_TYPES)
						set(_vst3_sign "${bundle_root}/$<CONFIG>/${AE_PLUGIN_NAME}.vst3/Contents/${_ae_sign_arch}/${AE_PLUGIN_NAME}.vst3")
					else()
						set(_vst3_sign "${bundle_root}/${AE_PLUGIN_NAME}.vst3/Contents/${_ae_sign_arch}/${AE_PLUGIN_NAME}.vst3")
					endif()
					ae_plugin_sign_target(${target}_vst3 "${_vst3_sign}")
				elseif(APPLE)
					ae_plugin_sign_target(${target}_vst3 "${bundle_root}/${AE_PLUGIN_NAME}.vst3")
				endif()
			endif()
		elseif(fmt_l STREQUAL "aax")
			if(NOT AE_AAX_SDK_DIR)
				message(WARNING "ae_add_plugin: AAX SDK not configured (set AE_AAX_SDK_DIR to the AAX SDK root) - skipping .aaxplugin target for ${AE_PLUGIN_NAME}")
			elseif(NOT EXISTS "${AE_AAX_SDK_DIR}/Interfaces/AAX.h")
				message(WARNING "ae_add_plugin: AE_AAX_SDK_DIR '${AE_AAX_SDK_DIR}' does not contain Interfaces/AAX.h - skipping .aaxplugin target for ${AE_PLUGIN_NAME}")
			else()
				# AAXLibrary ships as sources in the SDK (no prebuilt .lib);
				# build it once as a static library from the SDK sources.
				if(NOT TARGET ae_aaxlibrary)
					file(GLOB _aax_lib_srcs
						"${AE_AAX_SDK_DIR}/Libs/AAXLibrary/source/*.cpp"
						"${AE_AAX_SDK_DIR}/Interfaces/ACF/CACFClassFactory.cpp")
					if(APPLE)
						file(GLOB _aax_lib_srcs_mm
							"${AE_AAX_SDK_DIR}/Libs/AAXLibrary/source/*.mm")
						list(APPEND _aax_lib_srcs ${_aax_lib_srcs_mm})
					endif()
					add_library(ae_aaxlibrary STATIC ${_aax_lib_srcs})
					target_include_directories(ae_aaxlibrary PUBLIC
						"${AE_AAX_SDK_DIR}/Interfaces"
						"${AE_AAX_SDK_DIR}/Interfaces/ACF"
						"${AE_AAX_SDK_DIR}/Libs/AAXLibrary/include")
					target_compile_definitions(ae_aaxlibrary PRIVATE
						I18N_LIB PLUGIN_SDK_BUILD AAX_PLUGIN_BUILD
						_CRT_SECURE_NO_DEPRECATE _SCL_SECURE_NO_DEPRECATE)
					if(WIN32)
						target_compile_definitions(ae_aaxlibrary PRIVATE WIN32 _WINDOWS)
					endif()
					target_compile_features(ae_aaxlibrary PRIVATE cxx_std_17)
					if(WIN32)
						target_link_libraries(ae_aaxlibrary PUBLIC odbc32 odbccp32 psapi)
					endif()
					if(APPLE)
						target_link_libraries(ae_aaxlibrary PUBLIC "-framework Foundation")
					endif()
				endif()
				add_library(${target}_aax MODULE ${AE_SOURCES}
					"${AE_AAX_SDK_DIR}/Interfaces/AAX_Exports.cpp")
				target_include_directories(${target}_aax PRIVATE
					"${AE_AAX_SDK_DIR}/Interfaces"
					"${AE_AAX_SDK_DIR}/Interfaces/ACF"
					"${AE_AAX_SDK_DIR}/Libs/AAXLibrary/include")
				target_compile_definitions(${target}_aax PRIVATE AE_FORMAT_AAX
					_CRT_SECURE_NO_DEPRECATE _SCL_SECURE_NO_DEPRECATE)
				if(WIN32)
					target_compile_definitions(${target}_aax PRIVATE WIN32 _WINDOWS WINDOWS_VERSION)
				endif()
				target_link_libraries(${target}_aax PRIVATE ae_aaxlibrary)
				target_compile_features(${target}_aax PRIVATE cxx_std_17)
				ae_plugin_skia_deps(${target}_aax)
				if(APPLE)
					set(_aax_platform_dir "MacOS")
				else()
					set(_aax_platform_dir "x64")
				endif()
				set(_aax_out "${bundle_root}/${AE_PLUGIN_NAME}.aaxplugin/Contents/${_aax_platform_dir}")
				set_target_properties(${target}_aax PROPERTIES
					OUTPUT_NAME "${AE_PLUGIN_NAME}"
					PREFIX ""
					SUFFIX ".aaxplugin"
					ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/ae_implib/${target}_aax")
				# Multi-config generators append the configuration name to
				# LIBRARY_OUTPUT_DIRECTORY; pin every config to the bundle
				# layout Pro Tools expects (Contents/<platform>/).
				if(CMAKE_CONFIGURATION_TYPES)
					foreach(_cfg IN LISTS CMAKE_CONFIGURATION_TYPES)
						string(TOUPPER "${_cfg}" _cfg_upper)
						set_target_properties(${target}_aax PROPERTIES
							LIBRARY_OUTPUT_DIRECTORY_${_cfg_upper} "${_aax_out}"
							RUNTIME_OUTPUT_DIRECTORY_${_cfg_upper} "${_aax_out}")
					endforeach()
				else()
					set_target_properties(${target}_aax PROPERTIES
						LIBRARY_OUTPUT_DIRECTORY "${_aax_out}"
						RUNTIME_OUTPUT_DIRECTORY "${_aax_out}")
				endif()
				# Bundle resources: page table next to the first source,
				# plus the SDK's PlugIn.ico at the bundle root.
				set(_aax_resources "${bundle_root}/${AE_PLUGIN_NAME}.aaxplugin/Contents/Resources")
				add_custom_command(TARGET ${target}_aax POST_BUILD
					COMMAND ${CMAKE_COMMAND} -E make_directory "${_aax_resources}"
					COMMENT "Packaging AAX bundle for ${AE_PLUGIN_NAME} -> ${bundle_root}/${AE_PLUGIN_NAME}.aaxplugin"
					VERBATIM)
				list(GET AE_SOURCES 0 _aax_first_src)
				get_filename_component(_aax_src_dir "${_aax_first_src}" DIRECTORY)
				if(_aax_src_dir AND NOT IS_ABSOLUTE "${_aax_src_dir}")
					set(_aax_src_dir "${CMAKE_CURRENT_SOURCE_DIR}/${_aax_src_dir}")
				endif()
				if(_aax_src_dir AND EXISTS "${_aax_src_dir}/${AE_PLUGIN_NAME}Pages.xml")
					add_custom_command(TARGET ${target}_aax POST_BUILD
						COMMAND ${CMAKE_COMMAND} -E copy_if_different
							"${_aax_src_dir}/${AE_PLUGIN_NAME}Pages.xml"
							"${_aax_resources}/${AE_PLUGIN_NAME}Pages.xml"
						VERBATIM)
				endif()
				if(EXISTS "${AE_AAX_SDK_DIR}/Utilities/PlugIn.ico")
					add_custom_command(TARGET ${target}_aax POST_BUILD
						COMMAND ${CMAKE_COMMAND} -E copy_if_different
							"${AE_AAX_SDK_DIR}/Utilities/PlugIn.ico"
							"${bundle_root}/${AE_PLUGIN_NAME}.aaxplugin/PlugIn.ico"
						VERBATIM)
				endif()
				message(STATUS "ae_add_plugin: AAX target ${target}_aax -> ${_aax_out}/${AE_PLUGIN_NAME}.aaxplugin")
				if(WIN32)
					ae_plugin_sign_target(${target}_aax "$<TARGET_FILE:${target}_aax>")
				elseif(APPLE)
					ae_plugin_sign_target(${target}_aax "${bundle_root}/${AE_PLUGIN_NAME}.aaxplugin")
				endif()
				if(AE_SIGN_WINDOWS_CERT OR AE_SIGN_IDENTITY)
					message(STATUS "ae_add_plugin: AAX binaries also need PACE Eden signing (see generated README) - ae_add_plugin only Authenticode/codesigns the binary")
				endif()
			endif()
		elseif(fmt_l STREQUAL "au")
			if(NOT APPLE)
				message(STATUS "ae_add_plugin: AU requires macOS - skipping .component target for ${AE_PLUGIN_NAME}")
			elseif(NOT AE_AU_SDK_DIR)
				message(WARNING "ae_add_plugin: AudioUnitSDK not configured (set AE_AU_SDK_DIR to the AudioUnitSDK root) - skipping .component target for ${AE_PLUGIN_NAME}")
			else()
				# AUBase ships as sources in the AudioUnitSDK; compile the
				# AUBase implementation files (under the SDK's AUBase folder)
				# into the plugin module.
				file(GLOB_RECURSE _au_srcs
					"${AE_AU_SDK_DIR}/*.cpp"
					"${AE_AU_SDK_DIR}/*.mm")
				list(FILTER _au_srcs INCLUDE REGEX "/(AUBase|AudioUnitSDK)/[^/]+\\.(cpp|mm)$")
				if(NOT _au_srcs)
					message(WARNING "ae_add_plugin: no AUBase sources found under AE_AU_SDK_DIR '${AE_AU_SDK_DIR}' (expected an AudioUnitSDK checkout) - skipping .component target for ${AE_PLUGIN_NAME}")
				else()
					set(_au_inc_dirs "")
					foreach(_au_hdr IN ITEMS AUBase.h AUEffectBase.h AUMusicDeviceBase.h MusicDeviceBase.h AUInputElement.h AUOutputElement.h AUBuffer.h AUDispatch.h AUPlugInDispatch.h)
						file(GLOB_RECURSE _au_hdr_found "${AE_AU_SDK_DIR}/${_au_hdr}")
						foreach(_f IN LISTS _au_hdr_found)
							get_filename_component(_d "${_f}" DIRECTORY)
							list(APPEND _au_inc_dirs "${_d}")
							# apple/AudioUnitSDK headers include
							# <AudioUnitSDK/...>, so the parent dir
							# (e.g. include/) must be searchable too.
							get_filename_component(_p "${_d}" DIRECTORY)
							list(APPEND _au_inc_dirs "${_p}")
						endforeach()
					endforeach()
					if(EXISTS "${AE_AU_SDK_DIR}/CoreAudio/Public")
						list(APPEND _au_inc_dirs "${AE_AU_SDK_DIR}/CoreAudio/Public")
					endif()
					if(_au_inc_dirs)
						list(REMOVE_DUPLICATES _au_inc_dirs)
					endif()
					add_library(${target}_au MODULE ${AE_SOURCES} ${_au_srcs})
					target_include_directories(${target}_au PRIVATE ${_au_inc_dirs})
					target_compile_definitions(${target}_au PRIVATE AE_FORMAT_AU)
					target_compile_features(${target}_au PRIVATE cxx_std_23)
					target_link_libraries(${target}_au PRIVATE
						"-framework AudioUnit"
						"-framework CoreAudio"
						"-framework CoreFoundation"
						"-framework Cocoa")
					ae_plugin_skia_deps(${target}_au)
					set(_au_out "${bundle_root}/${AE_PLUGIN_NAME}.component/Contents/MacOS")
					set_target_properties(${target}_au PROPERTIES
						OUTPUT_NAME "${AE_PLUGIN_NAME}"
						PREFIX ""
						SUFFIX "")
					# Multi-config generators append the configuration name to
					# LIBRARY_OUTPUT_DIRECTORY; pin every config to the bundle
					# layout hosts expect (Contents/MacOS/).
					if(CMAKE_CONFIGURATION_TYPES)
						foreach(_cfg IN LISTS CMAKE_CONFIGURATION_TYPES)
							string(TOUPPER "${_cfg}" _cfg_upper)
							set_target_properties(${target}_au PROPERTIES
								LIBRARY_OUTPUT_DIRECTORY_${_cfg_upper} "${_au_out}"
								RUNTIME_OUTPUT_DIRECTORY_${_cfg_upper} "${_au_out}")
						endforeach()
					else()
						set_target_properties(${target}_au PROPERTIES
							LIBRARY_OUTPUT_DIRECTORY "${_au_out}"
							RUNTIME_OUTPUT_DIRECTORY "${_au_out}")
					endif()
					# Info.plist (AUv2 component registration) generated from
					# the Plugin Setup AU fields. factoryFunction must match
					# AeAUFactory in PluginEntry.cpp. The Designer stores the
					# AU type as a kAudioUnitType_* token; the plist needs
					# the FourCC, so map it here (FourCCs pass through).
					set(_au_type "${AE_AU_MAIN_TYPE}")
					if(_au_type STREQUAL "kAudioUnitType_Effect")
						set(_au_type "aufx")
					elseif(_au_type STREQUAL "kAudioUnitType_MusicEffect")
						set(_au_type "aumf")
					elseif(_au_type STREQUAL "kAudioUnitType_MusicDevice")
						set(_au_type "aumu")
					elseif(_au_type STREQUAL "kAudioUnitType_Generator")
						set(_au_type "aupr")
					elseif(_au_type STREQUAL "kAudioUnitType_FormatConverter")
						set(_au_type "aufc")
					elseif(_au_type STREQUAL "kAudioUnitType_MIDIProcessor")
						set(_au_type "aumi")
					endif()
					# Info.plist (AUv2 component registration) generated from
					# the Plugin Setup AU fields. factoryFunction must match
					# AeAUFactory in PluginEntry.cpp.
					file(WRITE "${bundle_root}/${AE_PLUGIN_NAME}.component/Contents/Info.plist"
"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n<plist version=\"1.0\">\n<dict>\n\t<key>CFBundleDevelopmentRegion</key>\n\t<string>en</string>\n\t<key>CFBundleExecutable</key>\n\t<string>${AE_PLUGIN_NAME}</string>\n\t<key>CFBundleIdentifier</key>\n\t<string>${AE_BUNDLE_ID}</string>\n\t<key>CFBundleInfoDictionaryVersion</key>\n\t<string>6.0</string>\n\t<key>CFBundleName</key>\n\t<string>${AE_PLUGIN_NAME}</string>\n\t<key>CFBundlePackageType</key>\n\t<string>BNDL</string>\n\t<key>CFBundleShortVersionString</key>\n\t<string>${AE_VERSION}</string>\n\t<key>CFBundleVersion</key>\n\t<string>${AE_VERSION}</string>\n\t<key>AudioComponents</key>\n\t<array>\n\t\t<dict>\n\t\t\t<key>type</key>\n\t\t\t<string>${_au_type}</string>\n\t\t\t<key>subtype</key>\n\t\t\t<string>${AE_AU_SUBTYPE}</string>\n\t\t\t<key>manufacturer</key>\n\t\t\t<string>${AE_MANUFACTURER_CODE}</string>\n\t\t\t<key>name</key>\n\t\t\t<string>${AE_VENDOR}: ${AE_PLUGIN_NAME}</string>\n\t\t\t<key>factoryFunction</key>\n\t\t\t<string>AeAUFactory</string>\n\t\t\t<key>sandboxSafe</key>\n\t\t\t<true/>\n\t\t\t<key>version</key>\n\t\t\t<string>${AE_VERSION}</string>\n\t\t</dict>\n\t</array>\n\t<key>AudioUnitViewClass</key>\n\t<string>AeAUView</string>\n</dict>\n</plist>\n")
					message(STATUS "ae_add_plugin: AU target ${target}_au -> ${_au_out}/${AE_PLUGIN_NAME}")
										# Ship sliced-UI assets next to the AU binary so the
										# Cocoa editor view resolves them module-relatively.
										foreach(_ae_asset_sub "Ui Backgrounds" "Custom Ui Elements")
											if(EXISTS "${CMAKE_SOURCE_DIR}/UI Generation/${_ae_asset_sub}")
												add_custom_command(TARGET ${target}_au POST_BUILD
													COMMAND ${CMAKE_COMMAND} -E copy_directory
														"${CMAKE_SOURCE_DIR}/UI Generation/${_ae_asset_sub}"
														"$<TARGET_FILE_DIR:${target}_au>/UI Generation/${_ae_asset_sub}"
													COMMENT "Copying UI Generation/${_ae_asset_sub} for ${AE_PLUGIN_NAME} (AU)"
													VERBATIM)
											endif()
										endforeach()
					ae_plugin_sign_target(${target}_au "${bundle_root}/${AE_PLUGIN_NAME}.component")
					endif()
				endif()
			elseif(fmt_l STREQUAL "standalone")
				# Standalone: interactive desktop app (live audio via miniaudio,
				# native window hosting the editor) + headless CLI modes
				# (--offline WAV render, --screenshot editor PNG). Needs no
				# SDK, but does need SOURCES (binary mode) - without them
				# there is nothing to link.
				if(NOT AE_SOURCES)
					message(WARNING "ae_add_plugin: standalone format needs SOURCES (binary mode) - skipping standalone target for ${AE_PLUGIN_NAME}")
				else()
					add_executable(${target}_standalone ${AE_SOURCES})
					# Editor scaffold (headless AE_EDITOR_SCREENSHOT render)
					# needs the same platform libs as the DAW editors.
					ae_plugin_editor_deps(${target}_standalone)
					ae_plugin_skia_deps(${target}_standalone)
					target_compile_definitions(${target}_standalone PRIVATE AE_FORMAT_STANDALONE)
					target_compile_features(${target}_standalone PRIVATE cxx_std_17)
					# miniaudio (single-header, MIT): live audio I/O for the
					# interactive standalone app. Vendored in
					# third_party/miniaudio/ (copied into the bundle by the
					# Designer export). MINIAUDIO_IMPLEMENTATION is defined
					# in the standalone wrapper TU.
					set(_ae_miniaudio_dir "${CMAKE_CURRENT_SOURCE_DIR}/third_party/miniaudio")
					if(EXISTS "${_ae_miniaudio_dir}/miniaudio.h")
						target_include_directories(${target}_standalone PRIVATE "${_ae_miniaudio_dir}")
						if(WIN32)
							target_link_libraries(${target}_standalone PRIVATE ole32 winmm)
						elseif(APPLE)
							find_library(_ae_coreaudio CoreAudio)
							find_library(_ae_audiotoolbox AudioToolbox)
							find_library(_ae_corefoundation CoreFoundation)
							if(_ae_coreaudio)
								target_link_libraries(${target}_standalone PRIVATE "${_ae_coreaudio}")
							endif()
							if(_ae_audiotoolbox)
								target_link_libraries(${target}_standalone PRIVATE "${_ae_audiotoolbox}")
							endif()
							if(_ae_corefoundation)
								target_link_libraries(${target}_standalone PRIVATE "${_ae_corefoundation}")
							endif()
						else()
							find_package(Threads REQUIRED)
							target_link_libraries(${target}_standalone PRIVATE Threads::Threads ${CMAKE_DL_LIBS} m)
						endif()
					else()
						message(WARNING "ae_add_plugin: miniaudio.h not found in ${_ae_miniaudio_dir} - standalone will build in headless-only mode (no live audio)")
					endif()
					set_target_properties(${target}_standalone PROPERTIES
						OUTPUT_NAME "${AE_PLUGIN_NAME}"
						RUNTIME_OUTPUT_DIRECTORY "${bundle_root}"
						WIN32_EXECUTABLE TRUE)
					# Multi-config generators append the configuration name to
					# RUNTIME_OUTPUT_DIRECTORY; pin every config to bundles/.
					if(CMAKE_CONFIGURATION_TYPES)
						foreach(_cfg IN LISTS CMAKE_CONFIGURATION_TYPES)
							string(TOUPPER "${_cfg}" _cfg_upper)
							set_target_properties(${target}_standalone PROPERTIES
								RUNTIME_OUTPUT_DIRECTORY_${_cfg_upper} "${bundle_root}")
						endforeach()
					endif()
					message(STATUS "ae_add_plugin: Standalone target ${target}_standalone -> ${bundle_root}/${AE_PLUGIN_NAME}")
					ae_plugin_sign_target(${target}_standalone "$<TARGET_FILE:${target}_standalone>")
				endif()
			else()
				message(WARNING "ae_add_plugin: format '${fmt_l}' has no binary target yet (skeleton only) for ${AE_PLUGIN_NAME}")
			endif()
	endforeach()
endfunction()

function(ae_add_plugin target)
	set(options "")
	set(oneValueArgs PLUGIN_NAME VENDOR BUNDLE_ID UNIQUE_ID
		VERSION DESCRIPTION COPYRIGHT WEBSITE EMAIL MANUFACTURER_CODE
		AU_EXPORT_PREFIX AU_MAIN_TYPE AU_SUBTYPE VST3_CATEGORY AAX_CATEGORY
		AAX_MANUFACTURER_ID AAX_PRODUCT_ID LV2_URI
		NUM_INPUTS NUM_OUTPUTS CHANNEL_LAYOUT IS_SYNTH
		MIDI_INPUT MIDI_OUTPUT MIDI_INPUTS MIDI_OUTPUTS
		LATENCY_SAMPLES TAIL_SAMPLES CLAP_FEATURES TEAM_ID
		MIN_MACOS MIN_WINDOWS SUPPORTS_PRESETS)
	set(multiValueArgs FORMATS SOURCES)
	cmake_parse_arguments(AE "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

	if(NOT AE_PLUGIN_NAME)
		set(AE_PLUGIN_NAME ${target})
	endif()
	if(NOT AE_FORMATS)
		set(AE_FORMATS vst3 clap)
	endif()

	set(_ae_has_sources OFF)
	if(AE_SOURCES)
		set(_ae_has_sources ON)
	endif()

	# Without SOURCES the plugin library target is expected to already exist
	# and link ae::plugin. With SOURCES, ae_add_plugin creates the real
	# per-format targets itself and <target> is just a name prefix.
	if(NOT _ae_has_sources AND NOT TARGET ${target})
		message(FATAL_ERROR "ae_add_plugin: target '${target}' does not exist")
	endif()

	set(bundle_root "${CMAKE_BINARY_DIR}/bundles")

	# Write the aggregate build manifest at configure time (Designer/CI read it).
	ae_plugin_build_manifest("${AE_PLUGIN_NAME}" "${target}" "${AE_FORMATS}" manifest_json ${_ae_has_sources})
	file(WRITE "${bundle_root}/build-manifest.json" "${manifest_json}")

	if(_ae_has_sources)
		ae_plugin_add_format_targets(${target} "${AE_FORMATS}" "${bundle_root}")
		set(AE_PLUGIN_BUNDLE_ROOT "${bundle_root}" PARENT_SCOPE)
		return()
	endif()

	foreach(fmt IN LISTS AE_FORMATS)
		string(TOLOWER "${fmt}" fmt_l)
		ae_plugin_bundle_name("${fmt_l}" "${AE_PLUGIN_NAME}" bundle_name)
		ae_plugin_format_buildable("${fmt_l}" buildable)
		set(out_dir "${bundle_root}/${bundle_name}")

		# Emit the bundle skeleton directory + a metadata manifest. Real binary
		# placement is added when the corresponding SDK is available.
		add_custom_command(TARGET ${target} POST_BUILD
			COMMAND ${CMAKE_COMMAND} -E make_directory "${out_dir}"
			COMMAND ${CMAKE_COMMAND} -E echo
				"format=${fmt_l} name=${AE_PLUGIN_NAME} bundle=${bundle_name} vendor=${AE_VENDOR} bundleId=${AE_BUNDLE_ID} uniqueId=${AE_UNIQUE_ID} version=${AE_VERSION} manufacturer=${AE_MANUFACTURER_CODE} auPrefix=${AE_AU_EXPORT_PREFIX} auType=${AE_AU_MAIN_TYPE} auSubtype=${AE_AU_SUBTYPE} vst3Cat=${AE_VST3_CATEGORY} aaxCat=${AE_AAX_CATEGORY} aaxManuf=${AE_AAX_MANUFACTURER_ID} aaxProd=${AE_AAX_PRODUCT_ID} lv2=${AE_LV2_URI} numIn=${AE_NUM_INPUTS} numOut=${AE_NUM_OUTPUTS} layout=${AE_CHANNEL_LAYOUT} synth=${AE_IS_SYNTH} midiIn=${AE_MIDI_INPUT} midiOut=${AE_MIDI_OUTPUT} midiIns=${AE_MIDI_INPUTS} midiOuts=${AE_MIDI_OUTPUTS} latency=${AE_LATENCY_SAMPLES} tail=${AE_TAIL_SAMPLES} clapFeatures=${AE_CLAP_FEATURES} teamId=${AE_TEAM_ID} minMacOS=${AE_MIN_MACOS} minWindows=${AE_MIN_WINDOWS} presets=${AE_SUPPORTS_PRESETS} buildable=${buildable}"
				> "${out_dir}/bundle.manifest"
			COMMENT "Packaging ${AE_PLUGIN_NAME} (${fmt_l}) -> ${out_dir}"
			VERBATIM)

		if(fmt_l STREQUAL "vst3" AND AE_VST3_SDK_DIR)
			# Real VST3: place the built binary at the documented entry path.
			add_custom_command(TARGET ${target} POST_BUILD
				COMMAND ${CMAKE_COMMAND} -E make_directory
					"${out_dir}/Contents/x86_64-win"
				COMMAND ${CMAKE_COMMAND} -E copy_if_different
					"$<TARGET_FILE:${target}>"
					"${out_dir}/Contents/x86_64-win/${AE_PLUGIN_NAME}.vst3"
				COMMENT "Placing VST3 binary for ${AE_PLUGIN_NAME}"
				VERBATIM)
		endif()
	endforeach()

	# Expose the bundle root to parent scope for the Designer/CI.
	set(AE_PLUGIN_BUNDLE_ROOT "${bundle_root}" PARENT_SCOPE)
endfunction()
