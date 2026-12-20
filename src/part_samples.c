/* ------------------------------------------------ sample bank (v35) ---
 * The SD sample bank's loader (part_samples.h has the contract).
 * A host.c chunk like the other parts: it uses store_dir and
 * logmsg from the platform layer, and the voice backend
 * (part_macro.cpp) calls the C API from the other side.
 *
 * WAV reading is deliberately small: RIFF/WAVE, PCM (format 1)
 * or float (3), 8/16/24/32-bit, any channel count (mixed to mono)
 * and any sample rate (linear-resampled to 44.1 kHz at load).
 * Caps keep a hostile card from eating the device: at most 48
 * files, at most 300 s per file, at most 1200 s in total.
 */
#include "part_samples.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define SMP_MAX_FILES 48
#define SMP_MAX_FILE_S 300
#define SMP_MAX_TOTAL_S 1200
#define SMP_RATE 44100

typedef struct {
    char name[96];        /* "nasa/mission-control.wav" */
    int16_t *pcm;         /* mono 44.1 kHz */
    int len;              /* frames */
    int bed;              /* 1 = bed (loops), 0 = one-shot */
    int sting;            /* 1 = the warp-factor sting */
    int cat;              /* wf12: 0 one-shot, 1 bed, 2 oration, 3 break */
} smp_entry_t;

static smp_entry_t smp_bank[SMP_MAX_FILES];
static int smp_n, smp_nbeds, smp_nshots;
static long smp_total_frames;
static int smp_sting_req;

static uint32_t smp_rd32(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint16_t smp_rd16(const unsigned char *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

/* load one WAV file to mono 44.1 kHz int16; NULL on any problem */
static int16_t *smp_load_wav(const char *path, int *out_len)
{
    FILE *f = fopen(path, "rb");
    unsigned char hdr[12];
    int16_t *mono = NULL;
    float *src = NULL;
    if (!f) return NULL;
    if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "RIFF", 4) || memcmp(hdr + 8, "WAVE", 4)) {
        fclose(f);
        return NULL;
    }
    int fmt = 0, chans = 0, bits = 0;
    long rate = 0, data_off = -1;
    long data_len = 0;
    for (;;) {
        unsigned char ch[8];
        if (fread(ch, 1, 8, f) != 8) break;
        uint32_t csz = smp_rd32(ch + 4);
        if (!memcmp(ch, "fmt ", 4) && csz >= 16) {
            unsigned char fb[16];
            if (fread(fb, 1, 16, f) != 16) break;
            fmt = smp_rd16(fb);
            chans = smp_rd16(fb + 2);
            rate = (long)smp_rd32(fb + 4);
            bits = smp_rd16(fb + 14);
            if (csz > 16) fseek(f, (long)csz - 16, SEEK_CUR);
        } else if (!memcmp(ch, "data", 4)) {
            data_off = ftell(f);
            data_len = (long)csz;
            break;
        } else {
            fseek(f, (long)csz + (long)(csz & 1), SEEK_CUR);
        }
    }
    if (data_off < 0 || rate <= 0 || chans <= 0 || chans > 8 ||
        (fmt != 1 && fmt != 3) || (fmt == 1 && bits != 8 && bits != 16 && bits != 24 && bits != 32) ||
        (fmt == 3 && bits != 32))
        goto out;
    {
        int bytes_per = (fmt == 3) ? 4 : bits / 8;
        long frames = data_len / (bytes_per * chans);
        if (frames <= 0 || frames > (long)SMP_MAX_FILE_S * rate) goto out;
        unsigned char *raw = (unsigned char *)malloc((size_t)data_len);
        src = (float *)malloc(sizeof(float) * (size_t)frames);
        if (!raw || !src) { free(raw); goto out; }
        fseek(f, data_off, SEEK_SET);
        if (fread(raw, 1, (size_t)data_len, f) != (size_t)data_len) { free(raw); goto out; }
        for (long i = 0; i < frames; i++) {
            double acc = 0;
            for (int c = 0; c < chans; c++) {
                const unsigned char *p = raw + ((size_t)i * chans + c) * bytes_per;
                double v = 0;
                if (fmt == 3) { float fv; memcpy(&fv, p, 4); v = fv; }
                else if (bits == 8) v = ((int)p[0] - 128) / 128.0;
                else if (bits == 16) { int16_t s; memcpy(&s, p, 2); v = s / 32768.0; }
                else if (bits == 24) { int32_t s = p[0] | (p[1] << 8) | (p[2] << 16); if (s & 0x800000) s -= 0x1000000; v = s / 8388608.0; }
                else { int32_t s; memcpy(&s, p, 4); v = s / 2147483648.0; }
                acc += v;
            }
            src[i] = (float)(acc / chans);
        }
        free(raw);
        /* resample to 44.1 kHz (linear) and quantise */
        long outn = (long)((double)frames * SMP_RATE / (double)rate + 0.5);
        if (outn <= 0) goto out;
        mono = (int16_t *)malloc(sizeof(int16_t) * (size_t)outn);
        if (!mono) goto out;
        for (long i = 0; i < outn; i++) {
            double pos = (double)i * rate / SMP_RATE;
            long i0 = (long)pos;
            double fr = pos - (double)i0;
            double v = (i0 + 1 < frames) ? src[i0] * (1 - fr) + src[i0 + 1] * fr : src[frames - 1];
            int s = (int)(v * 32767.0);
            if (s > 32767) s = 32767;
            if (s < -32768) s = -32768;
            mono[i] = (int16_t)s;
        }
        *out_len = (int)outn;
    }
out:
    free(src);
    fclose(f);
    return mono;
}

