# Designer module - Qt-free designer core + optional Qt desktop app.
#
# ae_designer_core is 100% Qt-free (depends on Core + Project + GUI + Graphics)
# and is fully unit-tested. The Qt desktop UI (ae_designer_app) is built only
# when Qt6 is found; otherwise it is skipped cleanly so the build stays green.
#
# This whole module is opt-in via AE_BUILD_DESIGNER (default OFF) so the engine
# itself never links Qt.

if(APPLE)
	# QtGui still declares the legacy AGL framework, which newer macOS
	# SDKs no longer stub - let ld also search the system frameworks
	# (where AGL still ships at runtime) so linking succeeds. Must come
	# before any target definitions to apply directory-wide.
	add_link_options("-Wl,-F/System/Library/Frameworks")
endif()

# UI slicing utility (manifest-driven control extraction).
add_subdirectory(tools/ui_slice)

# --- Qt-free designer core (always available when the module is enabled) ---
if(AE_BUILD_SHARED)
	add_library(ae_designer_core SHARED
		src/DesignerController.cpp
		src/DesignerViewModel.cpp
	)
else()
	add_library(ae_designer_core STATIC
		src/DesignerController.cpp
		src/DesignerViewModel.cpp
	)
endif()

add_library(ae::designer ALIAS ae_designer_core)

target_link_libraries(ae_designer_core
	PUBLIC
		ae::core
		ae::project
		ae::gui
		ae::gfx
		ae_build_flags
)

target_compile_definitions(ae_designer_core PUBLIC AE_BUILDING_SDK)
if(NOT AE_BUILD_SHARED)
	target_compile_definitions(ae_designer_core PUBLIC AE_STATIC)
endif()

target_include_directories(ae_designer_core
	PUBLIC
		$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
		$<INSTALL_INTERFACE:include>
)

set_target_properties(ae_designer_core PROPERTIES
	OUTPUT_NAME "ae_designer_core"
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN YES
)

