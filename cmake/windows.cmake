find_package(Vulkan REQUIRED COMPONENTS glslc)
set(shader_dir "${BIN}/assets/shaders")
file(GLOB SHADER_PARTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.glsl")
foreach(shader IN ITEMS scene.vert scene.frag reflection.vert reflection.frag shadow.vert sprite.vert sprite.frag
                        post.vert ambient.frag bloom.frag finish.frag hud.vert hud.frag)
    set(file "${shader_dir}/${shader}.spv")
    add_custom_command(OUTPUT "${file}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${shader_dir}"
        COMMAND Vulkan::glslc --target-env=vulkan1.3 --target-spv=spv1.5 -O "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader}" -o "${file}"
        DEPENDS "shaders/${shader}" ${SHADER_PARTS} VERBATIM)
    list(APPEND SPIRV "${file}")
endforeach()
set(ray_shader "${shader_dir}/scene.rt.frag.spv")
add_custom_command(OUTPUT "${ray_shader}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${shader_dir}"
    COMMAND Vulkan::glslc --target-env=vulkan1.3 --target-spv=spv1.5 -DTC_RAYS=1 -O "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene.frag" -o "${ray_shader}"
    DEPENDS shaders/scene.frag ${SHADER_PARTS} VERBATIM)
add_custom_target(shaders DEPENDS ${SPIRV} "${ray_shader}")
target_sources(desktop PRIVATE src/graphics.cpp src/d3d11.cpp)
target_link_libraries(desktop PUBLIC dxgi d3d11 advapi32 gdi32 user32 shell32 windowscodecs ole32)
include(cmake/dxshader.cmake)
# The native Visual Studio projects compile C++ themselves. Share the shader
# recipes and DXR detection with the command-line build.
add_custom_target(windows_shaders DEPENDS ${dx_headers})
add_dependencies(windows_shaders shaders)
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/shader_features.hpp"
    CONTENT "#pragma once\n$<$<BOOL:${TC_DXC}>:#define TC_DXR_SHADERS 1\n>")
target_sources(desktop PRIVATE src/renderer.cpp src/d3d12.cpp)
target_link_libraries(desktop PUBLIC Vulkan::Vulkan d3d12 opengl32 delayimp)
target_link_options(desktop INTERFACE /DELAYLOAD:vulkan-1.dll /DELAYLOAD:d3d12.dll /DELAYLOAD:opengl32.dll)
add_executable(TitanCommand WIN32 src/main.cpp assets/titan.rc)
target_include_directories(TitanCommand PRIVATE assets)
set_source_files_properties(assets/titan.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/titan.ico;${CMAKE_CURRENT_SOURCE_DIR}/assets/wrench.cur")
if(TC_DEMO_EDITION)
    set_property(SOURCE assets/titan.rc APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/demo-credits.txt")
endif()
add_dependencies(TitanCommand shaders)
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT TitanCommand)
