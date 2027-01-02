cmake_minimum_required(VERSION 3.10)
project(DeathGateEngine CXX)

# C++11 at most (ScummVM's limit), no exceptions, no RTTI - the rules of xanth/src/README.md
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
if(MINGW)
	set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static")      # not whatever libstdc++ is first on the PATH (Git has its own)
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
	add_compile_options(-Wall -Wextra -pedantic -fno-exceptions -fno-rtti)
endif()

include_directories(${CMAKE_CURRENT_SOURCE_DIR})

# common/ + legend/: shared by the Later-engine games, copied from shannara/src (see README.md)
add_library(legend STATIC
	common/files.cpp
	legend/dcl.cpp
	legend/draw.cpp
	legend/flic.cpp
	legend/font.cpp
	legend/messages.cpp
	legend/pic.cpp
	legend/qvideo.cpp
	legend/rgn.cpp
	legend/surface.cpp
	legend/textwindow.cpp
	legend/xmidi.cpp
)

add_library(dgate_engine STATIC
	dgate/automap.cpp
	dgate/command.cpp
	dgate/datafiles.cpp
	dgate/dialogs.cpp
	dgate/talkscreen.cpp
	dgate/game.cpp
	dgate/gamestate.cpp
	dgate/layout.cpp
	dgate/logic/abri.cpp
	dgate/logic/castle.cpp
	dgate/logic/cave.cpp
	dgate/logic/chelestra.cpp
	dgate/logic/city.cpp
	dgate/logic/contents.cpp
	dgate/logic/conversation.cpp
	dgate/logic/council.cpp
	dgate/logic/dialogs.cpp
	dgate/logic/dispatch.cpp
	dgate/logic/drevlin.cpp
	dgate/logic/elven_ship.cpp
	dgate/logic/end.cpp
	dgate/logic/equilan.cpp
	dgate/logic/logic.cpp
	dgate/logic/menus.cpp
	dgate/logic/necropolis.cpp
	dgate/logic/nexus.cpp
	dgate/logic/nursery.cpp
	dgate/logic/offer.cpp
	dgate/logic/overlays.cpp
	dgate/logic/player.cpp
	dgate/logic/regular.cpp
	dgate/logic/rooms.cpp
	dgate/logic/secret_cave.cpp
	dgate/logic/ship.cpp
	dgate/logic/special.cpp
	dgate/logic/square.cpp
	dgate/logic/tytan.cpp
	dgate/logic/verbs.cpp
	dgate/logic/village.cpp
	dgate/logic/volkaran.cpp
	dgate/logic/vortex.cpp
	dgate/mainscreen.cpp
	dgate/picture.cpp
	dgate/programtext.cpp
	dgate/region.cpp
	dgate/roomview.cpp
	dgate/savescreen.cpp
	dgate/screen.cpp
	dgate/screens/board.cpp
	dgate/screens/book.cpp
	dgate/screens/clock.cpp
	dgate/screens/focus.cpp
	dgate/screens/cutscene.cpp
	dgate/screens/flight.cpp
	dgate/screens/landing.cpp
	dgate/screens/magic.cpp
	dgate/screens/pipe.cpp
	dgate/screens/video.cpp
	dgate/screens/special.cpp
	dgate/tables/initial_state.cpp
	dgate/tables/screen.cpp
	dgate/text.cpp
	dgate/world.cpp
)
target_link_libraries(dgate_engine legend)

add_executable(export tools/export.cpp)
target_link_libraries(export dgate_engine)
add_executable(state_ops tools/state_ops.cpp)
target_link_libraries(state_ops dgate_engine)
add_executable(make_save tools/make_save.cpp)
target_link_libraries(make_save dgate_engine)
add_executable(play frontend/play.cpp frontend/audio.cpp)
target_link_libraries(play dgate_engine)
if(WIN32)
	add_executable(dgate_win frontend/win32_main.cpp frontend/audio.cpp)
	target_link_libraries(dgate_win dgate_engine gdi32 user32 winmm)
	if(MINGW)
		target_link_libraries(dgate_win -mwindows)
	endif()
