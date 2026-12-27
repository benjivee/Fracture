cmake_minimum_required(VERSION 3.24)
project(FRACTURE VERSION 0.40.0 LANGUAGES C CXX)
# With Emscripten this builds the game as one page, index.html. With a normal compiler it builds the tests.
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

if(EMSCRIPTEN)
  add_compile_options(-fwasm-exceptions)
  add_link_options(-fwasm-exceptions)
  set(USE_WASM_SIMD ON CACHE BOOL "" FORCE)
endif()
foreach(o OVERRIDE_CXX_FLAGS ENABLE_ALL_WARNINGS INTERPROCEDURAL_OPTIMIZATION GENERATE_DEBUG_SYMBOLS ENABLE_INSTALL ENABLE_OBJECT_STREAM
        DEBUG_RENDERER_IN_DEBUG_AND_RELEASE PROFILER_IN_DEBUG_AND_RELEASE JPH_USE_DX12 JPH_USE_VK JPH_USE_MTL JPH_USE_CPU_COMPUTE)
  set(${o} OFF CACHE BOOL "" FORCE)
endforeach()
set(CROSS_PLATFORM_DETERMINISTIC ON CACHE BOOL "" FORCE)
fracture_dep(JoltPhysics JoltPhysics jrouwe/JoltPhysics v5.7.0 SOURCE_SUBDIR Build)
fracture_dep(glm glm g-truc/glm 1.0.3)
FetchContent_MakeAvailable(JoltPhysics glm)

# The simulation has no graphics in it, so tests can run anywhere.
add_library(fracture_sim STATIC
  src/materials/materials.cpp src/physics/physics.cpp src/player/player.cpp
  src/tools/grabber.cpp src/tools/breaker.cpp src/tools/spawner.cpp src/tools/builder.cpp src/tools/mender.cpp src/tools/toolbox.cpp src/tools/arsenal.cpp src/game/garage.cpp src/game/fetch.cpp src/game/nuke.cpp src/game/military.cpp src/game/secret.cpp src/game/ramparts.cpp src/game/works.cpp src/game/airport.cpp src/game/wilds.cpp src/game/fire_mountain.cpp src/game/meadow.cpp src/game/wild_buildings.cpp src/game/flow.cpp src/game/slides.cpp src/game/tsunami.cpp src/game/volcano.cpp src/physics/land.cpp src/physics/dig.cpp src/game/digging.cpp src/physics/climate.cpp src/game/weather.cpp src/game/disasters.cpp src/game/recorder.cpp src/game/film.cpp src/game/water.cpp src/game/regions.cpp src/game/travel.cpp src/game/outlines.cpp src/game/keys.cpp src/game/interiors.cpp src/game/region_buildings.cpp src/game/yard.cpp
  src/game/building.cpp src/game/structures.cpp src/game/district.cpp src/game/career.cpp src/game/work.cpp src/game/city.cpp src/game/city_buildings.cpp src/game/downtown.cpp src/game/shapes.cpp src/game/east_city.cpp
  src/destruction/patterns.cpp src/destruction/destruction.cpp src/destruction/fire.cpp src/structure/frame.cpp)
target_include_directories(fracture_sim PUBLIC src)
target_link_libraries(fracture_sim PUBLIC Jolt glm::glm)
target_compile_definitions(fracture_sim PUBLIC GLM_FORCE_DEPTH_ZERO_TO_ONE GLM_ENABLE_EXPERIMENTAL)
target_compile_options(fracture_sim PRIVATE -Wall -Wextra)

