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
 8. src/main.cpp: quando il video cambia misura non chiude due volte le memorie
    delle immagini (video a quadrettoni e a scatti fino al riavvio del VRX).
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


def dvr_cut(text):
    if "ichnusa_dvr_cut" in text:
        return text
    func = "void GstRtpReceiver::dvr_add_record_bin() {\n"
    base = "    const bool h265 = (m_video_codec == VideoCodec::H265);\n    // Only mux an audio track"
    count = "    ichnusa_dvr_count(bin);\n"
    done = "    m_dvr_rec_bin = bin;\n    m_dvr_active.store(true, std::memory_order_relaxed);\n"
    tick = ("    const bool active = (m_dvr_rec_bin != nullptr);\n"
            "    if (want && !active) {\n"
            "        dvr_add_record_bin();\n"
            "    } else if (!want && active) {\n")
    for a in (func, base, count, done, tick):
        if text.count(a) != 1:
            sys.exit("gstrtpreceiver.cpp: registrazione non riconosciuta (cambio di formato)")
    text = text.replace(count, count + "    ichnusa_dvr_watch(bin);\n")
    text = text.replace(done, done + "    ichnusa_dvr_started(base);\n")
    where = "void GstRtpReceiver::dvr_tick() {\n"
    if text.count(where) != 1:
        sys.exit("gstrtpreceiver.cpp: dvr_tick non trovata")
    text = text.replace(where,
        '// ICHNUSA: se cambia la misura del video (FORMATO, RISOLUZIONE, FPS) la\n'
        '// registrazione si chiude e ne comincia una nuova. splitmuxsink aprirebbe da solo\n'
        '// un file _part2, ma con i tempi che continuano dal primo (15 s di video che\n'
        '// dicevano di durarne 39) e senza il suo file OSD. Dal cambio in poi al file\n'
        '// vecchio non arriva più niente; dvr_tick lo chiude e riparte.\n'
        '// La divisione a 4 GB resta a splitmuxsink: chiudere e riaprire fermerebbe per un\n'
        '// attimo il video dal vivo, e quella può capitare in volo.\n'
        'static std::atomic<bool> ichnusa_dvr_cut{false};\n'
        'static bool ichnusa_dvr_after_cut = false;       // solo nel thread di dvr_tick\n'
        '// per ichnusa_pp.c: quante volte è ricominciata, e il nome del file nuovo\n'
        'extern "C" { unsigned ichnusa_dvr_restarts = 0; char ichnusa_dvr_base[512] = ""; }\n\n' + where)
    text = text.replace(tick,
        "    const bool active = (m_dvr_rec_bin != nullptr);\n"
        "    const bool cut = ichnusa_dvr_cut.exchange(false);   // ICHNUSA: cambiata la misura del video\n"
        "    if (!want) ichnusa_dvr_after_cut = false;\n"
        "    if (want && !active) {\n"
        "        dvr_add_record_bin();\n"
        "    } else if (active && (!want || cut)) {              // dopo cut ricomincia al giro dopo\n"
        "        ichnusa_dvr_after_cut = want;\n")
    return text.replace(func,
        'struct IchnusaDvrSize { int w = 0, h = 0, fn = 0, fd = 0; bool data = false, cut = false; };\n\n'
        'static GstPadProbeReturn ichnusa_dvr_watch_cb(GstPad*, GstPadProbeInfo* info, gpointer p) {\n'
        '    auto* s = static_cast<IchnusaDvrSize*>(p);\n'
        '    if (GST_PAD_PROBE_INFO_TYPE(info) & GST_PAD_PROBE_TYPE_BUFFER) {\n'
        '        s->data = true;\n'
        '        return s->cut ? GST_PAD_PROBE_DROP : GST_PAD_PROBE_OK;\n'
        '    }\n'
        '    GstEvent* ev = GST_PAD_PROBE_INFO_EVENT(info);\n'
        '    if (!ev || GST_EVENT_TYPE(ev) != GST_EVENT_CAPS) return GST_PAD_PROBE_OK;\n'
        '    if (s->cut) return GST_PAD_PROBE_DROP;\n'
        '    GstCaps* caps = nullptr;\n'
        '    gst_event_parse_caps(ev, &caps);\n'
        '    const GstStructure* st = caps ? gst_caps_get_structure(caps, 0) : nullptr;\n'
        '    IchnusaDvrSize n;\n'
        '    if (!st || !gst_structure_get_int(st, "width", &n.w) || !gst_structure_get_int(st, "height", &n.h))\n'
        '        return GST_PAD_PROBE_OK;\n'
        '    gst_structure_get_fraction(st, "framerate", &n.fn, &n.fd);\n'
        '    if (s->data && s->w && (n.w != s->w || n.h != s->h || n.fn != s->fn || n.fd != s->fd)) {\n'
        '        spdlog::info("[DVR] video da {}x{} a {}x{}: registrazione nuova", s->w, s->h, n.w, n.h);\n'
        '        s->cut = true;\n'
        '        ichnusa_dvr_cut.store(true);\n'
        '        return GST_PAD_PROBE_DROP;\n'
        '    }\n'
        '    s->w = n.w; s->h = n.h; s->fn = n.fn; s->fd = n.fd;\n'
        '    return GST_PAD_PROBE_OK;\n'
        '}\n\n'
        'static void ichnusa_dvr_watch(GstElement* bin) {\n'
        '    GstElement* sms = gst_bin_get_by_name(GST_BIN(bin), "dvr_sms");\n'
        '    if (!sms) return;\n'
        '    if (GstPad* pad = gst_element_get_static_pad(sms, "video")) {\n'
        '        gst_pad_add_probe(pad, static_cast<GstPadProbeType>(GST_PAD_PROBE_TYPE_BUFFER |\n'
        '                                                            GST_PAD_PROBE_TYPE_EVENT_DOWNSTREAM),\n'
        '                          ichnusa_dvr_watch_cb, new IchnusaDvrSize,\n'
        '                          [](gpointer p) { delete static_cast<IchnusaDvrSize*>(p); });\n'
        '        gst_object_unref(pad);\n'
        '    }\n'
        '    gst_object_unref(sms);\n'
        '}\n\n'
        'static void ichnusa_dvr_started(const std::string& base) {\n'
        '    if (!ichnusa_dvr_after_cut) return;\n'
        '    ichnusa_dvr_after_cut = false;\n'
        '    snprintf(ichnusa_dvr_base, sizeof(ichnusa_dvr_base), "%s", base.c_str());\n'
        '    __atomic_add_fetch(&ichnusa_dvr_restarts, 1u, __ATOMIC_RELEASE);\n'
        '}\n\n' + func)


