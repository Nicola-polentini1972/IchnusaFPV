"""
Il parlato del video dimostrativo (tools/crea-demo.py).

VOICE: scena -> lingua -> [(da ms, frase)]. Le sigle sono scritte come si
pronunciano. Le voci sono quelle di Windows (System.Speech): niente Internet.
"""
import array, os, subprocess, sys, wave

RATE = 22050
VOICES = {"it": "Microsoft Elsa Desktop", "en": "Microsoft Zira Desktop"}
SPEED = {"it": 1, "en": 1}                       # -10 ... 10

VOICE = {
    "avvio": {"it": [(500, "Icnusa effe pi vu: menu e o-esse-di in italiano e in inglese, per il tuo ricevitore video.")],
              "en": [(500, "Ick-noosa F P V: menu and O S D, in Italian and English, for your video receiver.")]},
    "osd": {"it": [(300, "L'o-esse-di a barre lascia libero il centro dell'immagine."),
                   (5000, "In alto vedi segnale, tempo di volo, bitreit e canale."),
                   (9700, "In basso batteria, quota, velocità, e la freccia verso casa.")],
            "en": [(300, "The bar style O S D keeps the centre of the picture clear."),
                   (5000, "At the top: signal, flight time, bitrate and channel."),
                   (9700, "At the bottom: battery, altitude, speed, and the arrow home.")]},
    "stile": {"it": [(400, "Ogni dettaglio si cambia dal menu."),
                     (4100, "Scegli lo stile: a barre o a riquadri."),
                     (7800, "Regoli la trasparenza dello sfondo,"),
                     (12800, "scegli tra sei colori,"),
                     (17100, "e cambi la grandezza di tutte le scritte.")],
              "en": [(400, "You can change every detail from the menu."),
                     (4100, "Choose the style: bars, or panels."),
                     (7800, "Set the background transparency,"),
                     (12800, "pick one of six colours,"),
                     (17100, "and change the size of all the text.")]},
    "elementi": {"it": [(400, "Con i riquadri puoi nascondere quello che non ti serve,"),
                        (9000, "e spostare ogni elemento dove preferisci.")],
                 "en": [(400, "With the panels, you can hide what you don't need,"),
                        (9000, "and move every element where you prefer.")]},
    "canale": {"it": [(400, "Prima di accendere il drone, cerca il canale più libero. In circa tre secondi li misura tutti e cinque."),
                      (8500, "Più la percentuale è bassa, meglio è. Scegli quello consigliato, ed è fatta.")],
               "en": [(400, "Before you power the drone, find the clearest channel. In about three seconds, it measures all five."),
                      (8500, "The lower the percentage, the better. Pick the suggested one, and you are done.")]},
    "camera": {"it": [(400, "Dal menu comandi anche la camera: risoluzione, e fotogrammi al secondo."),
                      (7000, "Formato sedici noni o quattro terzi, e immagine ruotata se la monti capovolta.")],
               "en": [(400, "The menu controls the camera too: resolution, and frames per second."),
                      (7000, "Sixteen by nine or four by three, and a rotated image if you mount it upside down.")]},
    "radio": {"it": [(300, "La potenza va da venticinque a cinquecento milliuàtt. Sopra il limite europeo, il menu ti avvisa."),
                     (6900, "In modalità pit trasmetti al minimo."),
                     (10100, "Con il link adattivo, bitreit e velocità radio seguono il segnale. Oppure li scegli tu.")],
              "en": [(300, "Power goes from twenty five to five hundred milliwatts. Above the European limit, the menu warns you."),
                     (6900, "In pit mode you transmit at minimum power."),
                     (10100, "With the adaptive link, bitrate and radio speed follow the signal. Or you choose them yourself.")]},
    "debole": {"it": [(700, "Se il segnale si indebolisce, il video si adatta da solo, e un avviso lampeggia al centro.")],
               "en": [(700, "If the signal gets weak, the video adapts by itself, and a warning flashes in the centre.")]},
    "allarmi": {"it": [(400, "Gli allarmi li regoli tu: batteria, segnale, e altezza massima."),
                       (9300, "Se voli troppo in alto, te lo dice."),
                       (15200, "E quando la batteria è scarica, è ora di rientrare.")],
                "en": [(400, "You set the alarms: battery, signal, and maximum altitude."),
                       (9300, "If you fly too high, it tells you."),
                       (15200, "And when the battery is low, it is time to come back.")]},
    "registra": {"it": [(400, "Registri sulla scheda dell'unità aria, sul ricevitore, o su tutti e due."),
                        (6600, "La registrazione parte da sola quando armi. Scegli qualità, e durata dei file."),
                        (14300, "Oppure usi il tasto rec.")],
                 "en": [(400, "Record on the air unit card, on the receiver, or on both."),
                        (6600, "Recording starts by itself when you arm. You choose the quality, and the length of the files."),
                        (14300, "Or use the rec button.")]},
    "audio": {"it": [(400, "Nelle registrazioni c'è anche l'audio, dal microfono dell'unità aria."),
                     (6200, "E scegli la risoluzione dell'uscita acca-di-emme-i.")],
              "en": [(400, "Recordings can have sound too, from the air unit microphone."),
                     (6200, "And you choose the resolution of the H D M I output.")]},
    "video": {"it": [(400, "La gestione multimedia raccoglie tutti i tuoi video, con data, ora e dimensione."),
                     (7400, "Li rivedi subito negli occhiali: pausa, e avanti o indietro di dieci secondi."),
                     (14000, "Quelli che non servono si cancellano, con una conferma."),
                     (19700, "E vedi anche i video sulla scheda dell'unità aria, senza toglierla dal drone.")],
              "en": [(400, "The media manager keeps all your videos together, with date, time and size."),
                     (7400, "Watch them right away in your goggles: pause, and jump ten seconds back or forward."),
                     (14000, "Delete the ones you don't need, with a confirmation."),
                     (19700, "And you can see the videos on the air unit card too, without taking it out of the drone.")]},
    "modelli": {"it": [(400, "Hai più droni? Salva fino a otto modelli, ognuno con il suo nome e le sue impostazioni."),
                       (12000, "E con un tasto, tutto passa dall'italiano all'inglese.")],
                "en": [(400, "More than one drone? Save up to eight models, each with its own name and settings."),
                       (12000, "And with one button, everything switches from English to Italian.")]},
    "persa": {"it": [(3000, "Segnale perso? L'ultima posizione ricevuta è già salvata."),
                     (9100, "Trovi la distanza, la direzione, e un codice da scrivere in Google Maps."),
                     (15700, "Oppure inquadri il codice cu-erre con il telefono.")],
              "en": [(3000, "Signal lost? The last position received is already saved."),
                     (9100, "You get the distance, the direction, and a code to type in Google Maps."),
                     (15700, "Or just point your phone at the Q R code.")]},
    "extra": {"it": [(500, "E non è tutto: abbinamento dal menu, video sul telefono, o-esse-di per il montaggio, e installazione guidata dell'unità aria.")],
              "en": [(500, "And there is more: pairing from the menu, video on your phone, O S D for editing, and guided installation of the air unit.")]},
    "fine": {"it": [(700, "Icnusa effe pi vu. Buon volo!")],
             "en": [(700, "Ick-noosa F P V. Have a good flight!")]},
}

