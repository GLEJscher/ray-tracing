cmake_minimum_required(VERSION 3.16)
project(neon_alley CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

file(GLOB SHADERS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/shaders/*)
set(SHADER_HEADER ${CMAKE_BINARY_DIR}/generated/shaders.h)
add_custom_command(
  OUTPUT ${SHADER_HEADER}
  COMMAND ${CMAKE_COMMAND} -DSHADER_DIR=${CMAKE_SOURCE_DIR}/shaders -DOUTPUT=${SHADER_HEADER}
          -P ${CMAKE_SOURCE_DIR}/cmake/embed_shaders.cmake
  DEPENDS ${SHADERS} cmake/embed_shaders.cmake)

set(COMMON src/gl.cpp src/scene.cpp src/materials.cpp src/kit.cpp src/map_alley.cpp src/map_station.cpp src/map_garden.cpp
    src/neon_signs.cpp src/player.cpp src/photos.cpp src/renderer.cpp ${SHADER_HEADER})

file(GLOB PHOTOS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/assets/textures/512/*.jpg)
if(EMSCRIPTEN)
  add_executable(neon_alley src/main_web.cpp ${COMMON})
  set_target_properties(neon_alley PROPERTIES OUTPUT_NAME index SUFFIX .html
    LINK_DEPENDS "${CMAKE_SOURCE_DIR}/web/shell.html;${PHOTOS}")
  target_link_options(neon_alley PRIVATE
    -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sALLOW_MEMORY_GROWTH -sENVIRONMENT=web
    --shell-file ${CMAKE_SOURCE_DIR}/web/shell.html
    --preload-file ${CMAKE_SOURCE_DIR}/assets/textures/512@/textures)
else()
  find_package(glfw3 3.3 QUIET)
  if(NOT glfw3_FOUND)  # 설치되어 있지 않으면 내려받아 함께 빌드합니다.
    include(FetchContent)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)  # Linux에서는 X11(XWayland)로 실행
    FetchContent_Declare(glfw URL https://github.com/glfw/glfw/archive/refs/tags/3.4.tar.gz)
    FetchContent_MakeAvailable(glfw)
  endif()
  add_executable(neon_alley src/main_desktop.cpp ${COMMON})
  target_link_libraries(neon_alley PRIVATE glfw)
  # 사진 질감을 실행 파일 옆에 둡니다.
  add_custom_command(TARGET neon_alley POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_SOURCE_DIR}/assets/textures/1024 $<TARGET_FILE_DIR:neon_alley>/textures)
endif()

target_include_directories(neon_alley PRIVATE src third_party ${CMAKE_BINARY_DIR}/generated)
if(MSVC)
  target_compile_options(neon_alley PRIVATE /W3 /utf-8)
else()
  target_compile_options(neon_alley PRIVATE -Wall -Wextra)
endif()
