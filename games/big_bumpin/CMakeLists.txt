# Big Bumpin': the disc's game, recompiled by the ReXGlue SDK v0.12. The collection launcher (../../src) installs the
# player's disc and starts this program.

cmake_minimum_required(VERSION 3.25)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/../../VERSION" BK_VERSION)
string(STRIP "${BK_VERSION}" BK_VERSION)
project(big_bumpin VERSION ${BK_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(rexglue 0.12.0 REQUIRED CONFIG)
rexglue_project(big_bumpin OUTPUT_DIR generated/default)

include(../shared/shared.cmake)
bk_game(big_bumpin
  TAG "BB"
  TITLE "Big Bumpin'"
  TITLE_ID "4D538801"
  SOURCES
    src/game.cpp
    src/hooks_input.cpp
    src/hooks_frame.cpp
    src/projection_fix.cpp
    src/teardown_fix.cpp
    src/warmup.cpp
)
