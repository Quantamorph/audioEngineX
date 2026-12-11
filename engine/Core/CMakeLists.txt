# ae_core — foundation module. Depends on nothing else in the SDK.
if(AE_BUILD_SHARED)
	add_library(ae_core SHARED
		src/Version.cpp
		src/Log.cpp
		src/Path.cpp
		src/File.cpp
		src/Json.cpp
	)
else()
	add_library(ae_core STATIC
		src/Version.cpp
		src/Log.cpp
		src/Path.cpp
		src/File.cpp
		src/Json.cpp
	)
endif()

add_library(ae::core ALIAS ae_core)

target_link_libraries(ae_core PUBLIC ae_build_flags)

# Export.h keys symbol visibility/linkage off these.
target_compile_definitions(ae_core PUBLIC AE_BUILDING_SDK)
if(NOT AE_BUILD_SHARED)
	target_compile_definitions(ae_core PUBLIC AE_STATIC)
endif()

target_include_directories(ae_core
	PUBLIC
		$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
		$<INSTALL_INTERFACE:include>
)

set_target_properties(ae_core PROPERTIES
	OUTPUT_NAME "ae_core"
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN YES
)

# --- Smoke test: proves the toolchain + module link correctly. ---
if(AE_BUILD_TESTS)
	add_executable(ae_core_smoke tests/smoke_core.cpp)
	target_link_libraries(ae_core_smoke PRIVATE ae::core)
	add_test(NAME ae_core_smoke COMMAND ae_core_smoke)

	add_executable(ae_core_test_string tests/test_string.cpp)
	target_link_libraries(ae_core_test_string PRIVATE ae::core)
	add_test(NAME ae_core_test_string COMMAND ae_core_test_string)

	add_executable(ae_core_test_containers tests/test_containers.cpp)
	target_link_libraries(ae_core_test_containers PRIVATE ae::core)
	add_test(NAME ae_core_test_containers COMMAND ae_core_test_containers)

	add_executable(ae_core_test_filesystem tests/test_filesystem.cpp)
	target_link_libraries(ae_core_test_filesystem PRIVATE ae::core)
	add_test(NAME ae_core_test_filesystem COMMAND ae_core_test_filesystem)

	add_executable(ae_core_test_thread tests/test_thread.cpp)
	target_link_libraries(ae_core_test_thread PRIVATE ae::core)
	add_test(NAME ae_core_test_thread COMMAND ae_core_test_thread)

	add_executable(ae_core_test_log tests/test_log.cpp)
	target_link_libraries(ae_core_test_log PRIVATE ae::core)
	add_test(NAME ae_core_test_log COMMAND ae_core_test_log)

	add_executable(ae_core_test_memory tests/test_memory.cpp)
	target_link_libraries(ae_core_test_memory PRIVATE ae::core)
	add_test(NAME ae_core_test_memory COMMAND ae_core_test_memory)

	add_executable(ae_core_test_json tests/test_json.cpp)
	target_link_libraries(ae_core_test_json PRIVATE ae::core)
	add_test(NAME ae_core_test_json COMMAND ae_core_test_json)
endif()

# --- Fuzz harness for the JSON parser (assessment #7). ---
# Built in replay mode whenever tests are on (CTest smoke over the seed
# corpus in tests/fuzz_corpus). With AE_BUILD_FUZZERS=ON and Clang it
# becomes a real libFuzzer binary; ae_core is then compiled with ASan so
# the parser itself is instrumented, not just the harness.
if(AE_BUILD_TESTS)
	add_executable(ae_fuzz_json tests/fuzz_json.cpp)
	target_link_libraries(ae_fuzz_json PRIVATE ae::core)
	if(AE_BUILD_FUZZERS AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
		target_compile_definitions(ae_fuzz_json PRIVATE AE_FUZZ_LIBFUZZER)
		target_compile_options(ae_fuzz_json PRIVATE -fsanitize=fuzzer,address -g)
		target_link_options(ae_fuzz_json PRIVATE -fsanitize=fuzzer,address)
		target_compile_options(ae_core PRIVATE -fsanitize=address)
	else()
		add_test(NAME ae_fuzz_json_replay
			COMMAND ae_fuzz_json ${CMAKE_CURRENT_SOURCE_DIR}/tests/fuzz_corpus)
	endif()
endif()