if(EMSCRIPTEN)
  fracture_dep(imgui imgui ocornut/imgui v1.93.1)
  FetchContent_MakeAvailable(imgui)
  add_library(ui STATIC ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
  set_source_files_properties(${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp PROPERTIES COMPILE_OPTIONS "-include;${CMAKE_SOURCE_DIR}/src/render/quick_gl.h")
  target_include_directories(ui SYSTEM PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
  target_compile_definitions(ui PUBLIC IMGUI_IMPL_OPENGL_ES3 IMGUI_DISABLE_DEMO_WINDOWS)

  # Shaders and the interface font are built into the program.
  file(GLOB SHADERS CONFIGURE_DEPENDS shaders/*)
  set(GEN ${CMAKE_BINARY_DIR}/gen)
  file(MAKE_DIRECTORY ${GEN})
  add_custom_command(OUTPUT ${GEN}/shaders.h DEPENDS ${SHADERS} cmake/embed.cmake VERBATIM
    COMMAND ${CMAKE_COMMAND} -DDIR=${CMAKE_SOURCE_DIR}/shaders -DOUT=${GEN}/shaders.h -P ${CMAKE_SOURCE_DIR}/cmake/embed.cmake)
  add_custom_command(OUTPUT ${GEN}/font_ttf.h DEPENDS cmake/embed.cmake VERBATIM
    COMMAND ${CMAKE_COMMAND} -DFONT=${imgui_SOURCE_DIR}/misc/fonts/Roboto-Medium.ttf -DNAME=font_ttf -DOUT=${GEN}/font_ttf.h -P ${CMAKE_SOURCE_DIR}/cmake/embed.cmake)
  add_custom_command(OUTPUT ${GEN}/icons_ttf.h DEPENDS cmake/embed.cmake assets/icons.ttf VERBATIM
    COMMAND ${CMAKE_COMMAND} -DFONT=${CMAKE_SOURCE_DIR}/assets/icons.ttf -DNAME=icons_ttf -DOUT=${GEN}/icons_ttf.h -P ${CMAKE_SOURCE_DIR}/cmake/embed.cmake)

  add_executable(index src/main.cpp src/platform/web.cpp src/audio/sound.cpp src/game/app.cpp src/game/hearing.cpp src/game/hud.cpp src/game/key_page.cpp src/game/board.cpp src/game/armoury.cpp src/game/disaster_view.cpp src/game/slides_view.cpp src/game/pits_view.cpp src/game/replay.cpp src/game/map.cpp src/game/gallery.cpp src/game/avatar.cpp src/game/driving.cpp src/game/effects.cpp src/render/renderer.cpp src/render/meshes.cpp src/render/body.cpp src/render/carbody.cpp src/render/airframe.cpp
    ${GEN}/shaders.h ${GEN}/font_ttf.h ${GEN}/icons_ttf.h)
  set_target_properties(index PROPERTIES SUFFIX .html LINK_DEPENDS "${CMAKE_SOURCE_DIR}/web/shell.html;${CMAKE_SOURCE_DIR}/web/sound.js")
  target_include_directories(index PRIVATE ${GEN})
  target_compile_definitions(index PRIVATE FRACTURE_VERSION="${PROJECT_VERSION}")
  target_compile_options(index PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
  target_link_libraries(index PRIVATE fracture_sim ui)
  target_link_options(index PRIVATE --shell-file ${CMAKE_SOURCE_DIR}/web/shell.html --pre-js ${CMAKE_SOURCE_DIR}/web/sound.js -sSINGLE_FILE=1 -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2
    -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=134217728 -sSTACK_SIZE=1048576 -sENVIRONMENT=web -sMINIFY_HTML=0 -sEXIT_RUNTIME=0
    -sGL_ENABLE_GET_PROC_ADDRESS=0 -sEXPORTED_RUNTIME_METHODS=ccall,stringToNewUTF8,UTF8ToString,HEAPU8 -sEXPORTED_FUNCTIONS=_main,_malloc,_free)
else()
  fracture_dep(doctest doctest doctest/doctest v2.5.3 SOURCE_SUBDIR none)
  FetchContent_MakeAvailable(doctest)
  enable_testing()
  add_executable(fracture_tests tests/test_main.cpp tests/test_physics.cpp tests/test_structure.cpp tests/test_destruction.cpp tests/test_collapse.cpp tests/test_district.cpp tests/test_career.cpp tests/test_arsenal.cpp tests/test_garage.cpp tests/test_military.cpp tests/test_airport.cpp tests/test_east.cpp tests/test_shapes.cpp tests/test_weather.cpp tests/test_regions.cpp tests/test_wilds.cpp tests/test_border.cpp tests/test_tsunami.cpp tests/test_volcano.cpp tests/test_digging.cpp tests/test_interiors.cpp tests/test_disasters.cpp tests/test_recorder.cpp tests/test_travel.cpp tests/test_keys.cpp)
  target_include_directories(fracture_tests PRIVATE ${doctest_SOURCE_DIR}/doctest)
  target_link_libraries(fracture_tests PRIVATE fracture_sim)
  add_test(NAME fracture_tests COMMAND fracture_tests)
endif()
