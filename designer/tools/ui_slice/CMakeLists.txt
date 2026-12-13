# ae_ui_slice - slice UI controls out of a generated elements layer.
# Cross-platform: PNG codec is the vendored stb_image (third_party/stb),
# no OS imaging APIs (previously GDI+/Windows-only).
add_executable(ae_ui_slice main.cpp)
target_include_directories(ae_ui_slice PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb)
target_link_libraries(ae_ui_slice PRIVATE ae::core)
set_target_properties(ae_ui_slice PROPERTIES FOLDER "Designer Tools")
if(APPLE)
	# The Designer looks for the tool next to its own executable
	# (Contents/MacOS inside the .app); mirror it there in dev builds.
	# The release workflow does the same for the installed bundle.
	add_custom_command(TARGET ae_ui_slice POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E copy_if_different
			$<TARGET_FILE:ae_ui_slice>
			$<TARGET_FILE_DIR:ae_designer_app>/ae_ui_slice
		COMMENT "Mirroring ae_ui_slice into the Designer bundle (macOS)")
endif()
# Ships next to the Designer app in the end-user installer.
install(TARGETS ae_ui_slice RUNTIME DESTINATION bin)