PS = r"""
Add-Type -AssemblyName System.Speech
$s = New-Object System.Speech.Synthesis.SpeechSynthesizer
$s.SelectVoice($args[1]); $s.Rate = [int]$args[2]
$f = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(22050, 'Sixteen', 'Mono')
foreach ($l in [IO.File]::ReadAllLines($args[0], [Text.Encoding]::UTF8)) {
  $p, $t = $l.Split("`t"); $s.SetOutputToWaveFile($p, $f); $s.Speak($t)
}
$s.Dispose()
"""


def synth(lang, tmp):
    """crea i file .wav delle frasi; ritorna {scena: [(ms, campioni)]}"""
    if os.name != "nt":
        sys.exit("il parlato usa le voci di Windows: altrove usa --muto")
    jobs, lines = [], []
    for scene, langs in VOICE.items():
        for i, (ms, text) in enumerate(langs[lang]):
            p = tmp / ("voce-%s-%d.wav" % (scene, i))
            jobs.append((scene, ms, p))
            lines.append("%s\t%s" % (p, text))
    (tmp / "voce.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    (tmp / "voce.ps1").write_text(PS, encoding="utf-8")
    r = subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(tmp / "voce.ps1"),
                        str(tmp / "voce.txt"), VOICES[lang], str(SPEED[lang])], capture_output=True, text=True)
    if r.returncode or r.stderr.strip():
        sys.exit("voce non riuscita: " + r.stderr[-800:])
    out = {}
    for scene, ms, p in jobs:
        with wave.open(str(p), "rb") as w:
            a = array.array("h", w.readframes(w.getnframes()))
        while a and abs(a[-1]) < 60:                # silenzio in fondo
            a.pop()
        out.setdefault(scene, []).append((ms, a))
    return out


def check(clips, durations):
    """frasi che si accavallano o escono dalla scena"""
    bad = []
    for scene, items in clips.items():
        ends = [ms for ms, _ in items[1:]] + [durations[scene] - 200]
        for (ms, a), end in zip(items, ends):
            over = ms + len(a) * 1000 // RATE + 150 - end
            if over > 0:
                bad.append("%s a %d ms: troppo lunga di %d ms" % (scene, ms, over))
    return bad


def track(clips, order, durations, path):
    """una sola traccia lunga quanto il video"""
    total = array.array("h", bytes(2 * (sum(durations[s] for s in order) * RATE // 1000)))
    t0 = 0
    for s in order:
        for ms, a in clips.get(s, []):
            at = (t0 + ms) * RATE // 1000
            total[at:at + len(a)] = a[:len(total) - at]
        t0 += durations[s]
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(total.tobytes())
