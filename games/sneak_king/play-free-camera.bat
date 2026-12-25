@echo off
rem Starts the test build of Sneak King with the free camera (src\free_camera.cpp), from the disc files in assets.
rem LB + RB together (or F8) in a level starts and stops the camera. Its saves and settings are kept in out\play.
setlocal

rem --- Picture detail: change the numbers here ---
rem DETAIL: 1 = 1280x720 (the original), 2 = 2560x1440, 3 = 3840x2160 (4K). Lower it if the game does not run smoothly.
set "DETAIL=3"
rem FILTERING, sharpness of slanted surfaces: 1 = 1x, 2 = 2x, 3 = 4x, 4 = 8x, 5 = 16x.
set "FILTERING=5"

rem Keyboard and mouse always work in the free camera. The launcher's keyboard and mouse setting (hid.mnk_mode) is left
rem off, as it takes the first controller's place.

set "HERE=%~dp0"
if not exist "%HERE%out\play" mkdir "%HERE%out\play"
start "" "%HERE%out\build\bk-relwithdebinfo\sneak_king.exe" "--app.root=%HERE%out/play" "--title.game_root=%HERE%assets" "--bk.resolution_scale=%DETAIL%" "--gpu.anisotropic_override=%FILTERING%" %*
