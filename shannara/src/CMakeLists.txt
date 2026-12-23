cmake_minimum_required(VERSION 3.10)
project(ShannaraEngine CXX)

# C++11 at most (ScummVM's limit), no exceptions, no RTTI - same rules as xanth/src.
set(CMAKE_CXX_STANDARD 11)
if(NOT CMAKE_BUILD_TYPE)
	add_compile_options(-O1)      # unoptimized, the translated code runs about ten times slower
endif()
if(MINGW)
	set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static")      # not whatever libstdc++ is first on the PATH (Git has its own)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
	add_compile_options(-Wall -Wextra -pedantic -fno-exceptions -fno-rtti)
endif()

include_directories(${CMAKE_CURRENT_SOURCE_DIR})

# common/ + legend/: code shared by the Later-engine games (copied from xanth/src, to be merged into src/later/ when both games are done)
add_library(legend STATIC
	common/files.cpp
	legend/dcl.cpp
	legend/pic.cpp
	legend/font.cpp
	legend/rgn.cpp
	legend/surface.cpp
	legend/draw.cpp
	legend/textwindow.cpp
	legend/flic.cpp
	legend/xmidi.cpp
	legend/qvideo.cpp
)

# shannara/: the game (object model, logic, interface) - filled in milestone by milestone, see docs/milestones.md
enable_testing()

add_library(shannara_engine STATIC
	shannara/datafiles.cpp
	shannara/exeimage.cpp
	shannara/game.cpp
	shannara/gamestate.cpp
	shannara/verbs.cpp
	shannara/runtime.cpp
	shannara/world.cpp
	shannara/text.cpp
	shannara/screen.cpp
	shannara/tables/initial_state.cpp
	shannara/region.cpp
	shannara/picregions.cpp
	shannara/interface.cpp
	shannara/journal.cpp
	shannara/music.cpp
	shannara/cutscene.cpp
	shannara/combat.cpp
	shannara/map.cpp
	shannara/combatview.cpp
	legend/messages.cpp
)
target_link_libraries(shannara_engine legend)

# The translated handlers (game_out/gen_objh.cpp, made by tools/handlers_gen.py: it holds game text, so it is not in the repository). The interface needs them.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../game_out/gen_objh.cpp")
	set(SHANNARA_HAVE_HANDLERS ON)
	target_compile_definitions(shannara_engine PUBLIC SHANNARA_GEN_HANDLERS)
	add_library(shannara_handlers OBJECT ../game_out/gen_objh.cpp)      # (built without SHANNARA_GEN_HANDLERS: it defines those handlers itself)
	target_compile_options(shannara_handlers PRIVATE -w)
	target_sources(shannara_engine PRIVATE $<TARGET_OBJECTS:shannara_handlers>)
	if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../game_out/gen_cut.cpp")      # the cutscene script (tools/gen_cutscenes.py)
		target_sources(shannara_handlers PRIVATE ../game_out/gen_cut.cpp)
		target_compile_definitions(shannara_engine PUBLIC SHANNARA_GEN_CUTSCENES)
	endif()
	if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../game_out/gen_combat.cpp")    # the combat engine (tools/gen_combat.py)
		target_sources(shannara_handlers PRIVATE ../game_out/gen_combat.cpp)
		target_compile_definitions(shannara_engine PUBLIC SHANNARA_GEN_COMBAT)
	endif()
endif()

