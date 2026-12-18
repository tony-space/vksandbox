cmake_minimum_required(VERSION 4.0.3)

project(shaders)

find_package(Vulkan REQUIRED)

set(SHADER_SOURCE_FILES
	blit1.vert.glsl
	blit1.frag.glsl
)

set(SHADER_PRODUCTS)

foreach(SHADER_SOURCE IN LISTS SHADER_SOURCE_FILES)
	get_filename_component(SHADER_NAME "${SHADER_SOURCE}" NAME_WLE)
	set(SHADER_INPUT "${CMAKE_CURRENT_SOURCE_DIR}/${SHADER_SOURCE}")
	set(SHADER_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${SHADER_NAME}.spv")
	add_custom_command(OUTPUT "${SHADER_OUTPUT}" COMMAND Vulkan::glslangValidator -V "${SHADER_INPUT}" -o "${SHADER_OUTPUT}" DEPENDS "${SHADER_INPUT}"
		COMMENT "Compiling ${SHADER_SOURCE}"
		VERBATIM
	)
	list(APPEND SHADER_PRODUCTS "${SHADER_OUTPUT}")
endforeach()

add_custom_target(${PROJECT_NAME} ALL
	SOURCES ${SHADER_SOURCE_FILES}
	DEPENDS ${SHADER_PRODUCTS}
)