static int smp_is_wav(const char *name)
{
    size_t n = strlen(name);
    return n > 4 && !strcasecmp(name + n - 4, ".wav");
}

static void smp_add_cat(const char *rel, const char *full, int bed, int cat);
static void smp_add(const char *rel, const char *full, int bed)
{
    smp_add_cat(rel, full, bed, bed ? 1 : 0);
}
static void smp_add_cat(const char *rel, const char *full, int bed, int cat)
{
    int len = 0;
    int16_t *pcm;
    if (smp_n >= SMP_MAX_FILES) {
        logmsg("samples: %s skipped (the bank is full at %d files)\n", rel, SMP_MAX_FILES);
        return;
    }
    if (smp_total_frames >= (long)SMP_MAX_TOTAL_S * SMP_RATE) {
        logmsg("samples: %s skipped (the bank is full at %d s)\n", rel, SMP_MAX_TOTAL_S);
        return;
    }
    pcm = smp_load_wav(full, &len);
    if (!pcm) {
        logmsg("samples: %s — not a readable PCM WAV, ignored\n", rel);
        return;
    }
    smp_entry_t *e = &smp_bank[smp_n];
    snprintf(e->name, sizeof e->name, "%s", rel);
    e->pcm = pcm;
    e->len = len;
    e->bed = bed;
    e->cat = cat;
    e->sting = strstr(rel, "warp-factor") != NULL;
    smp_n++;
    smp_total_frames += len;
    if (cat == 3) { /* wf12: a break is neither bed nor one-shot */ }
    else if (bed) smp_nbeds++; else smp_nshots++;
    logmsg("samples: %s %s, %.1f s%s\n", bed ? "bed" : "one-shot", rel,
           (double)len / SMP_RATE, e->sting ? " (the sting)" : "");
}

static int smp_cmp(const void *a, const void *b)
{
    const struct dirent *const *da = (const struct dirent *const *)a;
    const struct dirent *const *db = (const struct dirent *const *)b;
    return strcmp((*da)->d_name, (*db)->d_name);
}

/* scan one folder (rel prefix for names; bed = the folder's role) */
static void smp_scan_dir_cat(const char *root, const char *sub, int bed, int cat);
static void smp_scan_dir(const char *root, const char *sub, int bed)
{
    smp_scan_dir_cat(root, sub, bed, bed ? 1 : 0);
}
static void smp_scan_dir_cat(const char *root, const char *sub, int bed, int cat)
{
    char dir[640];
    struct dirent **list = NULL;
    int n, i;
    if (sub[0]) snprintf(dir, sizeof dir, "%s/%s", root, sub);
    else snprintf(dir, sizeof dir, "%s", root);
    n = scandir(dir, &list, NULL, NULL);
    if (n < 0) return;   /* missing folder: fine */
    qsort(list, (size_t)n, sizeof *list, smp_cmp);
    for (i = 0; i < n; i++) {
        const char *nm = list[i]->d_name;
        if (nm[0] != '.' && smp_is_wav(nm)) {
            char rel[160], full[768];
            if (sub[0]) snprintf(rel, sizeof rel, "%s/%s", sub, nm);
            else snprintf(rel, sizeof rel, "%s", nm);
            snprintf(full, sizeof full, "%s/%s", dir, nm);
            smp_add_cat(rel, full, bed, cat);
        }
        free(list[i]);
    }
    free(list);
}