def dvr_parts(text):
    if "ichnusa_dvr_part_cb" in text:
        return text
    func = "void GstRtpReceiver::dvr_add_record_bin() {\n"
    anchor = '        g_signal_connect(sms, "format-location", G_CALLBACK(&GstRtpReceiver::dvr_format_location), nullptr);\n'
    if text.count(func) != 1:
        sys.exit("gstrtpreceiver.cpp: dvr_add_record_bin non trovata")
    # la riga c'è due volte: solo quella di questa funzione, non della ricodifica
    head, body = text.split(func)
    body, tail = body.split("\n}\n", 1)
    if body.count(anchor) != 1:
        sys.exit("gstrtpreceiver.cpp: format-location non trovato")
    body = body.replace(anchor, anchor +
        '        g_signal_connect(sms, "format-location-full", G_CALLBACK(ichnusa_dvr_part_cb), nullptr);\n')
    text = head + func + body + "\n}\n" + tail
    return text.replace(func,
        '// ICHNUSA: le registrazioni lunghe si dividono a 4 GB senza fermarsi, ma i tempi\n'
        '// dei file _partN continuavano da quello prima. splitmuxsink chiede il nome subito\n'
        '// prima di mandare al file nuovo il suo primo fotogramma: è il momento di spostare\n'
        '// a zero gli ingressi del muxer, tutti dello stesso tempo. Il primo file non si\n'
        '// tocca: il suo zero è l\'inizio della registrazione, come nel file OSD.\n'
        'static gchar* ichnusa_dvr_part_cb(GstElement* sms, guint id, GstSample* first, gpointer) {\n'
        '    GstBuffer* buf = first ? gst_sample_get_buffer(first) : nullptr;\n'
        '    GstSegment* seg = first ? gst_sample_get_segment(first) : nullptr;\n'
        '    if (id == 0 || !buf || !seg) return nullptr;      // nullptr: il nome lo dà format-location\n'
        '    const GstClockTime t = gst_segment_to_running_time(seg, GST_FORMAT_TIME, GST_BUFFER_DTS_OR_PTS(buf));\n'
        '    GstElement* mux = nullptr;\n'
        '    g_object_get(sms, "muxer", &mux, nullptr);\n'
        '    if (mux && GST_CLOCK_TIME_IS_VALID(t)) {\n'
        '        GST_OBJECT_LOCK(mux);\n'
        '        GList* pads = g_list_copy_deep(mux->sinkpads, reinterpret_cast<GCopyFunc>(gst_object_ref), nullptr);\n'
        '        GST_OBJECT_UNLOCK(mux);\n'
        '        for (GList* l = pads; l; l = l->next)         // sugli ingressi: splitmuxsink fa i conti a monte\n'
        '            gst_pad_set_offset(GST_PAD(l->data), -static_cast<gint64>(t));\n'
        '        g_list_free_full(pads, gst_object_unref);\n'
        '    }\n'
        '    if (mux) gst_object_unref(mux);\n'
        '    return nullptr;\n'
        '}\n\n' + func)


