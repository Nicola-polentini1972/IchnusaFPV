#!/usr/bin/env python3
"""
Video dimostrativo di Ichnusa FPV, girato con l'interfaccia vera e un volo finto.

    python tools/crea-demo.py [--lang it|en] [--solo SCENA,...] [--muto]

Prima: cmake --build build --target ichnusa-demo. Servono ffmpeg e Pillow.
Risultato: prove/ichnusa-demo-<lingua>.mp4 (1920x1080, 30 fps). Le frasi del
parlato stanno in tools/demo_voce.py; --muto fa il video senza voce.
"""
import argparse, os, shutil, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

sys.dont_write_bytecode = True
import demo_voce

ROOT = Path(__file__).resolve().parent.parent
EXE = ROOT / "build" / ("ichnusa-demo.exe" if os.name == "nt" else "ichnusa-demo")
UI = (160, 24, 1600, 900)              # dove sta l'interfaccia nel fotogramma
BG, RED, GREY = (11, 15, 20), (227, 19, 27), (150, 162, 174)

def K(text):
    """"E700 D500" = INVIO dopo 700 ms, poi GIU dopo altri 500 -> "700:E,1200:D" """
    t, out = 0, []
    for w in text.split():
        t += int(w[1:])
        out.append("%d:%s" % (t, w[0]))
    return ",".join(out)


