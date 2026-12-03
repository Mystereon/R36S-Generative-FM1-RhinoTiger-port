/* -------------------------------------------------------- midi (v19) --- */
/* USB MIDI clock out: the port sends MIDI clock (0xF8, 24 ppq) so
 * external gear can sync to the port's tempo, with 0xFA on transport
 * start and 0xFC on stop. The clock is driven by the engine's own
 * beat tick (r36s_beat_tick, 24 ticks per beat — exactly 24 ppq), so
 * it follows the global tempo (50..250 BPM) with nothing to tune,
 * and it costs one byte per tick.
 *
 * VERDICT (researched 2026-12-03, from the 4.4 BSP kernel config —
 * the same generation as KNULLI's 4.4.189 — and the m8c/KNULLI
 * findings): NOT feasible from the port alone on stock KNULLI.
 * The gadget framework is there (CONFIG_USB_CONFIGFS=y, the dwc2
 * UDC is dual-role), but the MIDI function is NOT built — neither
 * CONFIG_USB_CONFIGFS_F_MIDI nor the legacy g_midi — and there is
 * no USB-MIDI host support either (CONFIG_SND_USB_AUDIO is not
 * set). So on stock KNULLI there is no /dev/snd/midi* for the port
 * to write to, and no gadget the port could enable. What it would
 * take: a kernel rebuild with CONFIG_USB_CONFIGFS_F_MIDI=y (or
 * g_midi), plus a configfs gadget setup (a script, not the port —
 * the port must not take over the USB port itself), or a USB MIDI
 * interface plus a snd-usb-audio module build. This config is a
 * proxy (Batocera's rk3128 4.4.194 defconfig), not KNULLI's own
 * rk3326 config — so the port PROBES the real device at startup
 * and logs what it finds (see midi_probe), and the launcher greps
 * /proc/config.gz into launch.log. If a future KNULLI (or a custom
 * kernel) provides a MIDI device, the port uses it with no change.
 *
 * Output, in order: (1) an ALSA rawmidi device (/dev/snd/midi*),
 * if one exists — that is what a USB MIDI gadget exposes; (2) a
 * file, midi-clock.bin, in the port folder (raw clock bytes: 0xFA,
 * 0xF8 ticks, 0xFC) — the headless proof reads it back, and on the
 * device it is the record that the clock ran. The file is capped
 * at 1 MB (about 5 hours at 136 BPM); the clock keeps running
 * past the cap, it just stops recording. Nothing is faked: when
 * there is no MIDI device the log says so plainly. */
#include <dirent.h>

static int midi_fd = -1;              /* rawmidi fd, or -1 */
static FILE *midi_file;
static char midi_out_desc[64];
static uint32_t midi_ticks;
static uint32_t midi_last_tick;
static int midi_tick_seen;
static int midi_was_playing;
static uint32_t midi_bytes_written;
static int midi_file_full;
static uint8_t midi_buf[64];
static int midi_nbuf;

static void midi_flush(void)
{
    if (!midi_nbuf) return;
    if (midi_fd >= 0) {
        ssize_t w = write(midi_fd, midi_buf, (size_t)midi_nbuf);
        (void)w;
    } else if (midi_file) {
        if (fwrite(midi_buf, 1, (size_t)midi_nbuf, midi_file) == (size_t)midi_nbuf)
            midi_bytes_written += (uint32_t)midi_nbuf;
        if (midi_bytes_written >= 1024u * 1024u && !midi_file_full) {
            midi_file_full = 1;
            logmsg("midi: midi-clock.bin reached 1 MB — recording stops, the clock keeps running\n");
        }
        fflush(midi_file);
    }
    midi_nbuf = 0;
}
static void midi_send_byte(uint8_t b)
{
    if (midi_file_full && midi_fd < 0) return;
    midi_buf[midi_nbuf++] = b;
    if (midi_nbuf >= (int)sizeof midi_buf) midi_flush();
}
/* The startup probe: what MIDI can this device actually do? Every
 * line lands in the host log, so the next device log settles it. */
