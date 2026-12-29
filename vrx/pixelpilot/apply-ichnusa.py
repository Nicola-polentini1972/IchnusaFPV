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
 5. src/gstrtpreceiver.cpp: l'orologio delle registrazioni parte da zero, e non
    dall'accensione del VRX: altrimenti sul PC la durata del video è sbagliata.
 6. src/gstrtpreceiver.cpp: le richieste di immagine completa arrivano al drone
    (alink_drone), così una registrazione comincia subito e non dopo 2-10 s.
 7. src/gstrtpreceiver.cpp: conta i fotogrammi che entrano nella registrazione,
    per il tempo accanto a REC nell'OSD.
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
    if "ichnusa_audio_gain" in text:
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


def dvr_zero(text):
    if "ichnusa_dvr_from_zero" in text:
        return text
    func = "void GstRtpReceiver::dvr_add_record_bin() {\n"
    anchor = "    m_dvr_tee_video_pad = dvr_request_tee_pad(tee);\n"
    if text.count(func) != 1 or text.count(anchor) != 1:
        sys.exit("gstrtpreceiver.cpp: dvr_add_record_bin non trovata")
    text = text.replace(anchor, "    ichnusa_dvr_from_zero(m_gst_pipeline, bin);\n" + anchor)
    return text.replace(func,
        '// ICHNUSA: i tempi della registrazione partono da zero. Quelli della pipeline\n'
        '// contano da quando PixelPilot si è acceso e mp4mux li mette anche nella durata\n'
        '// totale: un video di 1 minuto diceva di durarne 42. Lo spostamento va dopo i\n'
        '// depayloader, che ricalcolano il segmento e ignorerebbero uno messo prima, ed è\n'
        '// uguale per video e audio, che così restano a tempo.\n'
        'static void ichnusa_dvr_from_zero(GstElement* pipeline, GstElement* bin) {\n'
        '    GstClock* clock = gst_element_get_clock(pipeline);\n'
        '    if (!clock) return;\n'
        '    const gint64 now = static_cast<gint64>(gst_clock_get_time(clock)) -\n'
        '                       static_cast<gint64>(gst_element_get_base_time(pipeline));\n'
        '    gst_object_unref(clock);\n'
        '    if (now <= 0) return;\n'
        '    for (const char* name : {"dvr_vdepay", "dvr_adepay"}) {\n'
        '        GstElement* e = gst_bin_get_by_name(GST_BIN(bin), name);\n'
        '        if (!e) continue;                 // senza microfono la traccia audio non c\'è\n'
        '        if (GstPad* pad = gst_element_get_static_pad(e, "src")) {\n'
        '            gst_pad_set_offset(pad, -now);\n'
        '            gst_object_unref(pad);\n'
        '        }\n'
        '        gst_object_unref(e);\n'
        '    }\n'
        '}\n\n' + func)