# nome, durata ms, opzioni, tasti, didascalie [(da ms, titolo, sotto)] in italiano e inglese
SCENES = [
    ("avvio", 7000, ["--splash", "--ground", "--bars"], "",
     {"it": [(0, "Ichnusa FPV", "Menu e OSD in italiano e inglese, per il VRX")],
      "en": [(0, "Ichnusa FPV", "Menu and OSD in Italian and English, for the VRX")]}),
    ("osd", 15000, ["--bars", "--flight", "17", "--modes", "0:ACRO,5000:HORIZON,9500:ANGLE"], "",
     {"it": [(0, "OSD a barre", "Due barre sottili: il centro dell'immagine resta libero"),
             (4800, "Tutto il volo sullo schermo", "In alto: segnale delle due antenne, tempo, modo di volo, bitrate e canale"),
             (9600, "La freccia indica casa", "In basso: batteria, distanza da casa, quota, velocità e satelliti")],
      "en": [(0, "Bar-style OSD", "Two thin bars: the centre of the picture stays clear"),
             (4800, "The whole flight on screen", "Top: signal of both antennas, time, flight mode, bitrate and channel"),
             (9600, "The arrow points home", "Bottom: battery, distance from home, altitude, speed and satellites")]}),
    ("stile", 22500, ["--bars", "--flight", "36", "--modes", "0:ANGLE"],
     K("E700 D700 E500 E600 R1900 R2600 D900 R700 R900 R900 R900 R900 D900 R700 R900 R900 R900 D900 R700 R700 L700 L600 B900 B300 B300"),
     {"it": [(0, "OSD su misura", "Si cambia dal menu e si vede subito"),
             (4000, "OSD su misura", "Stile: a barre oppure a riquadri"),
             (7600, "OSD su misura", "Trasparenza dello sfondo"),
             (12700, "OSD su misura", "Sei colori per il testo"),
             (17000, "OSD su misura", "Scala dal 50 al 150 %")],
      "en": [(0, "Your own OSD", "Change it from the menu and see it at once"),
             (4000, "Your own OSD", "Style: bars or panels"),
             (7600, "Your own OSD", "Background transparency"),
             (12700, "Your own OSD", "Six text colours"),
             (17000, "Your own OSD", "Scale from 50 to 150 %")]}),
    ("elementi", 14500, ["--flight", "24", "--modes", "0:ANGLE"],
     K("E600 D500 E400 E400 D400 D250 D250 D250 E600 R900 D500 R600 L900 U500 L600 B700 D500 E600 D500 D300 D300 R900 R1000 L900"),
     {"it": [(0, "Riquadri come vuoi tu", "Ogni elemento si può nascondere"),
             (8900, "Riquadri come vuoi tu", "E spostare in 8 punti del bordo")],
      "en": [(0, "Panels the way you like", "Every element can be hidden"),
             (8900, "Panels the way you like", "And moved to 8 positions along the edge")]}),
    ("canale", 14500, ["--no-air", "--bars", "--zoom", "1000:14100:165"],
     "900:E,1700:E,2500:D,3100:E,3900:D,4500:E,5500:E,10300:D,11100:D,12100:E",
     {"it": [(0, "Cerca canale", "Prima di accendere il drone, misura quanto sono occupati i canali"),
             (8300, "Cerca canale", "Più la percentuale è bassa, più il canale è libero")],
      "en": [(0, "Find channel", "Before powering the drone, it measures how busy the channels are"),
             (8300, "Find channel", "The lower the percentage, the freer the channel")]}),
    ("camera", 12500, ["--ground", "--bars", "--zoom", "900:12100:160"],
     K("E700 E700 E700 R1600 D800 R700 R700 D900 R800 R800 D800 R800 R800"),
     {"it": [(0, "Camera dell'unità aria", "720p fino a 120 fps oppure 1080p fino a 90 fps"),
             (6900, "Camera dell'unità aria", "Stabilizzazione digitale, e immagine ruotata per la camera capovolta")],
      "en": [(0, "Air unit camera", "720p up to 120 fps or 1080p up to 90 fps"),
             (6900, "Air unit camera", "Digital stabilisation, and rotated image for an upside-down camera")]}),
    ("radio", 17500, ["--ground", "--bars", "--zoom", "900:17100:155"],
     K("E700 E600 D500 E600 D800 D400 R900 R700 L700 L500 D900 R900 R900 D1000 R900 D900 R600 R600 D800 R600 R600"),
     {"it": [(0, "Collegamento radio", "Potenza da 25 a 500 mW: sopra il limite europeo di 25 mW compare un !"),
             (6500, "Modalità PIT", "Da disarmato trasmette al minimo, per non disturbare gli altri piloti"),
             (10000, "Link adattivo", "Bitrate e velocità radio seguono il segnale. Oppure li scegli tu")],
      "en": [(0, "Radio link", "Power from 25 to 500 mW: above the 25 mW European limit a ! appears"),
             (6500, "PIT mode", "When disarmed it transmits at minimum power, so other pilots are not disturbed"),
             (10000, "Adaptive link", "Bitrate and radio speed follow the signal. Or you choose them")]}),
    ("debole", 8500, ["--bars", "--flight", "58", "--modes", "0:ANGLE", "--weak", "1200:8000", "--shift", "-560:430"], "",
     {"it": [(0, "Segnale debole", "Bitrate e MCS scendono da soli per tenere il video, e l'avviso lampeggia")],
      "en": [(0, "Weak signal", "Bitrate and MCS go down by themselves to keep the video, the warning flashes")]}),
    ("allarmi", 20000, ["--bars", "--flight", "24", "--modes", "0:ANGLE", "--high", "9000:14000", "--lowbat", "14000"],
     K("E600 D500 E500 D500 E600 R1000 R500 R500 D800 D400 L800 L500 L500 B900 B300 B300"),
     {"it": [(0, "Allarmi regolabili", "Tensione per cella, segnale e altezza massima li decidi tu"),
             (9000, "Altezza massima", "Oltre il limite scelto l'avviso lampeggia al centro"),
             (14600, "Batteria bassa", "Il valore in rosso e l'avviso ti dicono di rientrare")],
      "en": [(0, "Adjustable alarms", "You set the voltage per cell, the signal and the maximum altitude"),
             (9000, "Maximum altitude", "Above the limit you chose, the warning flashes in the centre"),
             (14600, "Low battery", "The red value and the warning tell you to come back")]}),
    ("registra", 17000, ["--bars", "--flight", "40", "--modes", "0:ANGLE"],
     K("E700 D500 D300 E600 R1200 R900 R900 D900 R800 R800 D800 R600 R600 D800 R700 R700 R700 B1200 B400"),
     {"it": [(0, "Registrazione", "Sulla microSD dell'unità aria, sul VRX oppure su tutti e due"),
             (6500, "Registrazione", "Parte da sola all'armo. Bitrate fino a 40 Mbps e file divisi"),
             (14300, "Registrazione", "REC acceso: si avvia e si ferma anche con il tasto")],
      "en": [(0, "Recording", "On the air unit microSD, on the VRX or on both"),
             (6500, "Recording", "It starts by itself on arming. Up to 40 Mbps and split files"),
             (14300, "Recording", "REC on: you can also start and stop it with the button")]}),
    ("audio", 12500, ["--ground", "--bars", "--zoom", "900:12100:160"],
     K("E700 E600 D500 D300 E600 R1000 D600 R500 R400 B1000 B600 D600 E600 D500 D300 R700 R700 D700 R700"),
     {"it": [(0, "Audio", "Microfono dell'unità aria nelle registrazioni, con volume"),
             (6100, "Uscita HDMI", "Audio acceso o spento, immagine a 1080p o 720p")],
      "en": [(0, "Audio", "Air unit microphone in the recordings, with volume"),
             (6100, "HDMI output", "Audio on or off, picture at 1080p or 720p")]}),
    ("video", 27000, ["--ground", "--bars", "--zoom", "900:7100:160", "--zoom", "13700:26600:160"],
     "700:E,1300:D,1650:D,2000:D,2600:E,3700:E,5700:E,7200:E,10300:R,13500:B,14900:D,15900:E,17400:E,19600:B,20500:D,21300:E,23300:D,24300:D",
     {"it": [(0, "Gestione multimedia", "I video del VRX e dell'unità aria, dal menu"),
             (7200, "Player negli occhiali", "Rivedi i video del VRX: pausa e avanti o indietro di 10 secondi"),
             (13800, "Gestione multimedia", "Cancelli un video, con la conferma, oppure tutti insieme"),
             (19400, "Gestione multimedia", "Anche quelli sulla microSD dell'unità aria, senza smontarla")],
      "en": [(0, "Media manager", "The VRX and air unit videos, from the menu"),
             (7200, "Player in the goggles", "Watch the VRX videos again: pause, 10 seconds back or forward"),
             (13800, "Media manager", "Delete one video, with confirmation, or all of them"),
             (19400, "Media manager", "Even those on the air unit microSD, without removing it")]}),
    ("modelli", 17500, ["--ground", "--bars", "--zoom", "900:17100:155"],
     K("E700 U500 U300 E600 E800 D900 D500 E900 U1000 E700 L600 L250 L250 D600 R700 B900 B700 D800 R900 R2800"),
     {"it": [(0, "Un modello per ogni drone", "Fino a 8, ognuno con le sue impostazioni e il suo nome"),
             (11900, "Italiano e inglese", "Menu e OSD cambiano lingua all'istante")],
      "en": [(0, "One model for each drone", "Up to 8, each with its own settings and name"),
             (11900, "English and Italian", "Menu and OSD change language at once")]}),
    ("persa", 21000, ["--bars", "--flight", "68", "--modes", "0:ANGLE", "--lost", "2500", "--shift", "-430:300", "--zoom", "7000:20700:140"],
     "6500:E,7200:D,7550:D,7900:D,8250:D,8900:E,14500:U,14900:U,15600:E",
     {"it": [(0, "Segnale perso?", "L'ultima posizione ricevuta è già salvata"),
             (8900, "Ultima posizione", "Distanza, direzione e codice da scrivere in Google Maps"),
             (15600, "Ultima posizione", "Oppure inquadri il QR con il telefono")],
      "en": [(0, "Signal lost?", "The last position received is already saved"),
             (8900, "Last position", "Distance, direction and a code to type in Google Maps"),
             (15600, "Last position", "Or point your phone at the QR code")]}),
]
EXTRA = {"it": ("E inoltre", ["Abbinamento dal menu: una chiave radio nuova, solo tua",
                              "Il video anche su un telefono Android, con il cavo USB",
                              "OSD trasparente per il montaggio: DaVinci Resolve, Premiere, Final Cut",
                              "Installer dell'unità aria per Windows e Linux",
                              "Temperatura dell'unità aria sempre sotto controllo",
                              "Telemetria da INAV, Betaflight e ArduCopter"]),
         "en": ("And also", ["Pairing from the menu: a new radio key, only yours",
                             "The video on an Android phone too, with a USB cable",
                             "Transparent OSD for editing: DaVinci Resolve, Premiere, Final Cut",
                             "Air unit installer for Windows and Linux",
                             "Air unit temperature always in sight",
                             "Telemetry from INAV, Betaflight and ArduCopter"])}
