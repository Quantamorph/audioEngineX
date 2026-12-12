# ae_ui_slice - slice UI controls out of a generated elements layer.
# Windows-only for now (GDI+ PNG codec); see main.cpp header comment.
if(WIN32)
	add_executable(ae_ui_slice main.cpp)
	target_link_libraries(ae_ui_slice PRIVATE ae::core gdiplus)
	set_target_properties(ae_ui_slice PROPERTIES FOLDER "Designer Tools")
endif()
