# ae_gui - GUI runtime module. Depends on Core + Graphics.
#
# Custom, Qt-free UI runtime. Produces ae::gfx display lists; the Skia backend
# consumes them. No Qt linkage here by design (Qt is Designer-only).
if(AE_BUILD_SHARED)
	add_library(ae_gui SHARED
		src/GUI.cpp
	)
else()
	add_library(ae_gui STATIC
		src/GUI.cpp
	)
endif()

add_library(ae::gui ALIAS ae_gui)

target_link_libraries(ae_gui
	PUBLIC
		ae::core
		ae::gfx
		ae_build_flags
)

target_compile_definitions(ae_gui PUBLIC AE_BUILDING_SDK)
if(NOT AE_BUILD_SHARED)
	target_compile_definitions(ae_gui PUBLIC AE_STATIC)
endif()

target_include_directories(ae_gui
	PUBLIC
		$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
		$<INSTALL_INTERFACE:include>
)

set_target_properties(ae_gui PROPERTIES
	OUTPUT_NAME "ae_gui"
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN YES
)

# --- Tests ---
if(AE_BUILD_TESTS)
	add_executable(ae_gui_test_widget tests/test_widget.cpp)
	target_link_libraries(ae_gui_test_widget PRIVATE ae::gui)
	add_test(NAME ae_gui_test_widget COMMAND ae_gui_test_widget)

	add_executable(ae_gui_test_controls tests/test_controls.cpp)
	target_link_libraries(ae_gui_test_controls PRIVATE ae::gui)
	add_test(NAME ae_gui_test_controls COMMAND ae_gui_test_controls)

	add_executable(ae_gui_test_layout tests/test_layout.cpp)
	target_link_libraries(ae_gui_test_layout PRIVATE ae::gui)
	add_test(NAME ae_gui_test_layout COMMAND ae_gui_test_layout)
endif()