END = {"it": ("OSD, menu e ultima posizione per il tuo VRX", "Girato nel simulatore: i dati di volo sono finti"),
       "en": ("OSD, menu and last position for your VRX", "Recorded in the simulator: the flight data is made up")}
EXTRA_S, END_S = 10, 5
NOTE = {"it": "Girato nel simulatore", "en": "Recorded in the simulator"}
KEYS = {"it": [("L", "◄"), ("U", "▲"), ("D", "▼"), ("R", "►"), ("E", "INVIO"), ("B", "REC")],
        "en": [("L", "◄"), ("U", "▲"), ("D", "▼"), ("R", "►"), ("E", "ENTER"), ("B", "REC")]}


def font(size, bold=False):
    for f in (["segoeuib.ttf", "DejaVuSans-Bold.ttf"] if bold else ["segoeui.ttf", "DejaVuSans.ttf"]):
        try:
            return ImageFont.truetype(f, size)
        except OSError:
            pass
    sys.exit("manca un carattere (Segoe UI o DejaVu)")


def logo(size):
    return Image.open(ROOT / "logo.png").convert("RGBA").crop(LOGO_BOX).resize((size, size), Image.LANCZOS)


def find_logo_box():
    """il cerchio del logo dentro logo.png: lo trova dai pixel rossi"""
    im = Image.open(ROOT / "logo.png").convert("RGB")
    r, g, b = im.split()
    mask = Image.eval(r, lambda v: 255 if v > 170 else 0)
    for c in (g, b):
        mask = Image.composite(mask, Image.new("L", im.size, 0), Image.eval(c, lambda v: 255 if v < 90 else 0))
    return mask.getbbox()


