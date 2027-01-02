cmake_minimum_required(VERSION 3.10)
project(HobokenEngine CXX)

# C++11 at most (ScummVM's limit), no exceptions, no RTTI - same rules as xanth/src.
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MINGW)
	set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static")      # not whatever libstdc++ is first on the PATH
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
	add_compile_options(-Wall -Wextra -pedantic -fno-exceptions -fno-rtti)
endif()

include_directories(${CMAKE_CURRENT_SOURCE_DIR})

# common/ + legend/: code shared by Legend engines (copied from xanth/src)
add_library(legend STATIC
	common/files.cpp
	legend/dcl.cpp
	legend/pic.cpp
	legend/rgn.cpp
	legend/messages.cpp
	legend/font.cpp
	legend/surface.cpp
	legend/draw.cpp
	legend/textwindow.cpp
)

# hoboken/: Superhero League of Hoboken
file(GLOB HOBOKEN_LOGIC CONFIGURE_DEPENDS hoboken/logic/*.cpp)
add_library(hoboken_engine STATIC
	hoboken/gamestate.cpp
	hoboken/objects.cpp
	hoboken/turn.cpp
	hoboken/game.cpp
	hoboken/conversation.cpp
	hoboken/scene.cpp
	hoboken/screen.cpp
	hoboken/interface.cpp
	hoboken/text.cpp
	hoboken/describe.cpp
	${HOBOKEN_LOGIC}
)
target_link_libraries(hoboken_engine legend)

add_executable(hoboken_model tools/model.cpp)
target_link_libraries(hoboken_model hoboken_engine)

add_executable(hoboken_gfx tools/gfx.cpp)
target_link_libraries(hoboken_gfx legend)

add_executable(hoboken_turn tools/turn.cpp)
target_link_libraries(hoboken_turn hoboken_engine)

add_executable(hoboken_logic tools/logic.cpp)
target_link_libraries(hoboken_logic hoboken_engine)

add_executable(hoboken_screen tools/screen.cpp)
target_link_libraries(hoboken_screen hoboken_engine)

# plays from a script of clicks and writes screenshots (for trying the interface without a window)
add_executable(hoboken_play tools/play.cpp)
target_link_libraries(hoboken_play hoboken_engine)

if(WIN32)
	add_executable(hoboken frontend/win32main.cpp)
	target_link_libraries(hoboken hoboken_engine gdi32 user32)
endif()