void samples_clear(void)
{
    for (int i = 0; i < smp_n; i++) free(smp_bank[i].pcm);
    memset(smp_bank, 0, sizeof smp_bank);
    smp_n = smp_nbeds = smp_nshots = 0;
    smp_total_frames = 0;
    smp_sting_req = 0;
}

void samples_scan(const char *root)
{
    char base[640];
    if (root) snprintf(base, sizeof base, "%s", root);
    else snprintf(base, sizeof base, "%s/samples", store_dir);
    samples_clear();
    /* the spec's layout: orations and the top level are one-shots;
     * nasa and loops are beds. */
    smp_scan_dir_cat(base, "orations", 0, 2);
    smp_scan_dir(base, "", 0);
    smp_scan_dir(base, "nasa", 1);
    smp_scan_dir(base, "loops", 1);
    smp_scan_dir_cat(base, "breaks", 0, 3);   /* wf12: the breaks folder */
    logmsg("samples: bank holds %d file(s) — %d bed(s), %d one-shot(s), %.1f s\n",
           smp_n, smp_nbeds, smp_nshots, (double)smp_total_frames / SMP_RATE);
}

void samples_boot_scan(void) { samples_scan(NULL); }

int samples_beds(void) { return smp_nbeds; }
int samples_oneshots(void) { return smp_nshots; }

static const smp_entry_t *smp_nth(int bed, int idx)
{
    for (int i = 0; i < smp_n; i++) {
        if (smp_bank[i].bed != bed) continue;
        if (idx-- == 0) return &smp_bank[i];
    }
    return NULL;
}

const char *samples_bed_name(int i)
{
    const smp_entry_t *e = smp_nth(1, i);
    return e ? e->name : "";
}
const char *samples_oneshot_name(int i)
{
    const smp_entry_t *e = smp_nth(0, i);
    return e ? e->name : "";
}
const int16_t *samples_bed_data(int i, int *len)
{
    const smp_entry_t *e = smp_nth(1, i);
    if (len) *len = e ? e->len : 0;
    return e ? e->pcm : NULL;
}
const int16_t *samples_oneshot_data(int i, int *len)
{
    const smp_entry_t *e = smp_nth(0, i);
    if (len) *len = e ? e->len : 0;
    return e ? e->pcm : NULL;
}
const int16_t *samples_sting_data(int *len)
{
    for (int i = 0; i < smp_n; i++)
        if (smp_bank[i].sting) {
            if (len) *len = smp_bank[i].len;
            return smp_bank[i].pcm;
        }
    if (len) *len = 0;
    return NULL;
}
/* wf12: category views (breaks / orations), name order as scanned */
static const smp_entry_t *smp_nth_cat(int cat, int idx)
{
    for (int i = 0; i < smp_n; i++) {
        if (smp_bank[i].cat != cat) continue;
        if (idx-- == 0) return &smp_bank[i];
    }
    return NULL;
}
static int smp_count_cat(int cat)
{
    int n = 0;
    for (int i = 0; i < smp_n; i++) if (smp_bank[i].cat == cat) n++;
    return n;
}
int samples_breaks(void) { return smp_count_cat(3); }
const char *samples_break_name(int i)
{
    const smp_entry_t *e = smp_nth_cat(3, i);
    return e ? e->name : "";
}
const int16_t *samples_break_data(int i, int *len)
{
    const smp_entry_t *e = smp_nth_cat(3, i);
    if (len) *len = e ? e->len : 0;
    return e ? e->pcm : NULL;
}
int samples_orations(void) { return smp_count_cat(2); }
const char *samples_oration_name(int i)
{
    const smp_entry_t *e = smp_nth_cat(2, i);
    return e ? e->name : "";
}
const int16_t *samples_oration_data(int i, int *len)
{
    const smp_entry_t *e = smp_nth_cat(2, i);
    if (len) *len = e ? e->len : 0;
    return e ? e->pcm : NULL;
}
void samples_request_sting(void) { smp_sting_req = 1; }
int samples_take_sting(void)
{
    int r = smp_sting_req;
    smp_sting_req = 0;
    return r;
}
