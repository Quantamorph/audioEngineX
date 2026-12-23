# AePackageSdk.cmake - script-mode driver for the ae_package_sdk test.
#
# Invoked via `cmake -P` from ctest. Runs cpack against the build tree's
# CPackConfig.cmake into a temp output dir, then asserts at least one archive
# (audioEngine-*.zip / .tgz / .tar.gz) was produced. Proves the SDK packages
# into a redistributable archive.
#
# Inputs (-D): CMAKE_COMMAND, BUILD_DIR, PKG_DIR.
# Exits non-zero (FATAL_ERROR) on any failure so ctest reports the test failed.

if(NOT CMAKE_COMMAND OR NOT BUILD_DIR OR NOT PKG_DIR)
	message(FATAL_ERROR "AePackageSdk: missing required -D inputs")
endif()

file(REMOVE_RECURSE "${PKG_DIR}")
file(MAKE_DIRECTORY "${PKG_DIR}")

# cpack is a sibling of cmake.exe; derive its path.
get_filename_component(_cmake_dir "${CMAKE_COMMAND}" DIRECTORY)
find_program(CPACK_COMMAND cpack HINTS "${_cmake_dir}")
if(NOT CPACK_COMMAND)
	message(FATAL_ERROR "AePackageSdk: cpack not found next to ${CMAKE_COMMAND}")
endif()

# cpack reads CPackConfig.cmake (positional) from the build dir; -B redirects
# output to PKG_DIR.
execute_process(
	COMMAND "${CPACK_COMMAND}"
		-B "${PKG_DIR}"
		"${BUILD_DIR}/CPackConfig.cmake"
	RESULT_VARIABLE _rc
	OUTPUT_VARIABLE _out
	ERROR_VARIABLE _err)
if(NOT _rc EQUAL 0)
	message(FATAL_ERROR "AePackageSdk: cpack failed (${_rc})\n${_out}\n${_err}")
endif()

# Assert an archive was produced (search recursively; cpack may nest under _CPack).
file(GLOB_RECURSE _archives
	"${PKG_DIR}/audioEngineX-*.zip"
	"${PKG_DIR}/audioEngineX-*.tgz"
	"${PKG_DIR}/audioEngineX-*.tar.gz"
	"${PKG_DIR}/audioEngine-*.zip"
	"${PKG_DIR}/audioEngine-*.tgz"
	"${PKG_DIR}/audioEngine-*.tar.gz")
list(LENGTH _archives _n)
if(_n LESS 1)
	message(FATAL_ERROR "AePackageSdk: no archive produced under ${PKG_DIR}\n${_out}\n${_err}")
endif()

message(STATUS "AePackageSdk: OK (${_n} archive(s))")