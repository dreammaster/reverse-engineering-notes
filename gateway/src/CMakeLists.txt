cmake_minimum_required(VERSION 3.10)
project(Gateway CXX)

# Same rules as xanth/src: C++11 at most, no exceptions, no RTTI, platform code isolated.
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
	add_compile_options(-Wall -Wextra -pedantic -fno-exceptions -fno-rtti)
endif()

# The Legend file-format code (strings, pictures, regions, fonts ...) is shared with the Xanth engine.
set(LEGEND_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../xanth/src)
include_directories(${LEGEND_SRC} ${CMAKE_CURRENT_SOURCE_DIR})

add_library(legend STATIC
	${LEGEND_SRC}/common/files.cpp
	${LEGEND_SRC}/legend/messages.cpp
)

# early/: shared code of the Early engine generation (Gateway, Gateway II, later Spellcasting / Timequest / Eric); header-only for now
add_library(gateway_engine STATIC
	gateway/savegame.cpp
	early/vocab.cpp
)

add_executable(gw_strings tools/gw_strings.cpp)
target_link_libraries(gw_strings legend)

add_executable(gw_savedump tools/gw_savedump.cpp)
target_link_libraries(gw_savedump gateway_engine legend)

add_executable(gw_vocab tools/gw_vocab.cpp)
target_link_libraries(gw_vocab gateway_engine legend)
