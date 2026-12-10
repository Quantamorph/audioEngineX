# AeInstallConsumer.cmake - script-mode driver for the ae_install_consumer test.
#
# Invoked via `cmake -P` from ctest. Installs the built SDK to a temp prefix,
# then configures + builds + runs a tiny find_package(ae CONFIG) consumer that
# links ae::core + ae::project. Proves the exported SDK is self-contained.
#
# Inputs (-D): SDK_BUILD_DIR, SDK_BUILD_TYPE, SDK_IC_DIR, CMAKE_COMMAND.
# Exits non-zero (FATAL_ERROR) on any failure so ctest reports the test failed.

if(NOT SDK_BUILD_DIR OR NOT SDK_IC_DIR OR NOT CMAKE_COMMAND)
	message(FATAL_ERROR "AeInstallConsumer: missing required -D inputs")
endif()

set(_prefix "${SDK_IC_DIR}/prefix")
set(_build "${SDK_IC_DIR}/build")

# The consumer must use the same configuration as the installed SDK
# (imported locations are config-specific); default Release for
# multi-config parents where CMAKE_BUILD_TYPE is empty.
if(NOT SDK_BUILD_TYPE)
	set(SDK_BUILD_TYPE Release)
endif()

# Clean slate (keep the configure-time CMakeLists.txt + main.cpp).
file(REMOVE_RECURSE "${_prefix}" "${_build}")
file(MAKE_DIRECTORY "${_prefix}" "${_build}")

# 1) Install the SDK into the temp prefix.
execute_process(
	COMMAND "${CMAKE_COMMAND}" --install "${SDK_BUILD_DIR}" --prefix "${_prefix}"
	RESULT_VARIABLE _rc
	OUTPUT_VARIABLE _out
	ERROR_VARIABLE _err)
if(NOT _rc EQUAL 0)
	message(FATAL_ERROR "AeInstallConsumer: install failed (${_rc})\n${_out}\n${_err}")
endif()

# 2) Configure the consumer against the installed package. Pass ae_DIR directly
#    (the exact config location) so the lookup never depends on prefix search.
execute_process(
	COMMAND "${CMAKE_COMMAND}" -S "${SDK_IC_DIR}" -B "${_build}"
		-G "Ninja"
		-DCMAKE_BUILD_TYPE=${SDK_BUILD_TYPE}
		"-Dae_DIR=${_prefix}/lib/cmake/ae"
		"-DCMAKE_PREFIX_PATH=${_prefix}"
	RESULT_VARIABLE _rc
	OUTPUT_VARIABLE _out
	ERROR_VARIABLE _err)
if(NOT _rc EQUAL 0)
	message(FATAL_ERROR "AeInstallConsumer: consumer configure failed (${_rc})\n${_out}\n${_err}")
endif()

# 3) Build the consumer.
execute_process(
	COMMAND "${CMAKE_COMMAND}" --build "${_build}"
	RESULT_VARIABLE _rc
	OUTPUT_VARIABLE _out
	ERROR_VARIABLE _err)
if(NOT _rc EQUAL 0)
	message(FATAL_ERROR "AeInstallConsumer: consumer build failed (${_rc})\n${_out}\n${_err}")
endif()

# 4) Run the consumer; it prints the path filename + plugin name.
set(_exe "${_build}/consumer")
if(WIN32)
	set(_exe "${_build}/consumer.exe")
	# For shared builds, copy the installed DLLs next to the exe so the loader
	# finds them (the consumer is outside the build tree).
	file(GLOB _dlls "${_prefix}/bin/*.dll")
	file(COPY ${_dlls} DESTINATION "${_build}")
endif()
execute_process(
	COMMAND "${_exe}"
	RESULT_VARIABLE _rc
	OUTPUT_VARIABLE _out
	ERROR_VARIABLE _err)
if(NOT _rc EQUAL 0)
	message(FATAL_ERROR "AeInstallConsumer: consumer run failed (${_rc})\n${_out}\n${_err}")
endif()

message(STATUS "AeInstallConsumer: OK\n${_out}")
