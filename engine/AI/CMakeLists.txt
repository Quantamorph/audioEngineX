# ae_ai - AI subsystem module. Depends on Core + Graphics + Project.
#
# SDK-independent seams only (IImageProvider, IUiDecomposer) plus a deterministic
# DefaultHeuristicDecomposer. Real providers/decomposers (network, vision models)
# are isolated in src and gated behind optional SDK vars, mirroring Skia/VST3.
if(AE_BUILD_SHARED)
	add_library(ae_ai SHARED
		src/Ai.cpp
		src/AiPipeline.cpp
		src/GenerationSession.cpp
		src/PromptGuard.cpp
		src/FalImageProvider.cpp
	)
else()
	add_library(ae_ai STATIC
		src/Ai.cpp
		src/AiPipeline.cpp
		src/GenerationSession.cpp
		src/PromptGuard.cpp
		src/FalImageProvider.cpp
	)
endif()

add_library(ae::ai ALIAS ae_ai)

target_link_libraries(ae_ai
	PUBLIC
		ae::core
		ae::gfx
		ae::project
		ae_build_flags
)

target_compile_definitions(ae_ai PUBLIC AE_BUILDING_SDK)
if(NOT AE_BUILD_SHARED)
	target_compile_definitions(ae_ai PUBLIC AE_STATIC)
endif()

target_include_directories(ae_ai
	PUBLIC
		$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
		$<INSTALL_INTERFACE:include>
)

set_target_properties(ae_ai PROPERTIES
	OUTPUT_NAME "ae_ai"
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN YES
)

# --- Tests ---
if(AE_BUILD_TESTS)
	add_executable(ae_ai_test_pipeline tests/test_pipeline.cpp)
	target_link_libraries(ae_ai_test_pipeline PRIVATE ae::ai)
	add_test(NAME ae_ai_test_pipeline COMMAND ae_ai_test_pipeline)

	add_executable(ae_ai_test_orchestrator tests/test_orchestrator.cpp)
	target_link_libraries(ae_ai_test_orchestrator PRIVATE ae::ai)
	add_test(NAME ae_ai_test_orchestrator COMMAND ae_ai_test_orchestrator)

	add_executable(ae_ai_test_session tests/test_session.cpp)
	target_link_libraries(ae_ai_test_session PRIVATE ae::ai)
	add_test(NAME ae_ai_test_session COMMAND ae_ai_test_session)

	add_executable(ae_ai_test_fal tests/test_fal.cpp)
	target_link_libraries(ae_ai_test_fal PRIVATE ae::ai)
	add_test(NAME ae_ai_test_fal COMMAND ae_ai_test_fal)
endif()