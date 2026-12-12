# ae_project - Project System module. Depends on Core + Plugin.
#
# The .aeproj model (M7.2) serializes to/from versioned JSON (Core M7.1 Json)
# and reuses the plugin description (Plugin M6). File I/O goes through ae::File.
	if(AE_BUILD_SHARED)
	add_library(ae_project SHARED
		src/Project.cpp
		src/ExportBundle.cpp
		src/DistributionManifest.cpp
	)
else()
	add_library(ae_project STATIC
		src/Project.cpp
		src/ExportBundle.cpp
		src/DistributionManifest.cpp
	)
endif()

add_library(ae::project ALIAS ae_project)

target_link_libraries(ae_project
	PUBLIC
		ae::core
		ae::plugin
		ae_build_flags
)

target_compile_definitions(ae_project PUBLIC AE_BUILDING_SDK)
if(NOT AE_BUILD_SHARED)
	target_compile_definitions(ae_project PUBLIC AE_STATIC)
endif()

target_include_directories(ae_project
	PUBLIC
		$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
		$<INSTALL_INTERFACE:include>
)

set_target_properties(ae_project PROPERTIES
	OUTPUT_NAME "ae_project"
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN YES
)

# --- Tests ---
if(AE_BUILD_TESTS)
	add_executable(ae_project_test_project tests/test_project.cpp)
	target_link_libraries(ae_project_test_project PRIVATE ae::project)
	add_test(NAME ae_project_test_project COMMAND ae_project_test_project)

	add_executable(ae_project_test_export tests/test_export.cpp)
	target_link_libraries(ae_project_test_export PRIVATE ae::project)
	target_compile_definitions(ae_project_test_export PRIVATE
		AE_CLAP_INCLUDE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../Plugin/third_party/clap/include")
	add_test(NAME ae_project_test_export COMMAND ae_project_test_export)

	add_executable(ae_project_test_distribution tests/test_distribution.cpp)
	target_link_libraries(ae_project_test_distribution PRIVATE ae::project)
	add_test(NAME ae_project_test_distribution COMMAND ae_project_test_distribution)

	# Bundle export CLI (CI plugin-template job): writes a minimal CiShot
	# bundle so CI can build the generated template on every platform.
	add_executable(ae_project_export_cli tests/export_cli.cpp)
	target_link_libraries(ae_project_export_cli PRIVATE ae::project)
	add_test(NAME ae_project_export_cli
		COMMAND ae_project_export_cli "${CMAKE_CURRENT_BINARY_DIR}/export-cli-bundle")
endif()