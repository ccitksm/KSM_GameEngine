project(samples LANGUAGES CXX)

set (SAMPLE_SOURCE_FILES
	imgui_impl_glfw.cpp
	imgui_impl_opengl2.cpp
	main.cpp
	Game.cpp
	Stage.cpp
	Character.cpp
	TurnManager.cpp
	Image.cpp
	CollisionFit.cpp
	Texture.cpp
	Assets.cpp
	Sound.cpp)

set (SAMPLE_HEADER_FILES
	imgui_impl_glfw.h
	imgui_impl_opengl2.h
	Game.h
	Stage.h
	Character.h
	TurnManager.h
	Image.h
	CollisionFit.h
	Texture.h
	Assets.h
	Sound.h)

add_executable(samples ${SAMPLE_SOURCE_FILES} ${SAMPLE_HEADER_FILES})
target_include_directories(samples PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../extern/stb)
target_link_libraries(samples PUBLIC box2d-lite glfw imgui glad ${OPENGL_LIBRARIES})

if (WIN32)
	target_link_libraries(samples PUBLIC winmm)
endif()

add_custom_command(TARGET samples POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E copy_directory
		${CMAKE_CURRENT_SOURCE_DIR}/assets
		$<TARGET_FILE_DIR:samples>/assets)
