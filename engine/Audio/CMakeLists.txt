# ae_audio - audio foundation. Depends only on Core.
#
# Currently header-only (sample formats + AudioBuffer). Compiled sources (device
# I/O, the audio callback host) arrive in later M2 sub-milestones. To keep the
# static/shared export machinery uniform, we still create a real library target.
if(AE_BUILD_SHARED)
	add_library(ae_audio SHARED
		src/Audio.cpp
	)
else()
	add_library(ae_audio STATIC
		src/Audio.cpp
	)
endif()

add_library(ae::audio ALIAS ae_audio)

target_link_libraries(ae_audio
	PUBLIC
		ae::core
		ae_build_flags
)

# Export.h keys symbol visibility/linkage off these (same policy as Core).
target_compile_definitions(ae_audio PUBLIC AE_BUILDING_SDK)
if(NOT AE_BUILD_SHARED)
	target_compile_definitions(ae_audio PUBLIC AE_STATIC)
endif()

target_include_directories(ae_audio
	PUBLIC
		$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
		$<INSTALL_INTERFACE:include>
)

set_target_properties(ae_audio PROPERTIES
	OUTPUT_NAME "ae_audio"
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN YES
)

# --- Tests ---
if(AE_BUILD_TESTS)
	add_executable(ae_audio_test_buffer tests/test_buffer.cpp)
	target_link_libraries(ae_audio_test_buffer PRIVATE ae::audio)
	add_test(NAME ae_audio_test_buffer COMMAND ae_audio_test_buffer)

	add_executable(ae_audio_test_sample tests/test_sample.cpp)
	target_link_libraries(ae_audio_test_sample PRIVATE ae::audio)
	add_test(NAME ae_audio_test_sample COMMAND ae_audio_test_sample)

	add_executable(ae_audio_test_processor tests/test_processor.cpp)
	target_link_libraries(ae_audio_test_processor PRIVATE ae::audio)
	add_test(NAME ae_audio_test_processor COMMAND ae_audio_test_processor)

	add_executable(ae_audio_test_chain tests/test_chain.cpp)
	target_link_libraries(ae_audio_test_chain PRIVATE ae::audio)
	add_test(NAME ae_audio_test_chain COMMAND ae_audio_test_chain)

	add_executable(ae_audio_test_device tests/test_device.cpp)
	target_link_libraries(ae_audio_test_device PRIVATE ae::audio)
	add_test(NAME ae_audio_test_device COMMAND ae_audio_test_device)

	add_executable(ae_audio_test_sourcesink tests/test_sourcesink.cpp)
	target_link_libraries(ae_audio_test_sourcesink PRIVATE ae::audio)
	add_test(NAME ae_audio_test_sourcesink COMMAND ae_audio_test_sourcesink)
endif()