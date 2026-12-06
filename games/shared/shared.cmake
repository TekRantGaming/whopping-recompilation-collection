# The parts the three games share (games/shared/src) and how each game's program is put together.
#
#   bk_game(<name> TAG <log tag> TITLE <window title> TITLE_ID <8 hex digits> SOURCES <the game's own sources>)
#
# <name> is the program and the ReXGlue app name (sneak_king, big_bumpin, pocketbike_racer): its settings file is <name>.toml and the
# collection launcher keeps it in games/<name>. The game's src/main.cpp and src/game.rc go on the executable.

set(BK_SHARED_DIR "${CMAKE_CURRENT_LIST_DIR}/src")

function(bk_game name)
  cmake_parse_arguments(G "" "TAG;TITLE;TITLE_ID" "SOURCES" ${ARGN})
  add_library(${name}_common OBJECT
    ${G_SOURCES}
    ${BK_SHARED_DIR}/settings.cpp
    ${BK_SHARED_DIR}/paths.cpp
    ${BK_SHARED_DIR}/launcher_link.cpp
    ${BK_SHARED_DIR}/shader_prepare.cpp
    ${BK_SHARED_DIR}/pad.cpp
    ${BK_SHARED_DIR}/frame_pacing.cpp
    ${BK_SHARED_DIR}/achievement_chime.cpp
    ${BK_SHARED_DIR}/achievements_export.cpp
    ${BK_SHARED_DIR}/game_window.cpp
    ${BK_SHARED_DIR}/frame_counter.cpp
  )
  rexglue_setup_host_library(${name}_common)
  target_include_directories(${name}_common PRIVATE ${BK_SHARED_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/src)
  # SDL3 is the SDK's own (SDL3.dll / libSDL3.so ship with it): the chime's sound on Linux, hiding the warm-up's
  # window (shader_prepare.cpp).
  if(TARGET SDL3::SDL3-shared)
    target_link_libraries(${name}_common PRIVATE SDL3::SDL3-shared)
  elseif(TARGET SDL3::SDL3)
    target_link_libraries(${name}_common PRIVATE SDL3::SDL3)
  else()
    message(FATAL_ERROR "The SDK's SDL3 target is missing")
  endif()
  if(WIN32)
    target_link_libraries(${name}_common PRIVATE comctl32)  # the warm-up's window subclass (shader_prepare.cpp)
  endif()
  set(_defs
    BK_GAME_ID="${name}"
    BK_TAG="${G_TAG}"
    BK_TITLE="${G_TITLE}"
    BK_TITLE_ID="${G_TITLE_ID}"
    BK_VERSION="${PROJECT_VERSION}"
    BK_LINUX_DATA_FOLDER="whopping_collection"
    BK_DEV_AIDS=$<CONFIG:RelWithDebInfo>)  # test aids (scripted controller, image dump) in test builds only
  target_compile_definitions(${name}_common PRIVATE ${_defs})

  if(WIN32)
    add_executable(${name} WIN32 src/main.cpp src/game.rc)
  else()
    add_executable(${name} src/main.cpp)
    # Libraries beside the program (the AppImage, the tarball, RecompLauncher's unpacked folder).
    set_target_properties(${name} PROPERTIES BUILD_RPATH "$ORIGIN;$ORIGIN/lib" INSTALL_RPATH "$ORIGIN;$ORIGIN/lib")
  endif()
  rexglue_setup_target(${name})
  target_link_libraries(${name} PRIVATE ${name}_common)
  target_include_directories(${name} PRIVATE ${BK_SHARED_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/src)
  target_compile_definitions(${name} PRIVATE ${_defs})
  if(WIN32)
    string(REPLACE "." "," _commas "${PROJECT_VERSION}")
    set_source_files_properties(src/game.rc PROPERTIES COMPILE_DEFINITIONS "BK_VERSION_COMMAS=${_commas},0;BK_VERSION=\"${PROJECT_VERSION}\"")
    # UTF-8 as the program's code page (src/<name>.manifest), and a linker map for decoding crash reports.
    target_link_options(${name} PRIVATE "LINKER:/MANIFEST:EMBED" "LINKER:/MANIFESTUAC:NO"
                        "LINKER:/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/src/${name}.manifest" "LINKER:/MAP")
  endif()
endfunction()
