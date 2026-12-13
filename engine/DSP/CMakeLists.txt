# ae_dsp - DSP module. Depends only on Core.
#
# Header-only for now (math + one-pole + oscillator). Compiled sources arrive
# as the module grows. A real library target keeps the static/shared export
# machinery uniform with the other modules.
if(AE_BUILD_SHARED)
	add_library(ae_dsp SHARED
		src/DSP.cpp
	)
else()
	add_library(ae_dsp STATIC
		src/DSP.cpp
	)
endif()

add_library(ae::dsp ALIAS ae_dsp)

target_link_libraries(ae_dsp
	PUBLIC
		ae::core
		ae_build_flags
)

target_compile_definitions(ae_dsp PUBLIC AE_BUILDING_SDK)
if(NOT AE_BUILD_SHARED)
	target_compile_definitions(ae_dsp PUBLIC AE_STATIC)
endif()

target_include_directories(ae_dsp
	PUBLIC
		$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
		$<INSTALL_INTERFACE:include>
)

set_target_properties(ae_dsp PROPERTIES
	OUTPUT_NAME "ae_dsp"
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN YES
)

# --- Tests ---
if(AE_BUILD_TESTS)
	add_executable(ae_dsp_test_math tests/test_math.cpp)
	target_link_libraries(ae_dsp_test_math PRIVATE ae::dsp)
	add_test(NAME ae_dsp_test_math COMMAND ae_dsp_test_math)

	add_executable(ae_dsp_test_filters tests/test_filters.cpp)
	target_link_libraries(ae_dsp_test_filters PRIVATE ae::dsp)
	add_test(NAME ae_dsp_test_filters COMMAND ae_dsp_test_filters)

	add_executable(ae_dsp_test_oscillator tests/test_oscillator.cpp)
	target_link_libraries(ae_dsp_test_oscillator PRIVATE ae::dsp)
	add_test(NAME ae_dsp_test_oscillator COMMAND ae_dsp_test_oscillator)

	add_executable(ae_dsp_test_biquad tests/test_biquad.cpp)
	target_link_libraries(ae_dsp_test_biquad PRIVATE ae::dsp)
	add_test(NAME ae_dsp_test_biquad COMMAND ae_dsp_test_biquad)

	add_executable(ae_dsp_test_spectrum tests/test_spectrum.cpp)
	target_link_libraries(ae_dsp_test_spectrum PRIVATE ae::dsp)
	add_test(NAME ae_dsp_test_spectrum COMMAND ae_dsp_test_spectrum)

	add_executable(ae_dsp_test_adsr tests/test_adsr.cpp)
	target_link_libraries(ae_dsp_test_adsr PRIVATE ae::dsp)
	add_test(NAME ae_dsp_test_adsr COMMAND ae_dsp_test_adsr)

	add_executable(ae_dsp_test_oscillators tests/test_oscillators.cpp)
	target_link_libraries(ae_dsp_test_oscillators PRIVATE ae::dsp)
	add_test(NAME ae_dsp_test_oscillators COMMAND ae_dsp_test_oscillators)

	add_executable(ae_dsp_test_noise tests/test_noise.cpp)
	target_link_libraries(ae_dsp_test_noise PRIVATE ae::dsp)
	add_test(NAME ae_dsp_test_noise COMMAND ae_dsp_test_noise)

	add_executable(ae_dsp_test_delay tests/test_delay.cpp)
	target_link_libraries(ae_dsp_test_delay PRIVATE ae::dsp)
	add_test(NAME ae_dsp_test_delay COMMAND ae_dsp_test_delay)

	add_executable(ae_dsp_test_filters2 tests/test_filters2.cpp)
	target_link_libraries(ae_dsp_test_filters2 PRIVATE ae::dsp)
	add_test(NAME ae_dsp_test_filters2 COMMAND ae_dsp_test_filters2)
endif()