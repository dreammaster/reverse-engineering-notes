add_library(wl STATIC print.cpp sound.cpp draw.cpp ending.cpp showview.cpp pictures.cpp files.cpp helpers.cpp movement.cpp interact.cpp menu.cpp listmenu.cpp roster.cpp combatmenu.cpp buttons.cpp shop.cpp charscreen.cpp actions.cpp character.cpp combat.cpp mapcells.cpp codec.cpp gamefile.cpp graphics.cpp exe.cpp machine.cpp input.cpp mouse.cpp mainloop.cpp ui.cpp video.cpp assets.cpp mapview.cpp rules.cpp party.cpp text.cpp x86.cpp cursor.cpp diskio.cpp handlers.cpp host.cpp system.cpp)
target_link_libraries(wl PUBLIC shared)
target_compile_options(wl PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra>)

add_executable(wlrun tools/wltool.cpp)
target_link_libraries(wlrun wl)
if(MINGW)
    target_link_options(wlrun PRIVATE -static)
endif()

# development oracle: 8086 interpreter running the original WL.EXE image (not part of the engine)
add_executable(wlemu tools/wlemu.cpp)
target_link_libraries(wlemu wl)
if(MINGW)
    target_link_options(wlemu PRIVATE -static)
endif()

add_executable(wltest tools/wltest.cpp)
target_link_libraries(wltest wl)
if(MINGW)
    target_link_options(wltest PRIVATE -static)
endif()

add_executable(soundcheck tools/soundcheck.cpp)
target_link_libraries(soundcheck wl)
if(MINGW)
    target_link_options(soundcheck PRIVATE -static)
endif()

# the program image the tools read: WL.EXE unpacked and combined with WLA.BIN (set -DWL_EXE=path/to/WL.EXE), or one exported by
# ida_scripts/export_image.py. Nothing derived from the original program is committed.
set(WL_EXE "" CACHE FILEPATH "path of the original WL.EXE")
set(WL_GAME_DIR ${PROJECT_SOURCE_DIR}/../wasteland1/game CACHE PATH "directory with WLA.BIN and the data files")
add_executable(wlimage tools/wlimage.cpp)
target_link_libraries(wlimage wl)
if(MINGW)
    target_link_options(wlimage PRIVATE -static)
endif()
if(WL_EXE AND EXISTS ${WL_EXE})
    add_custom_command(OUTPUT ${PROJECT_BINARY_DIR}/wl_image.bin
        COMMAND wlimage ${WL_EXE} ${WL_GAME_DIR}/WLA.BIN ${PROJECT_BINARY_DIR}/wl_image.bin
        DEPENDS wlimage ${WL_EXE} ${WL_GAME_DIR}/WLA.BIN)
    add_custom_target(wlimage_bin ALL DEPENDS ${PROJECT_BINARY_DIR}/wl_image.bin)
endif()

# the game without a window (scripted keys, screenshots)
add_executable(wlrc tools/wlrc.cpp)
target_link_libraries(wlrc wl)
if(MINGW)
    target_link_options(wlrc PRIVATE -static)
endif()

# function by function comparison with the emulator: register adapters for the C++ functions (ports/, tools/recomp/ports.txt)
set(WL_PORT_TABLE ${PROJECT_BINARY_DIR}/wl_port_table.cpp)
add_custom_command(OUTPUT ${WL_PORT_TABLE}
    COMMAND python ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_ports.py ${CMAKE_CURRENT_SOURCE_DIR}/tools/recomp/ports.txt ${WL_PORT_TABLE}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_ports.py ${CMAKE_CURRENT_SOURCE_DIR}/tools/recomp/ports.txt)
file(GLOB WL_PORTS ports/*.cpp)
add_executable(wlrctest tools/wlrctest.cpp ${WL_PORT_TABLE} ${WL_PORTS})
target_link_libraries(wlrctest wl)
if(MINGW)
    target_link_options(wlrctest PRIVATE -static)
endif()

if(WIN32)
    add_executable(wlplay platform/win32_wl.cpp)
    target_link_libraries(wlplay wl)
    target_link_options(wlplay PRIVATE -static -mwindows)
    target_link_libraries(wlplay winmm)
endif()
