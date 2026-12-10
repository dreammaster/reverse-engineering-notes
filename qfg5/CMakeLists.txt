cmake_minimum_required(VERSION 3.10)
project(qfg5 CXX)
set(CMAKE_CXX_STANDARD 11)
add_library(qfg5core STATIC src/spk.cpp src/rooms.cpp src/qgm.cpp src/gfx.cpp src/model.cpp src/pano.cpp src/rgd.cpp src/nav.cpp src/script.cpp src/game.cpp)
add_executable(spkdump src/tools/spkdump.cpp)
target_link_libraries(spkdump qfg5core)
add_executable(roomcheck src/tools/roomcheck.cpp)
target_link_libraries(roomcheck qfg5core)
add_executable(qgmdump src/tools/qgmdump.cpp)
target_link_libraries(qgmdump qfg5core)
add_executable(gfxdump src/tools/gfxdump.cpp)
target_link_libraries(gfxdump qfg5core)
add_executable(scene src/tools/scene.cpp)
target_link_libraries(scene qfg5core)
add_executable(modelcheck src/tools/modelcheck.cpp)
target_link_libraries(modelcheck qfg5core)

add_executable(rgddump src/tools/rgddump.cpp)
target_link_libraries(rgddump qfg5core)

add_executable(meshview src/tools/meshview.cpp)
target_link_libraries(meshview qfg5core)

add_executable(navtest src/tools/navtest.cpp)
target_link_libraries(navtest qfg5core)

add_executable(scripttest src/tools/scripttest.cpp)
target_link_libraries(scripttest qfg5core)

add_executable(gamedemo src/tools/gamedemo.cpp)
target_link_libraries(gamedemo qfg5core)

add_executable(animspeed src/tools/animspeed.cpp)
target_link_libraries(animspeed qfg5core)