endif()
add_executable(rules_ops tools/rules_ops.cpp)
target_link_libraries(rules_ops dgate_engine)

# Tests; those that need the game's files are skipped (exit code 77) without them
enable_testing()
set(DGATE_GAME "${CMAKE_CURRENT_SOURCE_DIR}/../game" CACHE PATH "folder with the CD's DGATE and DGATEVGA")
set(DGATE_ANALYSIS "${CMAKE_CURRENT_SOURCE_DIR}/../reversing/analysis")
foreach(test test_formats test_references test_state)
	add_executable(${test} tests/${test}.cpp)
	target_link_libraries(${test} dgate_engine)
endforeach()
add_test(NAME state COMMAND test_state)
add_executable(test_audio tests/test_audio.cpp frontend/audio.cpp)
target_link_libraries(test_audio dgate_engine)
add_test(NAME audio COMMAND test_audio ${DGATE_GAME}/DGATE)
set_tests_properties(audio PROPERTIES SKIP_RETURN_CODE 77)
add_test(NAME formats_svga COMMAND test_formats ${DGATE_GAME}/DGATE svga)
add_test(NAME formats_vga COMMAND test_formats ${DGATE_GAME}/DGATEVGA vga)
add_test(NAME references_svga COMMAND test_references ${DGATE_GAME}/DGATE ${DGATE_ANALYSIS} svga)
add_test(NAME references_vga COMMAND test_references ${DGATE_GAME}/DGATEVGA ${DGATE_ANALYSIS} vga)

# Comparisons with the original in the CPU emulator: need Python with the module unicorn, and Dgate.LE (reversing/scripts/extract_le.py)
find_program(PYTHON NAMES python3 python)
if(PYTHON)
	add_test(NAME screens COMMAND ${PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_screen.py $<TARGET_FILE_DIR:play> ${DGATE_GAME}/DGATE ${CMAKE_CURRENT_BINARY_DIR}/screens)
	set_tests_properties(screens PROPERTIES SKIP_RETURN_CODE 77)
	add_test(NAME compare_state COMMAND ${PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/tests/compare_state.py $<TARGET_FILE:state_ops>)
	add_test(NAME compare_rules_random COMMAND ${PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/tests/compare_rules.py $<TARGET_FILE:rules_ops> 8)
	add_test(NAME compare_rules_aimed COMMAND ${PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/tests/compare_rules.py $<TARGET_FILE:rules_ops> aimed)
	add_test(NAME compare_rules_talk COMMAND ${PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/tests/compare_rules.py $<TARGET_FILE:rules_ops> talk 0 12)
	# the game played through from the beginning, compared after every command
	add_test(NAME walk COMMAND ${PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/tests/walk.py $<TARGET_FILE:rules_ops> -q)
	# the rules read texts from the program by address, which the VGA version has elsewhere: the same walk with the engine on its files
	add_test(NAME walk_vga COMMAND ${PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/tests/walk.py $<TARGET_FILE:rules_ops> -q)
	set_tests_properties(walk_vga PROPERTIES ENVIRONMENT DGATE_ENGINE_GAME=${DGATE_GAME}/DGATEVGA)
	# each of them keeps several processors busy
	add_test(NAME compare_video COMMAND ${PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/tests/compare_video.py $<TARGET_FILE:export> ${DGATE_GAME} --frames 8)
	set_tests_properties(compare_state compare_rules_random compare_rules_aimed compare_rules_talk compare_video walk walk_vga PROPERTIES SKIP_RETURN_CODE 77 RUN_SERIAL TRUE)
endif()

set_tests_properties(formats_svga formats_vga references_svga references_vga PROPERTIES SKIP_RETURN_CODE 77)