# --- Optional Qt6 desktop app ---
# Pass -DQT6_ROOT=<prefix> (or set CMAKE_PREFIX_PATH) to point at a Qt6 install.
# The whole engine core stays Qt-free; only ae_designer_app links Qt.
find_package(Qt6 QUIET COMPONENTS Widgets Network Svg Test)
if(Qt6_FOUND)
	message(STATUS "audioEngine: Qt6 found - building Designer desktop app")
	qt_standard_project_setup()
	qt_add_executable(ae_designer_app
		app/main.cpp
		app/MainWindow.cpp
		app/MainWindow.h
		app/PreviewCanvas.cpp
		app/PreviewCanvas.h
		app/ProviderPage.cpp
		app/ProviderPage.h
		app/ExporterPage.cpp
		app/ExporterPage.h
		app/AssetsPage.cpp
		app/AssetsPage.h
		app/SliceReviewDialog.cpp
		app/SliceReviewDialog.h
		app/SetupPage.cpp
		app/SetupPage.h
		app/DesignerPage.cpp
		app/DesignerPage.h
		app/SidebarWidget.cpp
		app/SidebarWidget.h
		app/AppMenuBar.cpp
		app/AppMenuBar.h
		app/AssetThumbnail.cpp
		app/AssetThumbnail.h
		app/RatioBox.cpp
		app/RatioBox.h
		app/FlowLayout.cpp
		app/FlowLayout.h
		app/resources.qrc
	)
	target_link_libraries(ae_designer_app PRIVATE ae::designer ae::ai Qt6::Widgets Qt6::Network Qt6::Svg)
	# App version shown in the status bar (bottom-right). Release builds set
	# AE_VERSION from the git tag (same source as the CPack archive name);
	# local builds fall back to PROJECT_VERSION.
	if(DEFINED ENV{AE_VERSION} AND NOT "$ENV{AE_VERSION}" STREQUAL "")
		set(AE_APP_VERSION "$ENV{AE_VERSION}")
	else()
		set(AE_APP_VERSION "${PROJECT_VERSION}")
	endif()
	target_compile_definitions(ae_designer_app PRIVATE AE_APP_VERSION="${AE_APP_VERSION}")
	# The installed exe is audioEngineX.exe (target name stays ae_designer_app
	# so all target_* commands keep working).
	set_target_properties(ae_designer_app PROPERTIES AUTORCC ON OUTPUT_NAME "audioEngineX")
	# GUI subsystem on Windows: end users get no console window. Developers
	# set AE_DESIGNER_CONSOLE=1 to attach a terminal (see app/main.cpp).
	set_target_properties(ae_designer_app PROPERTIES WIN32_EXECUTABLE ON)
	if(WIN32)
		# Executable file icon (Explorer / shortcuts / taskbar) from the
		# AEX core mark (assets/AEX_CORE.ico, generated from AEX_CORE.png).
		target_sources(ae_designer_app PRIVATE app/app.rc)
	endif()
	if(APPLE)
		# .app bundle metadata for the macOS DMG (release workflow). The
		# bundle is currently unsigned - codesigning/notarization steps
		# join the workflow once an Apple Developer ID is available.
		set_target_properties(ae_designer_app PROPERTIES
			MACOSX_BUNDLE ON
			MACOSX_BUNDLE_ICON_FILE "AEX_CORE.icns"
			MACOSX_BUNDLE_BUNDLE_NAME "audioEngine X"
			MACOSX_BUNDLE_GUI_IDENTIFIER "com.audioenginex.designer"
			MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
			MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
		set_source_files_properties(app/assets/AEX_CORE.icns PROPERTIES
			MACOSX_PACKAGE_LOCATION Resources)
		target_sources(ae_designer_app PRIVATE app/assets/AEX_CORE.icns)
	endif()

	# Install rules for the end-user installer (packaging/windows): the app
	# and its core DLL land in bin/ next to the engine DLLs (installed by the
	# top-level AE_INSTALL_SDK rules) and the Qt runtime deployed below.
	install(TARGETS ae_designer_app
		RUNTIME DESTINATION bin
		BUNDLE DESTINATION .)
	install(TARGETS ae_designer_core
		RUNTIME DESTINATION bin
		LIBRARY DESTINATION bin
		ARCHIVE DESTINATION lib)
	qt_generate_deploy_app_script(
		TARGET ae_designer_app
		OUTPUT_SCRIPT ae_deploy_script
		NO_UNSUPPORTED_PLATFORM_ERROR
		NO_TRANSLATIONS)
	install(SCRIPT ${ae_deploy_script})
	if(WIN32)
		# qt6_deploy_runtime_dependencies (above) copies the Qt DLLs but not
		# the platform/imageformat plugins with this Qt version - run
		# windeployqt at install time so `cmake --install` alone yields a
		# runnable tree (the release workflow's extra windeployqt pass is
		# then a harmless no-op).
		get_filename_component(_ae_qt_bin_dir "${Qt6Core_DIR}/../../../bin" ABSOLUTE)
		install(CODE "
			if(EXISTS \"${_ae_qt_bin_dir}/windeployqt.exe\")
				execute_process(COMMAND \"${_ae_qt_bin_dir}/windeployqt.exe\" --release --no-translations --dir \"\${CMAKE_INSTALL_PREFIX}/bin\" \"\${CMAKE_INSTALL_PREFIX}/bin/audioEngineX.exe\")
			endif()
		")
	endif()

	# M14 Qt app smoke test (offscreen; headless). Proves the Qt shell drives the
	# core: chat -> generation -> preview -> assets. Skipped with the app if no Qt.
	if(AE_BUILD_TESTS)
		qt_add_executable(ae_designer_test_qt_app
			tests/test_qt_app.cpp
			app/MainWindow.cpp
			app/PreviewCanvas.cpp
			app/ProviderPage.cpp
			app/ProviderPage.h
			app/ExporterPage.cpp
			app/ExporterPage.h
			app/AssetsPage.cpp
			app/AssetsPage.h
			app/SliceReviewDialog.cpp
			app/SliceReviewDialog.h
			app/SetupPage.cpp
			app/SetupPage.h
			app/DesignerPage.cpp
			app/DesignerPage.h
			app/SidebarWidget.cpp
			app/SidebarWidget.h
			app/AppMenuBar.cpp
			app/AppMenuBar.h
			app/AssetThumbnail.cpp
			app/RatioBox.cpp
			app/FlowLayout.cpp
			app/resources.qrc
		)
		target_include_directories(ae_designer_test_qt_app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
		target_link_libraries(ae_designer_test_qt_app PRIVATE ae::designer ae::ai Qt6::Widgets Qt6::Network Qt6::Svg)
		target_compile_definitions(ae_designer_test_qt_app PRIVATE AE_APP_VERSION="${AE_APP_VERSION}")
		set_target_properties(ae_designer_test_qt_app PROPERTIES AUTORCC ON)
		# Qt DLLs must be on PATH at runtime; prepend the Qt bin dir for the test.
		# Qt6_DIR is <prefix>/lib/cmake/Qt6; bin is ../../.. relative to it.
		get_filename_component(_qt_prefix "${Qt6_DIR}/../../.." ABSOLUTE)
		add_test(NAME ae_designer_test_qt_app COMMAND ae_designer_test_qt_app)
		set_tests_properties(ae_designer_test_qt_app PROPERTIES
			ENVIRONMENT "PATH=${_qt_prefix}/bin;$ENV{PATH}"
			TIMEOUT 300)
		# Deploy the offscreen platform plugin next to the test exe: when Qt
		# DLLs sit in the exe dir, Qt resolves plugins from exe_dir/platforms
		# instead of the Qt install tree, and only qwindows is deployed there.
		foreach(_plat qoffscreen.dll qoffscreend.dll)
			if(EXISTS "${_qt_prefix}/plugins/platforms/${_plat}")
				add_custom_command(TARGET ae_designer_test_qt_app POST_BUILD
					COMMAND ${CMAKE_COMMAND} -E copy_if_different
						"${_qt_prefix}/plugins/platforms/${_plat}"
						"$<TARGET_FILE_DIR:ae_designer_test_qt_app>/platforms/${_plat}")
			endif()
		endforeach()

		# QTest smoke tests: navigation (sidebar + View menu) and Plugin Setup
		# settings persistence (edit -> autosave -> reopen).
		qt_add_executable(ae_designer_test_qtest
			tests/test_qtest.cpp
			app/MainWindow.cpp
			app/PreviewCanvas.cpp
			app/ProviderPage.cpp
			app/ProviderPage.h
			app/ExporterPage.cpp
			app/ExporterPage.h
			app/AssetsPage.cpp
			app/AssetsPage.h
			app/SliceReviewDialog.cpp
			app/SliceReviewDialog.h
			app/SetupPage.cpp
			app/SetupPage.h
			app/DesignerPage.cpp
			app/DesignerPage.h
			app/SidebarWidget.cpp
			app/SidebarWidget.h
			app/AppMenuBar.cpp
			app/AppMenuBar.h
			app/AssetThumbnail.cpp
			app/RatioBox.cpp
			app/FlowLayout.cpp
			app/resources.qrc
		)
		target_include_directories(ae_designer_test_qtest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/app)
		target_link_libraries(ae_designer_test_qtest PRIVATE ae::designer ae::ai Qt6::Widgets Qt6::Network Qt6::Svg Qt6::Test)
		target_compile_definitions(ae_designer_test_qtest PRIVATE AE_APP_VERSION="${AE_APP_VERSION}")
		set_target_properties(ae_designer_test_qtest PROPERTIES AUTORCC ON)
		add_test(NAME ae_designer_test_qtest COMMAND ae_designer_test_qtest)
		set_tests_properties(ae_designer_test_qtest PROPERTIES
			ENVIRONMENT "PATH=${_qt_prefix}/bin;$ENV{PATH}"
			TIMEOUT 300)
		foreach(_plat qoffscreen.dll qoffscreend.dll)
			if(EXISTS "${_qt_prefix}/plugins/platforms/${_plat}")
				add_custom_command(TARGET ae_designer_test_qtest POST_BUILD
					COMMAND ${CMAKE_COMMAND} -E copy_if_different
						"${_qt_prefix}/plugins/platforms/${_plat}"
						"$<TARGET_FILE_DIR:ae_designer_test_qtest>/platforms/${_plat}")
			endif()
		endforeach()
	endif()
else()
	message(STATUS "audioEngine: Qt6 not found - skipping Designer desktop app (core still built)")
endif()

# --- Tests (Qt-free core) ---
if(AE_BUILD_TESTS)
	add_executable(ae_designer_test_controller tests/test_controller.cpp)
	target_link_libraries(ae_designer_test_controller PRIVATE ae::designer)
	add_test(NAME ae_designer_test_controller COMMAND ae_designer_test_controller)

	# M9.3 AI -> Designer bridge (Qt-free integration; needs ae::ai).
	add_executable(ae_designer_test_bridge tests/test_bridge.cpp)
	target_link_libraries(ae_designer_test_bridge PRIVATE ae::designer ae::ai)
	add_test(NAME ae_designer_test_bridge COMMAND ae_designer_test_bridge)

	# M10.3 full platform flow: AI -> Designer -> Export -> reload.
	add_executable(ae_designer_test_fullflow tests/test_fullflow.cpp)
	target_link_libraries(ae_designer_test_fullflow PRIVATE ae::designer ae::ai ae::project)
	add_test(NAME ae_designer_test_fullflow COMMAND ae_designer_test_fullflow)

	# M12 Qt-free view-model export (flat, absolute-rect snapshot for renderers).
	add_executable(ae_designer_test_viewmodel tests/test_viewmodel.cpp)
	target_link_libraries(ae_designer_test_viewmodel PRIVATE ae::designer)
	add_test(NAME ae_designer_test_viewmodel COMMAND ae_designer_test_viewmodel)

	# M13.1 end-to-end packaging flow: AI -> Designer -> Export -> Distribution.
	add_executable(ae_designer_test_distribute_flow tests/test_distribute_flow.cpp)
	target_link_libraries(ae_designer_test_distribute_flow PRIVATE ae::designer ae::ai ae::project)
	add_test(NAME ae_designer_test_distribute_flow COMMAND ae_designer_test_distribute_flow)
endif()