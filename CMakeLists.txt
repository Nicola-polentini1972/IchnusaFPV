cmake_minimum_required(VERSION 3.16)
# Numero di versione dell'interfaccia: si cambia solo qui
# (MAGGIORE.MINORE.CORREZIONE; 0.x = ancora in sviluppo)
project(ichnusa_ui VERSION 1.6.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# --- LVGL (scaricata da GitHub al primo configure) ---------------------------
include(FetchContent)
# lv_conf.h viene trovato tramite include path (LV_CONF_INCLUDE_SIMPLE):
# non si usa LV_CONF_PATH perché il percorso del progetto contiene spazi.
set(LV_CONF_BUILD_DISABLE_EXAMPLES ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_DEMOS ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_THORVG_INTERNAL ON CACHE BOOL "" FORCE)
FetchContent_Declare(lvgl
    GIT_REPOSITORY https://github.com/lvgl/lvgl.git
    GIT_TAG        v9.2.2
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(lvgl)
target_include_directories(lvgl PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# --- SDL2 (solo per il simulatore su PC) ------------------------------------
find_package(SDL2 REQUIRED)
target_link_libraries(lvgl PUBLIC SDL2::SDL2)
target_compile_definitions(lvgl PUBLIC ICHNUSA_SIM)

# --- Interfaccia: codice uguale su PC e VRX --------------------------------
add_library(ichnusa_ui STATIC
    src/ui/ui.c
    src/ui/osd.c
    src/ui/menu.c
    src/ui/settings_store.c
    src/ui/models.c
    src/ui/link_power.c
    src/ui/air_settings.c
    src/ui/osd_log.c
    src/ui/rec_control.c
    src/ui/lang.c
    src/ui/lastpos.c
    src/ui/media.c
    src/ui/player.c
    src/data/fake_source.c
    src/data/fc_modes.c)
target_include_directories(ichnusa_ui PUBLIC src)
target_link_libraries(ichnusa_ui PUBLIC lvgl)
find_package(Threads REQUIRED)
target_link_libraries(ichnusa_ui PUBLIC Threads::Threads)   # media.c: richieste all'unita' aria in sottofondo
target_compile_options(ichnusa_ui PRIVATE -Wall -Wextra)
target_compile_definitions(ichnusa_ui PRIVATE ICHNUSA_VERSION="${PROJECT_VERSION}")
if(NOT WIN32)
    target_link_libraries(ichnusa_ui PUBLIC m)
endif()
# Logo nel menu: src/ui/logo_img.c si genera con  python tools/logo2c.py logo.png
# (se manca, il menu funziona lo stesso, senza logo)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/logo_img.c)
    target_sources(ichnusa_ui PRIVATE src/ui/logo_img.c)
    target_compile_definitions(ichnusa_ui PRIVATE ICHNUSA_HAS_LOGO)
endif()

# --- OSD per la post produzione ---------------------------------------------
# ridisegna l'OSD di una registrazione come video trasparente (serve ffmpeg)
add_executable(ichnusa-osd-render tools/osd_render.c)
target_link_libraries(ichnusa-osd-render PRIVATE ichnusa_ui)
if(MINGW)
    # librerie di MinGW dentro l'exe: sul PC di chi lo installa le DLL non ci sono
    target_link_options(ichnusa-osd-render PRIVATE -static)
endif()

# --- Video dimostrativo ------------------------------------------------------
# una scena alla volta: la usa tools/crea-demo.py (serve ffmpeg)
add_executable(ichnusa-demo EXCLUDE_FROM_ALL tools/demo_video.c)
target_link_libraries(ichnusa-demo PRIVATE ichnusa_ui)
target_compile_options(ichnusa-demo PRIVATE -Wall -Wextra -O3 -ffast-math -march=native)

# --- Simulatore -------------------------------------------------------------
add_executable(ichnusa-sim sim/main.c)
target_link_libraries(ichnusa-sim PRIVATE ichnusa_ui)
# Niente SDL2main: sim/main.c usa SDL_MAIN_HANDLED e un main() normale.
if(WIN32)
    if(MINGW)
        target_link_options(ichnusa-sim PRIVATE -static)
    endif()
    # copia SDL2.dll accanto all'eseguibile, così parte anche fuori da MSYS2
    add_custom_command(TARGET ichnusa-sim POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:SDL2::SDL2> $<TARGET_FILE_DIR:ichnusa-sim>)
endif()