add_executable(test_formats tests/test_formats.cpp)
target_link_libraries(test_formats shannara_engine)
# SHANNARA_DATA = the game folder, SHANNARA_PICS = the unpacked SHANnnn.PIC files (PICS.UHA extracted); skipped when they are not there
set(SHANNARA_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." CACHE PATH "folder with game/ and game_out/")
set(SHANNARA_TEST_ENV "")
if(EXISTS "${SHANNARA_ROOT}/game/SHANSTR.DAT")
	list(APPEND SHANNARA_TEST_ENV "SHANNARA_DATA=${SHANNARA_ROOT}/game")
endif()
if(EXISTS "${SHANNARA_ROOT}/game_out/pics")
	list(APPEND SHANNARA_TEST_ENV "SHANNARA_PICS=${SHANNARA_ROOT}/game_out/pics")
endif()
if(EXISTS "${SHANNARA_ROOT}/game_out/oracle_s1.png.idx")
	list(APPEND SHANNARA_TEST_ENV "SHANNARA_ORACLE_FRAME=${SHANNARA_ROOT}/game_out/oracle_s1.png.idx")
endif()
if(EXISTS "${SHANNARA_ROOT}/game_out/oracle_t16.png.idx")
	list(APPEND SHANNARA_TEST_ENV "SHANNARA_ORACLE_TEXT_FRAME=${SHANNARA_ROOT}/game_out/oracle_t16.png.idx")
endif()
if(EXISTS "${SHANNARA_ROOT}/game_out/flics/FLICS/1910.FLC")
	list(APPEND SHANNARA_TEST_ENV "SHANNARA_FLICS=${SHANNARA_ROOT}/game_out/flics/FLICS")
endif()
if(EXISTS "${SHANNARA_ROOT}/game_out/oracle_j1.png.idx")
	list(APPEND SHANNARA_TEST_ENV "SHANNARA_ORACLE_JOURNAL_FRAME=${SHANNARA_ROOT}/game_out/oracle_j1.png.idx" "SHANNARA_JOURNAL_HEADING=Shady Vale")
endif()
if(EXISTS "${SHANNARA_ROOT}/game_out/oracle_p1k.png.idx")
	list(APPEND SHANNARA_TEST_ENV "SHANNARA_ORACLE_PAGE2_FRAME=${SHANNARA_ROOT}/game_out/oracle_p1k.png.idx" "SHANNARA_ORACLE_PAGE3_FRAME=${SHANNARA_ROOT}/game_out/oracle_p2k.png.idx" "SHANNARA_JOURNAL_HEADING2=SHADY VALE")
endif()
foreach(frame IN ITEMS "NOTES:oracle_y1" "FIND:oracle_qf" "BACK:oracle_b1")
	string(REPLACE ":" ";" parts "${frame}")
	list(GET parts 0 kind)
	list(GET parts 1 file)
	if(EXISTS "${SHANNARA_ROOT}/game_out/${file}.png.idx")
		list(APPEND SHANNARA_TEST_ENV "SHANNARA_ORACLE_${kind}_FRAME=${SHANNARA_ROOT}/game_out/${file}.png.idx")
	endif()
endforeach()
list(APPEND SHANNARA_TEST_ENV "SHANNARA_NOTES_HEADING=Player Notes")
add_test(NAME formats COMMAND test_formats)
set_tests_properties(formats PROPERTIES ENVIRONMENT "${SHANNARA_TEST_ENV}")

add_executable(test_state tests/test_state.cpp)
target_link_libraries(test_state shannara_engine)
add_test(NAME state COMMAND test_state)
set_tests_properties(state PROPERTIES ENVIRONMENT "${SHANNARA_TEST_ENV}")

add_executable(test_music tests/test_music.cpp)
target_link_libraries(test_music shannara_engine)
add_test(NAME music COMMAND test_music)
set_tests_properties(music PROPERTIES ENVIRONMENT "${SHANNARA_TEST_ENV}")

add_executable(test_qvideo tests/test_qvideo.cpp)
target_link_libraries(test_qvideo shannara_engine)
add_test(NAME qvideo COMMAND test_qvideo)
set_tests_properties(qvideo PROPERTIES ENVIRONMENT "${SHANNARA_TEST_ENV};SHANNARA_QDIR=${SHANNARA_ROOT}/game_out/q")

add_executable(test_screen tests/test_screen.cpp)
target_link_libraries(test_screen shannara_engine)
add_test(NAME screen COMMAND test_screen)
set_tests_properties(screen PROPERTIES ENVIRONMENT "${SHANNARA_TEST_ENV}")

add_executable(test_game tests/test_game.cpp)
target_link_libraries(test_game shannara_engine)
add_test(NAME game COMMAND test_game)

add_executable(test_region tests/test_region.cpp)
target_link_libraries(test_region shannara_engine)
add_test(NAME region COMMAND test_region)
if(EXISTS "${SHANNARA_ROOT}/game_out/region_vectors.txt")
	set_tests_properties(region PROPERTIES ENVIRONMENT "SHANNARA_REGION_VECTORS=${SHANNARA_ROOT}/game_out/region_vectors.txt;SHANNARA_REGIONSET_VECTORS=${SHANNARA_ROOT}/game_out/regionset_vectors.txt")
endif()

add_executable(matrix_diff tests/matrix_diff.cpp)
target_link_libraries(matrix_diff shannara_engine)
add_test(NAME matrix COMMAND matrix_diff)
set_tests_properties(matrix PROPERTIES ENVIRONMENT "${SHANNARA_TEST_ENV}")

# a scripted player of the engine: shannara_play GAMEDIR PICDIR SCRIPT (frames as .ppm)
if(SHANNARA_HAVE_HANDLERS)
add_executable(shannara_play frontend/play.cpp)
target_link_libraries(shannara_play shannara_engine)
add_executable(ui_regions_diff tests/ui_regions_diff.cpp)
target_link_libraries(ui_regions_diff shannara_engine)
add_executable(journal_diff tests/journal_diff.cpp)
target_link_libraries(journal_diff shannara_engine)
add_test(NAME journal COMMAND journal_diff)
if(EXISTS "${SHANNARA_ROOT}/game_out/ui/o49.txt")
	set_tests_properties(journal PROPERTIES ENVIRONMENT "${SHANNARA_TEST_ENV};SHANNARA_JOURNAL_DUMP=${SHANNARA_ROOT}/game_out/ui/o49.txt")
endif()
add_test(NAME ui_regions COMMAND ui_regions_diff)
set_tests_properties(ui_regions PROPERTIES ENVIRONMENT "${SHANNARA_TEST_ENV};SHANNARA_REGIONS=${SHANNARA_ROOT}/game_out/ui/start_regions.txt")
endif()
if(WIN32 AND SHANNARA_HAVE_HANDLERS)
add_executable(shannara_win_readable WIN32 frontend/win32_main.cpp)
target_link_libraries(shannara_win_readable shannara_engine gdi32 user32 winmm)
endif()