def idr_air(text):
    if "ichnusa_idr_to_air" in text:
        return text
    func = "    static void send_idr_token_to_ip(const char* ip, const char token3[4]) {\n"
    anchor = "        sockaddr_in dst{};\n        dst.sin_family = AF_INET;\n        dst.sin_port = htons(static_cast<uint16_t>(kIdrUdpPort));\n"
    if text.count(func) != 1 or text.count(anchor) != 1:
        sys.exit("gstrtpreceiver.cpp: send_idr_token_to_ip non trovata")
    text = text.replace(anchor, "        ichnusa_idr_to_air(ip, token3);\n\n" + anchor)
    return text.replace(func,
        '    // ICHNUSA: con wfb-ng il video arriva da 127.0.0.1, e lì sulla porta 11223 non\n'
        '    // ascolta nessuno: la richiesta si perdeva e il drone mandava un\'immagine\n'
        '    // completa solo ogni 10 s. Si manda anche ad alink_drone, come fa alink_gs:\n'
        '    // 4 byte di lunghezza e poi il testo. Il codice deve cambiare ogni volta.\n'
        '    static void ichnusa_idr_to_air(const char* ip, const char token3[4]) {\n'
        '        if (strcmp(ip, "127.0.0.1") != 0 || !getenv("ICHNUSA_UI")) return;\n'
        '        sockaddr_in air{};\n'
        '        air.sin_family = AF_INET;\n'
        '        air.sin_port = htons(9999);\n'
        '        inet_pton(AF_INET, "10.5.0.10", &air.sin_addr);   // come in /etc/alink_gs.conf\n'
        '        char msg[64];\n'
        '        const int n = snprintf(msg + 4, sizeof(msg) - 4, "special:request_keyframe:%si", token3);\n'
        '        const uint32_t len = htonl(static_cast<uint32_t>(n));\n'
        '        memcpy(msg, &len, 4);\n'
        '        if (sendto(g_idr_sock, msg, static_cast<size_t>(n) + 4, 0,\n'
        '                   reinterpret_cast<sockaddr*>(&air), sizeof(air)) < 0)\n'
        '            spdlog::warn("[IDR] richiesta al drone non riuscita: {}", strerror(errno));\n'
        '    }\n\n' + func)


def dvr_frames(text):
    if "ichnusa_dvr_frames" in text:
        return text
    func = "void GstRtpReceiver::dvr_add_record_bin() {\n"
    anchor = "    m_dvr_tee_video_pad = dvr_request_tee_pad(tee);\n"
    if text.count(func) != 1 or text.count(anchor) != 1:
        sys.exit("gstrtpreceiver.cpp: dvr_add_record_bin non trovata")
    text = text.replace(anchor, "    ichnusa_dvr_count(bin);\n" + anchor)
    return text.replace(func,
        '// ICHNUSA: fotogrammi entrati nella registrazione, per il tempo accanto a REC\n'
        '// (ichnusa_pp.c). Quelli prima della prima immagine completa non contano:\n'
        '// splitmuxsink li scarta.\n'
        'extern "C" { unsigned ichnusa_dvr_frames = 0; }\n\n'
        'static GstPadProbeReturn ichnusa_dvr_count_cb(GstPad*, GstPadProbeInfo* info, gpointer started) {\n'
        '    GstBuffer* buf = GST_PAD_PROBE_INFO_BUFFER(info);\n'
        '    bool* on = static_cast<bool*>(started);\n'
        '    if (buf && !GST_BUFFER_FLAG_IS_SET(buf, GST_BUFFER_FLAG_DELTA_UNIT)) *on = true;\n'
        '    if (*on) __atomic_add_fetch(&ichnusa_dvr_frames, 1u, __ATOMIC_RELAXED);\n'
        '    return GST_PAD_PROBE_OK;\n'
        '}\n\n'
        'static void ichnusa_dvr_count(GstElement* bin) {\n'
        '    GstElement* sms = gst_bin_get_by_name(GST_BIN(bin), "dvr_sms");\n'
        '    if (!sms) return;\n'
        '    if (GstPad* pad = gst_element_get_static_pad(sms, "video")) {\n'
        '        gst_pad_add_probe(pad, GST_PAD_PROBE_TYPE_BUFFER, ichnusa_dvr_count_cb, new bool(false),\n'
        '                          [](gpointer p) { delete static_cast<bool*>(p); });\n'
        '        gst_object_unref(pad);\n'
        '    } else {\n'
        '        spdlog::warn("[DVR] ingresso video non trovato: il tempo di REC resta fermo");\n'
        '    }\n'
        '    gst_object_unref(sms);\n'
        '}\n\n' + func)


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
    patch(root / "src" / "gstrtpreceiver.cpp", dvr_zero)
    patch(root / "src" / "gstrtpreceiver.cpp", idr_air)
    patch(root / "src" / "gstrtpreceiver.cpp", dvr_frames)
    patch(root / "lv_conf.h", lv_conf)


if __name__ == "__main__":
    main()