def dvr_last_part(text):
    if "ichnusa_dvr_more" in text:
        return text
    func = "static std::string dvr_wait_fragment_closed(GstBus* bus) {\n"
    anchor = ("            closed = true;\n"
              "            const gchar* loc = gst_structure_get_string(gst_message_get_structure(msg), \"location\");\n"
              "            if (loc) location = loc;\n")
    if text.count(func) != 1 or text.count(anchor) != 1:
        sys.exit("gstrtpreceiver.cpp: dvr_wait_fragment_closed non riconosciuta")
    text = text.replace(anchor, anchor.replace("            closed = true;\n", "") +
        "            closed = !ichnusa_dvr_more(bus, msg, location);\n")
    return text.replace(func,
        '// ICHNUSA: fermando la registrazione mentre il file arriva al limite dei 4 GB,\n'
        '// splitmuxsink chiude quel file e mette gli ultimi secondi in uno nuovo. Alla prima\n'
        '// chiusura si smontava tutto e il pezzo nuovo restava illeggibile. Vicino al limite\n'
        '// si guarda se ne apre un altro, e si aspetta anche la sua chiusura.\n'
        'static bool ichnusa_dvr_more(GstBus* bus, GstMessage* closed, const std::string& path) {\n'
        '    guint64 max = 0;\n'
        '    g_object_get(GST_MESSAGE_SRC(closed), "max-size-bytes", &max, nullptr);\n'
        '    const int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);\n'
        '    const off_t size = fd >= 0 ? lseek(fd, 0, SEEK_END) : 0;\n'
        '    if (fd >= 0) close(fd);\n'
        '    if (!max || static_cast<guint64>(size) + 64000000 < max) return false;   // 64 MB: più di 10 s di video\n'
        '    const gint64 until = g_get_monotonic_time() + G_TIME_SPAN_SECOND / 2;\n'
        '    while (g_get_monotonic_time() < until) {\n'
        '        GstMessage* m = gst_bus_timed_pop_filtered(bus, 50 * GST_MSECOND, GST_MESSAGE_ELEMENT);\n'
        '        const bool opened = m && gst_message_has_name(m, "splitmuxsink-fragment-opened");\n'
        '        if (m) gst_message_unref(m);\n'
        '        if (opened) return true;\n'
        '    }\n'
        '    return false;\n'
        '}\n\n' + func)


def frame_fds(text):
    """Al cambio di misura del video init_buffer butta le memorie delle immagini e
    ne crea di nuove. prime_fd è il descrittore di MPP, che lo chiude da solo: se
    lo chiudiamo anche noi e il decodificatore sta ancora usando quella memoria,
    MPP chiude più tardi lo stesso numero, ormai passato a una memoria nuova.
    Da lì in poi ogni immagine che ci finisce si rompe: quadrettoni e scatti
    fino al riavvio ("dma_buf_get fd N failed" nel dmesg)."""
    if "ichnusa: prime_fd" in text:
        return text
    old = ("\t\t\tif (mpi.frame_to_drm[i].prime_fd >= 0) {\n"
           "\t\t\t\tclose(mpi.frame_to_drm[i].prime_fd);\n"
           "\t\t\t\tmpi.frame_to_drm[i].prime_fd = -1;\n"
           "\t\t\t}\n")
    if text.count(old) != 1:
        sys.exit("main.cpp: chiusura delle memorie video non trovata")
    return text.replace(old, "\t\t\t// ichnusa: prime_fd è di MPP, lo chiude lui con la memoria\n"
                             "\t\t\tmpi.frame_to_drm[i].prime_fd = -1;\n")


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
    patch(root / "src" / "gstrtpreceiver.cpp", dvr_cut)
    patch(root / "src" / "gstrtpreceiver.cpp", dvr_parts)
    patch(root / "src" / "gstrtpreceiver.cpp", dvr_last_part)
    patch(root / "src" / "main.cpp", frame_fds)
    patch(root / "lv_conf.h", lv_conf)


if __name__ == "__main__":
    main()
