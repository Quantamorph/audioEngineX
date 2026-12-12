# Designer module - Qt-free designer core + optional Qt desktop app.
#
# ae_designer_core is 100% Qt-free (depends on Core + Project + GUI + Graphics)
# and is fully unit-tested. The Qt desktop UI (ae_designer_app) is built only
# when Qt6 is found; otherwise it is skipped cleanly so the build stays green.
#
# This whole module is opt-in via AE_BUILD_DESIGNER (default OFF) so the engine
# itself never links Qt.

# UI slicing utility (manifest-driven control extraction; Windows/GDI+).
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
	set_target_properties(ae_designer_app PROPERTIES AUTORCC ON)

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