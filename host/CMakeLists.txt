cmake_minimum_required(VERSION 3.22.1)

project(host LANGUAGES CXX)

find_package(Vulkan REQUIRED)

set(SRC
	glm.hpp
	main.cpp
	pch.hpp
	vkApplication.hpp
	vkApplication.cpp
)

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${SRC})

add_executable(${PROJECT_NAME} ${SRC})

target_precompile_headers(${PROJECT_NAME} PRIVATE pch.hpp)

set_property(TARGET ${PROJECT_NAME} PROPERTY CXX_STANDARD 20)
set_property(TARGET ${PROJECT_NAME} PROPERTY CXX_STANDARD_REQUIRED true)

target_link_libraries(${PROJECT_NAME} PRIVATE CXX_FLAGS glfw glm::glm Vulkan::Vulkan)
add_dependencies(${PROJECT_NAME} shaders)
