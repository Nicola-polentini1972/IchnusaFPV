#!/usr/bin/env python3
"""
Applica a un checkout di PixelPilot_rk le modifiche per l'interfaccia Ichnusa.

    python3 apply-ichnusa.py /home/radxa/PixelPilot_rk

Modifiche (si possono riapplicare: se ci sono già, non fa niente):
 1. CMakeLists.txt: con -DICHNUSA_DIR=<progetto Ichnusa> compila dentro
    pixelpilot l'interfaccia (src/ui), wfb_source.c e vrx/pixelpilot/ichnusa_pp.c.
 2. src/osd_drm.cpp: se la variabile d'ambiente ICHNUSA_UI è impostata,
    avvia l'interfaccia Ichnusa al posto del menu di PixelPilot.
 3. lv_conf.h: abilita i font Montserrat 10..48 usati dalla scala OSD e il
    codice QR (pagina ULTIMA POSIZIONE).
 4. src/gstrtpreceiver.cpp: con la variabile d'ambiente ICHNUSA_AUDIO_GAIN
    (1 ... 10 volte) amplifica l'audio del microfono sull'HDMI, che arriva molto
    basso, con un limitatore perché motori e vento non lo facciano gracchiare.
Senza ICHNUSA_UI PixelPilot si comporta esattamente come prima.
"""
import re
import sys
from pathlib import Path

MARK = "ICHNUSA"


def patch(path, func):
    p = Path(path)
    text = p.read_text()
    new = func(text)
    if new != text:
        p.write_text(new)
        print("modificato:", path)
    else:
        print("già a posto:", path)


def cmake(text):
    if "ICHNUSA_DIR" in text:
        # blocco già presente: aggiunge solo i sorgenti nuovi (es. air_source.c)
        fc = "        ${ICHNUSA_DIR}/src/data/fc_source.c\n"
        air = "        ${ICHNUSA_DIR}/src/data/air_source.c\n"
        if air not in text and fc in text:
            text = text.replace(fc, fc + air)
        return text
    anchor = "add_executable(${PROJECT_NAME} ${SOURCE_FILES})"
    if text.count(anchor) != 1:
        sys.exit("CMakeLists.txt: punto di inserimento non trovato")
    block = anchor + """

  # --- Interfaccia Ichnusa (opzionale) ---
  if(ICHNUSA_DIR)
    file(GLOB ICHNUSA_UI_SRC ${ICHNUSA_DIR}/src/ui/*.c)
    target_sources(${PROJECT_NAME} PRIVATE ${ICHNUSA_UI_SRC}
        ${ICHNUSA_DIR}/src/data/wfb_source.c
        ${ICHNUSA_DIR}/src/data/fc_source.c
        ${ICHNUSA_DIR}/src/data/air_source.c
        ${ICHNUSA_DIR}/src/data/fc_modes.c
        ${ICHNUSA_DIR}/vrx/pixelpilot/ichnusa_pp.c)
    target_include_directories(${PROJECT_NAME} PRIVATE ${ICHNUSA_DIR}/src ${ICHNUSA_DIR}/vrx/pixelpilot)
    if(NOT ICHNUSA_VERSION)
      set(ICHNUSA_VERSION "0.0.0")
    endif()
    target_compile_definitions(${PROJECT_NAME} PRIVATE ICHNUSA_UI ICHNUSA_HAS_LOGO ICHNUSA_VERSION="${ICHNUSA_VERSION}")
    target_link_libraries(${PROJECT_NAME} msgpackc)
  endif()"""
    return text.replace(anchor, block)


def osd_drm(text):
    if MARK in text:
        return text
    text = text.replace('void setup_lvgl(osd_thread_params *p) {',
                        '#ifdef ICHNUSA_UI\n#include "ichnusa_pp.h"\n#endif\n\n'
                        'void setup_lvgl(osd_thread_params *p) {', 1)
    pat_menu = re.compile(r'if \(gsmenu_enabled\) \{\s*pp_menu_main\(\);\s*\}')
    if len(pat_menu.findall(text)) != 1:
        sys.exit("osd_drm.cpp: chiamata a pp_menu_main non trovata")
    text = pat_menu.sub(
        '#ifdef ICHNUSA_UI\n'
        '\tbool ichnusa_ui = getenv("ICHNUSA_UI") != NULL;\n'
        '\tif (ichnusa_ui) {\n'
        '\t\tconst char *conf = getenv("ICHNUSA_CONF");\n'
        '\t\tichnusa_pp_start(conf ? conf : "/etc/ichnusa/ichnusa.conf");\n'
        '\t} else\n'
        '#else\n'
        '\tconst bool ichnusa_ui = false;\n'
        '#endif\n'
        '\tif (gsmenu_enabled) {\n\t\tpp_menu_main();\n\t}', text)
    pat_kb = re.compile(r'if \(gsmenu_enabled\) \{(\s*)handle_keyboard_input\(\);')
    if len(pat_kb.findall(text)) != 1:
        sys.exit("osd_drm.cpp: lettura tastiera non trovata")
    text = pat_kb.sub(r'if (gsmenu_enabled && !ichnusa_ui) {\1handle_keyboard_input();', text)
    if '#include <cstdlib>' not in text:
        text = '#include <cstdlib>\n' + text
    return text


def audio_gain(text):
    if MARK in text:
        return text
    anchor = '            " ! volume name=audio_volume"\n'
    if text.count(anchor) != 1:
        sys.exit("gstrtpreceiver.cpp: volume dell'audio non trovato")
    # rglimiter lavora in virgola mobile: anche il guadagno, che così non satura
    text = text.replace(anchor, anchor + '            << ichnusa_audio_gain() <<\n')
    func = '    static std::string create_audio_branch('
    if text.count(func) != 1:
        sys.exit("gstrtpreceiver.cpp: create_audio_branch non trovata")
    text = text.replace(func,
        '    // ICHNUSA: guadagno (1 ... 10 volte) e limitatore per il microfono, che arriva basso\n'
        '    static std::string ichnusa_audio_gain(){\n'
        '        const char* env = getenv("ICHNUSA_AUDIO_GAIN");\n'
        '        const int gain = env ? atoi(env) : 1;\n'
        '        if (gain <= 1 || gain > 10) return "";\n'
        '        GstElementFactory* limiter = gst_element_factory_find("rglimiter");\n'
        '        if (!limiter) return "";          // senza limitatore meglio basso che distorto\n'
        '        gst_object_unref(limiter);\n'
        '        return " ! volume volume=" + std::to_string(gain) + " ! rglimiter ! audioconvert";\n'
        '    }\n' + func)
    if '#include <cstdlib>' not in text:
        text = '#include <cstdlib>\n' + text
    return text


def lv_conf(text):
    text = text.replace('#define LV_USE_QRCODE 0', '#define LV_USE_QRCODE 1')
    def on(m):
        size = int(m.group(1))
        return m.group(0) if not 10 <= size <= 48 else "#define LV_FONT_MONTSERRAT_%d 1" % size
    return re.sub(r'#define LV_FONT_MONTSERRAT_(\d+) 0', on, text)


def main():
    root = Path(sys.argv[1] if len(sys.argv) > 1 else ".")
    patch(root / "CMakeLists.txt", cmake)
    patch(root / "src" / "osd_drm.cpp", osd_drm)
    patch(root / "src" / "gstrtpreceiver.cpp", audio_gain)
    patch(root / "lv_conf.h", lv_conf)


if __name__ == "__main__":
    main()
