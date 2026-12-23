cmake_minimum_required(VERSION 3.24)
project(FRACTURE VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Dependencies are pinned to exact versions. FRACTURE_DEPS may point at local copies.
include(FetchContent)
set(FRACTURE_DEPS "" CACHE PATH "Folder with already downloaded dependencies")
set(FETCHCONTENT_QUIET ON)
function(fracture_dep name dir repo tag)
  if(FRACTURE_DEPS AND EXISTS "${FRACTURE_DEPS}/${dir}")
    FetchContent_Declare(${name} SOURCE_DIR "${FRACTURE_DEPS}/${dir}" ${ARGN})
  else()
    FetchContent_Declare(${name} GIT_REPOSITORY https://github.com/${repo} GIT_TAG ${tag} GIT_SHALLOW TRUE ${ARGN})
  endif()
endfunction()

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_WAYLAND OFF CACHE BOOL "" FORCE)
fracture_dep(SDL3 SDL libsdl-org/SDL release-3.4.8)

set(OVERRIDE_CXX_FLAGS OFF CACHE BOOL "" FORCE)
set(ENABLE_ALL_WARNINGS OFF CACHE BOOL "" FORCE)
set(INTERPROCEDURAL_OPTIMIZATION OFF CACHE BOOL "" FORCE)
set(GENERATE_DEBUG_SYMBOLS OFF CACHE BOOL "" FORCE)
set(ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(ENABLE_OBJECT_STREAM OFF CACHE BOOL "" FORCE)
set(DEBUG_RENDERER_IN_DEBUG_AND_RELEASE OFF CACHE BOOL "" FORCE)
set(PROFILER_IN_DEBUG_AND_RELEASE OFF CACHE BOOL "" FORCE)
set(CROSS_PLATFORM_DETERMINISTIC ON CACHE BOOL "" FORCE)
foreach(o JPH_USE_DX12 JPH_USE_VK JPH_USE_MTL JPH_USE_CPU_COMPUTE)
  set(${o} OFF CACHE BOOL "" FORCE)
endforeach()
# SSE4.2 only: runs on every 64-bit gaming PC, and avoids a MinGW stack alignment bug with AVX.
foreach(o USE_AVX USE_AVX2 USE_F16C USE_FMADD USE_LZCNT USE_TZCNT)
  set(${o} OFF CACHE BOOL "" FORCE)
endforeach()
fracture_dep(JoltPhysics JoltPhysics jrouwe/JoltPhysics v5.7.0 SOURCE_SUBDIR Build)
fracture_dep(glm glm g-truc/glm 1.0.3)
fracture_dep(imgui imgui ocornut/imgui v1.93.1)
fracture_dep(volk volk zeux/volk vulkan-sdk-1.4.370.0 SOURCE_SUBDIR none)
fracture_dep(vma VulkanMemoryAllocator GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator v3.5.0 SOURCE_SUBDIR none)
fracture_dep(vkheaders Vulkan-Headers KhronosGroup/Vulkan-Headers vulkan-sdk-1.4.370.0 SOURCE_SUBDIR none)
fracture_dep(doctest doctest doctest/doctest v2.5.3 SOURCE_SUBDIR none)
fracture_dep(stb stb nothings/stb 21866938dc8288aec83f31bb02e655a0d3847cd7 SOURCE_SUBDIR none)
FetchContent_MakeAvailable(SDL3 JoltPhysics glm imgui volk vma vkheaders doctest stb)

# Shaders: GLSL -> SPIR-V -> header
find_program(GLSLANG NAMES glslangValidator glslang REQUIRED)
file(GLOB SHADER_COMMON CONFIGURE_DEPENDS shaders/*.glsl)
file(GLOB SHADERS CONFIGURE_DEPENDS shaders/*.vert shaders/*.frag shaders/*.comp)
foreach(s ${SHADERS})
  get_filename_component(n ${s} NAME)
  string(REPLACE "." "_" v ${n})
  set(spv ${CMAKE_BINARY_DIR}/spv/${n}.spv)
  set(hdr ${CMAKE_BINARY_DIR}/spv/${v}.h)
  add_custom_command(OUTPUT ${hdr}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/spv
    COMMAND ${GLSLANG} --quiet -V --target-env vulkan1.3 -I${CMAKE_SOURCE_DIR}/shaders ${s} -o ${spv}
    COMMAND ${CMAKE_COMMAND} -DIN=${spv} -DOUT=${hdr} -DNAME=spv_${v} -P ${CMAKE_SOURCE_DIR}/cmake/embed.cmake
    DEPENDS ${s} ${SHADER_COMMON} VERBATIM)
  list(APPEND SHADER_HEADERS ${hdr})
endforeach()
# The interface font is built in too.
file(COPY ${imgui_SOURCE_DIR}/misc/fonts/Roboto-Medium.ttf DESTINATION ${CMAKE_BINARY_DIR}/font)
add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/spv/font_ttf.h
  COMMAND ${CMAKE_COMMAND} -DIN=${CMAKE_BINARY_DIR}/font/Roboto-Medium.ttf -DOUT=${CMAKE_BINARY_DIR}/spv/font_ttf.h
          -DNAME=font_ttf -DBYTES=1 -P ${CMAKE_SOURCE_DIR}/cmake/embed.cmake VERBATIM)
list(APPEND SHADER_HEADERS ${CMAKE_BINARY_DIR}/spv/font_ttf.h)
add_custom_target(shaders DEPENDS ${SHADER_HEADERS})

# Simulation code: no graphics, so tests can run anywhere.
add_library(fracture_sim STATIC
  src/materials/materials.cpp src/physics/physics.cpp src/player/player.cpp
  src/tools/grabber.cpp src/tools/spawner.cpp src/game/yard.cpp
  src/destruction/patterns.cpp src/destruction/destruction.cpp src/structure/frame.cpp)
target_include_directories(fracture_sim PUBLIC src)
target_link_libraries(fracture_sim PUBLIC Jolt glm::glm)
target_compile_definitions(fracture_sim PUBLIC GLM_FORCE_DEPTH_ZERO_TO_ONE GLM_ENABLE_EXPERIMENTAL)

add_library(thirdparty STATIC src/render/thirdparty.cpp ${volk_SOURCE_DIR}/volk.c
  ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp)
target_include_directories(thirdparty SYSTEM PUBLIC ${vkheaders_SOURCE_DIR}/include ${volk_SOURCE_DIR}
  ${vma_SOURCE_DIR}/include ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends ${stb_SOURCE_DIR})
target_compile_definitions(thirdparty PUBLIC VK_NO_PROTOTYPES IMGUI_IMPL_VULKAN_USE_VOLK)
target_link_libraries(thirdparty PUBLIC SDL3::SDL3-static)

add_executable(FRACTURE src/main.cpp src/game/app.cpp src/game/hud.cpp
  src/render/renderer.cpp src/render/vk.cpp src/render/meshes.cpp)
add_dependencies(FRACTURE shaders)
target_include_directories(FRACTURE PRIVATE ${CMAKE_BINARY_DIR}/spv)
target_compile_definitions(FRACTURE PRIVATE FRACTURE_VERSION="${PROJECT_VERSION}")
target_link_libraries(FRACTURE PRIVATE fracture_sim thirdparty)
target_compile_options(FRACTURE PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
target_compile_options(fracture_sim PRIVATE -Wall -Wextra)
if(MINGW)
  target_link_options(FRACTURE PRIVATE -static -mwindows -s)
elseif(UNIX)
  target_link_libraries(FRACTURE PRIVATE ${CMAKE_DL_LIBS})
endif()

enable_testing()
add_executable(fracture_tests tests/test_main.cpp tests/test_physics.cpp tests/test_structure.cpp)
target_include_directories(fracture_tests PRIVATE ${doctest_SOURCE_DIR}/doctest)
target_link_libraries(fracture_tests PRIVATE fracture_sim)
if(MINGW)
  target_link_options(fracture_tests PRIVATE -static)
endif()
add_test(NAME fracture_tests COMMAND fracture_tests)