static void midi_probe(void)
{
    DIR *d = opendir("/dev/snd");
    int n_midi = 0;
    char first_midi[64] = "";
    if (d) {
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (!strncmp(e->d_name, "midi", 4)) {
                n_midi++;
                if (!first_midi[0]) snprintf(first_midi, sizeof first_midi, "/dev/snd/%s", e->d_name);
            }
        }
        closedir(d);
    }
    logmsg("midi: probe: /dev/snd/midi* : %d found%s%s\n", n_midi,
           first_midi[0] ? " (first " : "", first_midi[0] ? first_midi : "");
    logmsg("midi: probe: /dev/snd/seq : %s\n", access("/dev/snd/seq", F_OK) == 0 ? "present" : "absent");
    d = opendir("/sys/class/udc");
    if (d) {
        struct dirent *e;
        int n = 0;
        char names[128] = "";
        while ((e = readdir(d)) != NULL) {
            if (e->d_name[0] == '.') continue;
            n++;
            if ((int)strlen(names) + (int)strlen(e->d_name) + 2 < (int)sizeof names) {
                if (names[0]) strncat(names, ",", sizeof names - strlen(names) - 1);
                strncat(names, e->d_name, sizeof names - strlen(names) - 1);
            }
        }
        closedir(d);
        logmsg("midi: probe: /sys/class/udc : %d (%s)\n", n, names[0] ? names : "none");
    } else {
        logmsg("midi: probe: /sys/class/udc : absent (no UDC — gadget impossible)\n");
    }
    logmsg("midi: probe: /sys/kernel/config/usb_gadget : %s\n",
           access("/sys/kernel/config/usb_gadget", F_OK) == 0 ? "present" : "absent");
    logmsg("midi: probe: /proc/config.gz : %s (the launcher greps it for the MIDI options)\n",
           access("/proc/config.gz", F_OK) == 0 ? "present" : "absent");
    /* loaded modules: the ones that would make MIDI work. */
    {
        FILE *f = fopen("/proc/modules", "r");
        int have_usbmidi = 0, have_usbaudio = 0, have_gmidi = 0, have_fmidi = 0, have_composite = 0, have_dwc2 = 0;
        if (f) {
            char line[256];
            while (fgets(line, sizeof line, f)) {
                if (!strncmp(line, "snd_usbmidi_lib ", 16)) have_usbmidi = 1;
                else if (!strncmp(line, "snd_usb_audio ", 14)) have_usbaudio = 1;
                else if (!strncmp(line, "g_midi ", 7)) have_gmidi = 1;
                else if (!strncmp(line, "usb_f_midi ", 11)) have_fmidi = 1;
                else if (!strncmp(line, "libcomposite ", 13)) have_composite = 1;
                else if (!strncmp(line, "dwc2 ", 5)) have_dwc2 = 1;
            }
            fclose(f);
        }
        logmsg("midi: probe: modules: snd-usb-audio %s, snd-usbmidi-lib %s, g_midi %s, usb_f_midi %s, libcomposite %s, dwc2 %s\n",
               have_usbaudio ? "yes" : "no", have_usbmidi ? "yes" : "no",
               have_gmidi ? "yes" : "no", have_fmidi ? "yes" : "no",
               have_composite ? "yes" : "no", have_dwc2 ? "yes" : "no");
    }
    if (first_midi[0]) {
        midi_fd = open(first_midi, O_WRONLY | O_NONBLOCK);
        if (midi_fd >= 0) {
            snprintf(midi_out_desc, sizeof midi_out_desc, "rawmidi %s", first_midi);
            logmsg("midi: clock out on %s\n", midi_out_desc);
            return;
        }
        logmsg("midi: %s exists but would not open (%s) — falling back to the file\n", first_midi, strerror(errno));
    }
    midi_file = fopen("midi-clock.bin", "wb");
    if (midi_file) {
        snprintf(midi_out_desc, sizeof midi_out_desc, "file midi-clock.bin");
        logmsg("midi: no MIDI device on this system — clock recorded to midi-clock.bin (raw 0xFA/0xF8/0xFC bytes, 1 MB cap)\n");
    } else {
        snprintf(midi_out_desc, sizeof midi_out_desc, "nowhere (no device, file would not open)");
        logmsg("midi: WARNING: no MIDI device and midi-clock.bin would not open — clock bytes are dropped\n");
    }
}
/* Called after every rendered block, in both main loops. The beat
 * tick is 24 per beat, so one 0xF8 per tick advanced is exactly
 * 24 ppq at the current global tempo. */
static void midi_clock_poll(void)
{
    int playing = r36s_playing();
    if (playing && !midi_was_playing) {
        midi_send_byte(0xFA);
        logmsg("midi: transport START — clock running (%s)\n", midi_out_desc);
    }
    if (!playing && midi_was_playing) {
        midi_send_byte(0xFC);
        midi_flush();
        logmsg("midi: transport STOP — %u ticks sent\n", midi_ticks);
    }
    midi_was_playing = playing;
    if (!playing) return;
    uint32_t tick = r36s_beat_tick();
    if (!midi_tick_seen) {
        midi_last_tick = tick;
        midi_tick_seen = 1;
        return;
    }
    uint32_t adv = tick - midi_last_tick;
    if (adv > 96u) {   /* a jump (pause, seek): never burst-flood, just catch up */
        logmsg("midi: tick jump %u — catching up (capped at 96)\n", adv);
        adv = 96u;
    }
    while (adv-- > 0) {
        midi_send_byte(0xF8);
        midi_last_tick++;
        midi_ticks++;
        if (midi_ticks % 3600u == 0)
            logmsg("midi: %u ticks sent (%d BPM, %s)\n", midi_ticks, ps_bpm(), midi_out_desc);
    }
}
static void midi_clock_close(void)
{
    if (midi_was_playing) midi_send_byte(0xFC);
    midi_flush();
    if (midi_fd >= 0) { close(midi_fd); midi_fd = -1; }
    if (midi_file) { fclose(midi_file); midi_file = NULL; }
    logmsg("midi: clock off — %u ticks sent to %s\n", midi_ticks, midi_out_desc);
}
