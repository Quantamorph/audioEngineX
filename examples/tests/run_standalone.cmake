# Runs a standalone example exe with no arguments (demo render) in WORKDIR
# and verifies it exits 0 and wrote a non-trivial *_standalone.wav.
# Vars: EXE, WORKDIR
if(NOT EXISTS "${EXE}")
	message(FATAL_ERROR "standalone exe not found: ${EXE}")
endif()
file(GLOB _old "${WORKDIR}/*_standalone.wav")
if(_old)
	file(REMOVE ${_old})
endif()
execute_process(COMMAND "${EXE}"
	WORKING_DIRECTORY "${WORKDIR}"
	RESULT_VARIABLE _rc)
if(NOT _rc EQUAL 0)
	message(FATAL_ERROR "standalone exe exited with ${_rc}: ${EXE}")
endif()
file(GLOB _wavs "${WORKDIR}/*_standalone.wav")
if(NOT _wavs)
	message(FATAL_ERROR "standalone exe wrote no WAV in ${WORKDIR}")
endif()
list(GET _wavs 0 _wav)
file(SIZE ${_wav} _size)
if(_size LESS 1000)
	message(FATAL_ERROR "standalone WAV suspiciously small (${_size} bytes): ${_wav}")
endif()
message(STATUS "standalone ok: ${_wav} (${_size} bytes)")