def round_logo(size):
    im = logo(size)
    m = Image.new("L", (size * 4, size * 4), 0)
    ImageDraw.Draw(m).ellipse((4, 4, size * 4 - 5, size * 4 - 5), fill=255)
    out = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    out.paste(im, (0, 0), m.resize((size, size), Image.LANCZOS))
    return out


def band(title, sub, lang, with_keys):
    """fotogramma intero senza interfaccia: fondo, logo, didascalia, tasti spenti"""
    im = Image.new("RGB", (1920, 1080), BG)
    d = ImageDraw.Draw(im)
    x, y, w, h = UI
    d.rectangle((x - 2, y - 2, x + w + 1, y + h + 1), outline=(40, 50, 60), width=2)
    lg = round_logo(108)
    im.paste(lg, (x, 946), lg)
    tx = x + 134
    d.text((tx, 942), title, font=font(46, True), fill="white")
    limit = (1330 if with_keys else 1760) - tx
    size = 30
    while d.textlength(sub, font=font(size)) > limit:
        size -= 1
    d.text((tx, 1004), sub, font=font(size), fill=(200, 208, 216))
    if with_keys:
        for k, _ in KEYS[lang]:
            draw_key(d, k, lang, False)
    d.text((1760, 1030), NOTE[lang], font=font(20), fill=GREY, anchor="ra")
    return im


def key_box(k, lang):
    x = 1352
    for name, label in KEYS[lang]:
        w = 48 if len(label) == 1 else 84
        if name == k:
            return x, 956, x + w, 1008, label
        x += w + 8


def draw_key(d, k, lang, on):
    x0, y0, x1, y1, label = key_box(k, lang)
    d.rounded_rectangle((x0, y0, x1, y1), 9, fill=RED if on else (24, 31, 39), outline=(255, 120, 124) if on else (62, 74, 86), width=2)
    c = "white" if on else GREY
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    if len(label) == 1:                            # frecce disegnate: uguali con ogni carattere
        s = 10
        p = {"L": [(-s, 0), (s * .7, -s), (s * .7, s)], "R": [(s, 0), (-s * .7, -s), (-s * .7, s)],
             "U": [(0, -s), (-s, s * .7), (s, s * .7)], "D": [(0, s), (-s, -s * .7), (s, -s * .7)]}[k]
        d.polygon([(cx + a, cy + b) for a, b in p], fill=c)
    else:
        d.text((cx, cy), label, font=font(21, True), fill=c, anchor="mm")


def run(cmd, **kw):
    r = subprocess.run(cmd, capture_output=True, text=True, **kw)
    if r.returncode:
        sys.exit("errore: %s\n%s" % (cmd[0], (r.stderr or r.stdout)[-1500:]))
    return r.stdout


