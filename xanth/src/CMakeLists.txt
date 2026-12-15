cmake_minimum_required(VERSION 3.10)
project(Xanth CXX)

# C++11 at most (ScummVM's limit), no exceptions, no RTTI: the code must be importable into a ScummVM engine unchanged in style.
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
	add_compile_options(-Wall -Wextra -pedantic -fno-exceptions -fno-rtti)
endif()

option(XANTH_SDL2 "Build the SDL2 standalone game (needs SDL2 development files)" OFF)

include_directories(${CMAKE_CURRENT_SOURCE_DIR})

# common/ + legend/: code shared by Legend engines
add_library(legend STATIC
	common/files.cpp
	legend/dcl.cpp
	legend/pic.cpp
	legend/rgn.cpp
	legend/messages.cpp
	legend/audiofiles.cpp
	legend/adlibmusic.cpp
	legend/font.cpp
	legend/surface.cpp
	legend/draw.cpp
	legend/textwindow.cpp
)

# xanth/: Companions of Xanth
file(GLOB XANTH_LOGIC CONFIGURE_DEPENDS xanth/logic/*.cpp)
add_library(xanth_engine STATIC
	xanth/objects.cpp
	xanth/objectnames.cpp
	xanth/grammar.cpp
	xanth/gamestate.cpp
	xanth/game.cpp
	xanth/mainscreen.cpp
	xanth/display.cpp
	xanth/filedialog.cpp
	xanth/mapview.cpp
	xanth/puzzle_sliding.cpp
	xanth/puzzle_matchsticks.cpp
	xanth/puzzle_pentomino.cpp
	xanth/verbs.cpp
	xanth/interface.cpp
	xanth/logic_support.cpp
	xanth/logic_hand.cpp
	xanth/tables/vars.cpp
	${XANTH_LOGIC}
)
target_link_libraries(xanth_engine legend)

enable_testing()

add_executable(test_formats tests/test_formats.cpp)
target_link_libraries(test_formats legend)
add_test(NAME formats COMMAND test_formats)

add_executable(test_objects tests/test_objects.cpp)
target_link_libraries(test_objects xanth_engine)
add_test(NAME objects COMMAND test_objects)

add_executable(test_state tests/test_state.cpp)
target_link_libraries(test_state xanth_engine)
add_test(NAME state COMMAND test_state)

add_executable(test_graphics tests/test_graphics.cpp)
target_link_libraries(test_graphics xanth_engine)
add_test(NAME graphics COMMAND test_graphics)

if(WIN32)
	add_executable(xanth_win32 frontend/win32main.cpp)
	target_link_libraries(xanth_win32 xanth_engine gdi32 user32 winmm)
endif()

# The portable frontend (SDL2, needs its development files: -DSDL2_DIR=<folder with sdl2-config.cmake>, e.g. <SDL2>/x86_64-w64-mingw32/lib/cmake/SDL2).
find_package(SDL2 CONFIG QUIET)
if(SDL2_FOUND)
	add_executable(xanth_sdl frontend/sdlmain.cpp)
	if(TARGET SDL2::SDL2main)
		target_link_libraries(xanth_sdl xanth_engine SDL2::SDL2main SDL2::SDL2)
	else()
		target_link_libraries(xanth_sdl xanth_engine SDL2::SDL2)
	endif()
	if(WIN32 AND SDL2_BINDIR)
		add_custom_command(TARGET xanth_sdl POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "${SDL2_BINDIR}/SDL2.dll" $<TARGET_FILE_DIR:xanth_sdl>)
	endif()
else()
	message(STATUS "SDL2 not found: xanth_sdl is not built (pass -DSDL2_DIR=...)")
endif()

add_executable(xanth_play tools/playcli.cpp)
target_link_libraries(xanth_play xanth_engine)
add_executable(xanth_playlog tools/playlog.cpp)
target_link_libraries(xanth_playlog xanth_engine)
add_executable(xanth_walk tools/walk.cpp)
target_link_libraries(xanth_walk xanth_engine)

add_executable(test_screen tests/test_screen.cpp)
target_link_libraries(test_screen xanth_engine)

add_executable(test_flame tests/test_flame.cpp)
target_link_libraries(test_flame xanth_engine)
add_test(NAME flame COMMAND test_flame)

add_executable(test_music tests/test_music.cpp)
target_link_libraries(test_music xanth_engine)
add_test(NAME music COMMAND test_music)

add_executable(test_help tests/test_help.cpp)
target_link_libraries(test_help xanth_engine)
add_test(NAME help COMMAND test_help)
add_executable(test_filedialog tests/test_filedialog.cpp)
target_link_libraries(test_filedialog xanth_engine)
add_test(NAME filedialog COMMAND test_filedialog)
add_executable(test_map tests/test_map.cpp)
target_link_libraries(test_map xanth_engine)
add_test(NAME map COMMAND test_map)
add_executable(test_system tests/test_system.cpp)
target_link_libraries(test_system xanth_engine)
add_test(NAME system COMMAND test_system)
add_executable(test_pentomino tests/test_pentomino.cpp)
target_link_libraries(test_pentomino xanth_engine)
add_test(NAME pentomino COMMAND test_pentomino)

add_executable(test_sliding tests/test_sliding.cpp)
target_link_libraries(test_sliding xanth_engine)
add_test(NAME sliding COMMAND test_sliding)
add_executable(test_matchsticks tests/test_matchsticks.cpp)
target_link_libraries(test_matchsticks xanth_engine)
add_test(NAME matchsticks COMMAND test_matchsticks)
add_executable(test_puzzle_flow tests/test_puzzle_flow.cpp)
target_link_libraries(test_puzzle_flow xanth_engine)
add_test(NAME puzzle_flow COMMAND test_puzzle_flow)

add_executable(test_conversation tests/test_conversation.cpp)
target_link_libraries(test_conversation xanth_engine)
add_test(NAME conversation COMMAND test_conversation)

add_executable(test_scan tests/test_scan.cpp)
target_link_libraries(test_scan xanth_engine)
add_test(NAME scan COMMAND test_scan)

add_executable(test_grammar tests/test_grammar.cpp)
target_link_libraries(test_grammar xanth_engine)
add_test(NAME grammar COMMAND test_grammar)

# The tests that compare with the original need its data and the analysis tables from the surrounding reverse-engineering tree (not part of a stand-alone checkout):
# when they exist their absolute paths are handed to the tests, otherwise those comparisons are skipped. XANTH_ROOT is the folder that holds game/, game_out/ and reversing/.
set(XANTH_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." CACHE PATH "folder with the original's game files and the analysis database")
set(XANTH_TEST_ENV "")
if(EXISTS "${XANTH_ROOT}/game")
	list(APPEND XANTH_TEST_ENV "XANTH_DATA=${XANTH_ROOT}/game")
endif()
# the whole game, played from the first command to the ending (tests/walkthrough.txt through tools/walk.cpp): needs the original's game files
if(EXISTS "${XANTH_ROOT}/game/OBJECT.DAT")
	add_test(NAME walkthrough COMMAND xanth_walk "${XANTH_ROOT}/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/walkthrough.txt")
endif()
if(EXISTS "${XANTH_ROOT}/reversing/analysis/xanth_objects.tsv")
	list(APPEND XANTH_TEST_ENV "XANTH_OBJECTS=${XANTH_ROOT}/reversing/analysis/xanth_objects.tsv")
endif()
if(EXISTS "${XANTH_ROOT}/game_out/restart.dat")
	list(APPEND XANTH_TEST_ENV "XANTH_RESTART=${XANTH_ROOT}/game_out/restart.dat")
endif()
add_test(NAME screen COMMAND test_screen)
set_tests_properties(formats objects state grammar scan graphics screen conversation flame music help sliding matchsticks pentomino puzzle_flow PROPERTIES ENVIRONMENT "${XANTH_TEST_ENV}")
