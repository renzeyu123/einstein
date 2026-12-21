cmake_minimum_required(VERSION 3.20)
project(einstein LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(-Wall -Wextra)

# 生成 compile_commands.json，供 VS Code 的 C/C++ 插件读取头文件路径
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 公共库：core + ai + game（不依赖 raylib）
add_library(einstein_core STATIC
  src/core/board.cpp
  src/core/moves.cpp
  src/core/rules.cpp
  src/ai/ai.cpp
  src/ai/search.cpp
  src/ai/transposition.cpp
  src/ai/endgame.cpp
  src/game/save.cpp
  src/game/slots.cpp
  src/game/setup.cpp
)
target_include_directories(einstein_core PUBLIC src)
option(EINSTEIN_POLICY_ORDER "Experimental learned move ordering" OFF)
if(EINSTEIN_POLICY_ORDER)
  target_compile_definitions(einstein_core PRIVATE EINSTEIN_POLICY_ORDER)
endif()

find_package(Threads REQUIRED)
add_library(einstein_game STATIC src/game/paradox.cpp src/game/ai_worker.cpp src/game/game_controller.cpp)
target_link_libraries(einstein_game PUBLIC einstein_core Threads::Threads)

# 桌面版复用 raylib 静态库内的 GLFW 回调。也可通过 CMAKE_PREFIX_PATH 指定安装目录。
option(EINSTEIN_DESKTOP "Build the desktop game and window tests" ON)
if(EINSTEIN_DESKTOP)
  find_program(BREW_EXECUTABLE brew)
  if(BREW_EXECUTABLE)
    execute_process(COMMAND "${BREW_EXECUTABLE}" --prefix raylib
                    OUTPUT_VARIABLE RAYLIB_PREFIX OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
  endif()
  find_path(RAYLIB_INCLUDE_DIR raylib.h HINTS "${RAYLIB_PREFIX}/include" REQUIRED)
  find_library(RAYLIB_STATIC_LIBRARY NAMES libraylib.a HINTS "${RAYLIB_PREFIX}/lib" REQUIRED)
  add_library(einstein_ui STATIC
    src/ui/board_view.cpp
    src/ui/study.cpp
    src/ui/paradox_view.cpp
    src/ui/figurine.cpp
    src/ui/board_scene.cpp
    src/ui/board_art.cpp
    src/ui/menu.cpp
    src/ui/intro.cpp
    src/ui/background_music.cpp
    src/ui/preferences.cpp
    src/ui/transition.cpp
    src/ui/poster.cpp
    src/ui/button.cpp
    src/ui/mouse.cpp
    src/ui/resources.cpp
    src/ui/new_game.cpp
    src/ui/game_menu.cpp
  )
  target_include_directories(einstein_ui SYSTEM PUBLIC "${RAYLIB_INCLUDE_DIR}")
  target_link_libraries(einstein_ui PUBLIC einstein_game "${RAYLIB_STATIC_LIBRARY}")
  if(APPLE)
    target_link_libraries(einstein_ui PUBLIC "-framework OpenGL" "-framework Cocoa"
      "-framework IOKit" "-framework CoreVideo" "-framework QuartzCore" "-framework Metal")
  else()
    find_package(OpenGL REQUIRED)
    target_link_libraries(einstein_ui PUBLIC OpenGL::GL ${CMAKE_DL_LIBS})
    if(WIN32)
      # raylib 的 rcore 用到 timeBeginPeriod/timeEndPeriod（winmm）。
      target_link_libraries(einstein_ui PUBLIC winmm gdi32 user32 shell32)
    endif()
  endif()
  add_executable(einstein src/main.cpp src/ui/app.cpp)
  target_link_libraries(einstein PRIVATE einstein_ui)
  if(WIN32)
    # 双击不弹控制台窗口
    set_target_properties(einstein PROPERTIES WIN32_EXECUTABLE TRUE)
  endif()
  set(FONT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts")
  add_custom_target(einstein_fonts
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:einstein>/assets/fonts"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${FONT_DIR}/UI-Body.ttf"
            "${FONT_DIR}/../fonts_candidates/numbers/barlow_condensed_black.ttf"
            "${FONT_DIR}/../fonts_candidates/numbers/license_barlow.txt"
            "${FONT_DIR}/../fonts_candidates/english/anton_regular.ttf"
            "${FONT_DIR}/../fonts_candidates/english/license_anton.txt"
            "${FONT_DIR}/NotoSansSC-Black.ttf" "${FONT_DIR}/OFL.txt"
            "$<TARGET_FILE_DIR:einstein>/assets/fonts"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/intro.wav"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/art/characters/professor.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/art/characters/palm.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/art/typography/menu_type.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/art/typography/ui_type.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/art/typography/paradox_type.png"
            "${FONT_DIR}/../fonts_candidates/english/license_bangers.txt"
            "${FONT_DIR}/../fonts_candidates/chinese/license_zcoolqingkehuangyou.txt"
            "${FONT_DIR}/../fonts_candidates/chinese/license_lxgwmarkergothic.txt"
            "$<TARGET_FILE_DIR:einstein>/assets"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:einstein>/assets/sfx"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/ui/hover_01.ogg"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/ui/confirm_01.ogg"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/transitions/whoosh_fast_01.ogg"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/dice/dice_roll_01.ogg"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/board/piece_select_01.ogg"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/board/piece_place_01.ogg"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/board/capture_enemy_01.ogg"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/victory/victory_01.ogg"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/defeat/defeat_01.ogg"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/LICENSE_kenney_cc0.txt"
            "$<TARGET_FILE_DIR:einstein>/assets/sfx"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:einstein>/assets/bgm"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/bgm/funk_game_loop.ogg"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/bgm/funky_chunk.ogg"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/bgm/loopster.ogg"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/bgm/newton.wav"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/bgm/pauli.wav"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/bgm/singularity.wav"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/bgm/maxwell.wav"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/bgm/laplace.wav"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/audio/LICENSES.md"
            "$<TARGET_FILE_DIR:einstein>/assets/bgm"
    VERBATIM)
  add_dependencies(einstein einstein_fonts)
endif()

add_executable(einstein_bot src/proto/json.cpp src/proto/bot_main.cpp)
target_link_libraries(einstein_bot PRIVATE einstein_core)

# 测试
enable_testing()
add_executable(einstein_test tests/test_main.cpp)
target_link_libraries(einstein_test PRIVATE einstein_core)
add_test(NAME einstein_test COMMAND einstein_test)

add_executable(slot_checks tests/slot_checks.cpp)
target_link_libraries(slot_checks PRIVATE einstein_core)
add_test(NAME slot_checks COMMAND slot_checks)

add_executable(paradox_checks tests/paradox_checks.cpp)
target_link_libraries(paradox_checks PRIVATE einstein_game)
add_test(NAME paradox_checks COMMAND paradox_checks)

add_executable(game_checks tests/game_checks.cpp)
target_link_libraries(game_checks PRIVATE einstein_game)
add_test(NAME game_checks COMMAND game_checks)
if(EINSTEIN_DESKTOP)
  add_executable(ui_checks tests/ui_checks.cpp)
  target_link_libraries(ui_checks PRIVATE einstein_ui)
  add_dependencies(ui_checks einstein_fonts)
  add_test(NAME ui_checks COMMAND ui_checks)
  set_tests_properties(ui_checks PROPERTIES LABELS "desktop")
endif()
