cmake_minimum_required(VERSION 3.10)
project(ShannaraEngine CXX)

# C++11 at most (ScummVM's limit), no exceptions, no RTTI - same rules as xanth/src.
set(CMAKE_CXX_STANDARD 11)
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
)

# shannara/: the game (object model, logic, interface) - filled in milestone by milestone, see docs/milestones.md
enable_testing()