def scene(s, lang, tmp, env):
    name, ms, opts, keys, caps = s
    raw, out = tmp / (name + ".raw.mp4"), tmp / (name + ".mp4")
    info = run([str(EXE), "--out", str(raw), "--ms", str(ms), "--lang", lang, *opts, *(["--keys", keys] if keys else [])],
               env=env, cwd=tmp)
    ev = [(int(a), b) for a, b in (k.split(":") for k in keys.split(","))] if keys else []
    inputs, graph = ["-i", str(raw)], []
    x, y, w, h = UI
    graph.append("[0:v]scale=%d:%d:flags=lanczos[ui]" % (w, h))
    n, last = 1, None
    for i, (t0, title, sub) in enumerate(caps[lang]):
        p = tmp / ("%s-%d.png" % (name, i))
        band(title, sub, lang, bool(ev)).save(p)
        inputs += ["-loop", "1", "-framerate", "30", "-i", str(p)]
        if last is None:
            last = "[%d:v]" % n
        else:
            graph.append("%s[%d:v]overlay=enable='gte(t,%.3f)'[c%d]" % (last, n, t0 / 1000, n))
            last = "[c%d]" % n
        n += 1
    graph.append("%s[ui]overlay=%d:%d:shortest=1[u]" % (last, x, y))
    last = "[u]"
    for k in sorted({b for _, b in ev}):
        x0, y0, x1, y1, _ = key_box(k, lang)
        im = Image.new("RGB", (1920, 1080), BG)
        draw_key(ImageDraw.Draw(im), k, lang, True)
        p = tmp / ("%s-key%s.png" % (name, k))
        im.crop((x0, y0, x1 + 1, y1 + 1)).save(p)
        inputs += ["-loop", "1", "-framerate", "30", "-i", str(p)]
        on = "+".join("between(t,%.3f,%.3f)" % (a / 1000 - .05, a / 1000 + .28) for a, b in ev if b == k)
        graph.append("%s[%d:v]overlay=%d:%d:enable='%s':shortest=1[k%d]" % (last, n, x0, y0, on, n))
        last = "[k%d]" % n
        n += 1
    graph.append("%sfade=t=in:d=0.25,fade=t=out:st=%.3f:d=0.25,format=yuv420p[v]" % (last, ms / 1000 - 0.25))
    run(["ffmpeg", "-y", "-loglevel", "error", *inputs, "-filter_complex", ";".join(graph), "-map", "[v]",
         "-t", "%.3f" % (ms / 1000), "-r", "30", *X264, str(out)])
    return out, info.strip().splitlines()[-1]


X264 = ["-c:v", "libx264", "-preset", "medium", "-crf", "21", "-pix_fmt", "yuv420p", "-video_track_timescale", "30000"]


def card(name, sec, im, tmp):
    im.save(tmp / (name + ".png"))
    out = tmp / (name + ".mp4")
    run(["ffmpeg", "-y", "-loglevel", "error", "-loop", "1", "-framerate", "30", "-i", str(tmp / (name + ".png")), "-t", str(sec),
         "-vf", "fade=t=in:d=0.4,fade=t=out:st=%.2f:d=0.4,format=yuv420p" % (sec - 0.4), *X264, str(out)])
    return out


def last_cards(lang, tmp):
    im = Image.new("RGB", (1920, 1080), BG)
    d = ImageDraw.Draw(im)
    title, rows = EXTRA[lang]
    lg = round_logo(170)
    im.paste(lg, (200, 110), lg)
    d.text((420, 195), title, font=font(72, True), fill="white", anchor="lm")
    for i, r in enumerate(rows):
        y = 380 + i * 100
        d.ellipse((232, y - 9, 250, y + 9), fill=RED)
        d.text((290, y), r, font=font(42), fill=(222, 228, 235), anchor="lm")
    extra = card("extra", EXTRA_S, im, tmp)

    im = Image.new("RGB", (1920, 1080), BG)
    d = ImageDraw.Draw(im)
    lg = round_logo(430)
    im.paste(lg, (745, 160), lg)
    d.text((960, 680), "ICHNUSA FPV", font=font(84, True), fill="white", anchor="mm")
    d.text((960, 785), END[lang][0], font=font(42), fill=(215, 222, 230), anchor="mm")
    d.text((960, 960), END[lang][1], font=font(27), fill=GREY, anchor="mm")
    return [extra, card("fine", END_S, im, tmp)]


def fake_videos(tmp):
    """elenchi della GESTIONE MULTIMEDIA: file vuoti "sparsi", non occupano il disco"""
    now = time.time()
    for folder, files in (("vrx", [("ichnusa_2026-12-20_15-42-10", 412), ("ichnusa_2026-12-20_15-20-31", 655),
                                   ("ichnusa_2026-12-13_11-05-47", 388), ("ichnusa_2026-12-06_16-31-02", 590)]),
                          ("aria", [("00003", 980), ("00002", 1010), ("00001", 744)])):
        (tmp / folder).mkdir(exist_ok=True)
        for i, (n, mb) in enumerate(files):
            p = tmp / folder / (n + ".mp4")
            p.write_bytes(b"")
            if os.name == "nt":
                subprocess.run(["fsutil", "sparse", "setflag", str(p)], capture_output=True)
            os.truncate(p, mb * 1024 * 1024)
            t = time.mktime(time.strptime(n[8:], "%Y-%m-%d_%H-%M-%S")) if folder == "vrx" else now - 86400 * (5 + 7 * i)
            os.utime(p, (t, t))
    return dict(os.environ, ICHNUSA_DVR_DIR=str(tmp / "vrx"), ICHNUSA_AIR_DIR=str(tmp / "aria"))


LOGO_BOX = find_logo_box()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--lang", choices=("it", "en"), default="it")
    ap.add_argument("--solo", help="solo queste scene, separate da virgola (prova)")
    ap.add_argument("--muto", action="store_true", help="senza parlato")
    ap.add_argument("--tmp", help="cartella di lavoro da tenere")
    a = ap.parse_args()
    if not EXE.exists():
        sys.exit("manca %s: cmake --build build --target ichnusa-demo" % EXE)
    if not shutil.which("ffmpeg"):
        sys.exit("ffmpeg non trovato")
    todo = [s for s in SCENES if not a.solo or s[0] in a.solo.split(",")]
    with tempfile.TemporaryDirectory() as auto:
        tmp = Path(a.tmp or auto).resolve()
        tmp.mkdir(parents=True, exist_ok=True)
        order = [s[0] for s in todo] + ([] if a.solo else ["extra", "fine"])
        ms = dict({s[0]: s[1] for s in todo}, extra=EXTRA_S * 1000, fine=END_S * 1000)
        if not a.muto:                             # prima la voce: se una frase non ci sta, si ferma subito
            clips = {k: v for k, v in demo_voce.synth(a.lang, tmp).items() if k in order}
            bad = demo_voce.check(clips, ms)
            if bad:
                sys.exit("\n".join(bad))
            demo_voce.track(clips, order, ms, tmp / "voce.wav")
        env = fake_videos(tmp)
        with ThreadPoolExecutor(min(10, max(1, (os.cpu_count() or 2) - 4))) as ex:
            done = list(ex.map(lambda s: scene(s, a.lang, tmp, env), todo))
        for _, info in done:
            print(info)
        parts = [p for p, _ in done] + ([] if a.solo else last_cards(a.lang, tmp))
        (tmp / "elenco.txt").write_text("".join("file '%s'\n" % p.as_posix() for p in parts), encoding="utf-8")
        out = ROOT / "prove" / ("ichnusa-demo-%s%s.mp4" % (a.lang, "-prova" if a.solo else ""))
        out.parent.mkdir(exist_ok=True)
        run(["ffmpeg", "-y", "-loglevel", "error", "-f", "concat", "-safe", "0", "-i", str(tmp / "elenco.txt"),
             *([] if a.muto else ["-i", str(tmp / "voce.wav"), "-map", "0:v", "-map", "1:a", "-af",
                                  "highpass=f=70,loudnorm=I=-16:TP=-1.5:LRA=7,aresample=48000", "-c:a", "aac", "-b:a", "160k"]),
             "-c:v", "copy", "-movflags", "+faststart", str(out)])
        print("fatto: %s (%.1f MB)" % (out, out.stat().st_size / 1e6))


if __name__ == "__main__":
    main()
