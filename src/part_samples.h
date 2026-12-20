/* part_samples.h — the SD sample bank (v35, Stage F).
 *
 * The bank lives on the card at Warp/samples/ (see
 * sample-bank/SAMPLE-BANK-SPEC.md): subfolders orations/ (one-shots),
 * nasa/ and loops/ (beds), plus any .wav dropped at the top level
 * (one-shots). samples_boot_scan() walks it once at boot and loads
 * every readable PCM WAV (converted to mono 44.1 kHz int16);
 * unknown files are ignored, missing folders are fine, an absent
 * bank is a quiet no-op — the SAMPLER engine then simply has
 * nothing to play, like a sampler with an empty card.
 *
 * Roles (decided for this build, reported in RELEASE-v35.md):
 * NASA chatter and loops are BEDS (they loop under ATMOS);
 * orations are ONE-SHOTS (they punctuate from EVENTS). The file
 * whose name contains "warp-factor" is also the STING: the genre
 * and dice code request it on a fresh world / WARP at 100, and a
 * SAMPLER voice on EVENTS plays it once, in place of a one-shot.
 */
#ifndef PART_SAMPLES_H_
#define PART_SAMPLES_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* scan store_dir/samples (or an explicit root when root != NULL —
 * the tests use it). Safe to call again: the old bank is freed. */
void samples_scan(const char *root);
void samples_boot_scan(void);
void samples_clear(void);

int samples_beds(void);
int samples_oneshots(void);
const char *samples_bed_name(int i);
const char *samples_oneshot_name(int i);
/* the sample data (mono 44.1 kHz int16) and its length in frames;
 * NULL when the index is out of range. */
const int16_t *samples_bed_data(int i, int *len);
const int16_t *samples_oneshot_data(int i, int *len);
/* the sting ("warp-factor") sample, if the bank holds one. */
const int16_t *samples_sting_data(int *len);
/* the sting request flag: genre/dice code sets it, the EVENTS
 * sampler consumes it. */
void samples_request_sting(void);
int samples_take_sting(void);

/* wf12: the BREAKS folder (samples/breaks/) — user two-bar breaks
 * for the BREAKBEAT engine (section 1). Breaks are their own
 * category: they are NOT beds and NOT one-shots, so the SAMPLER's
 * counts are unchanged by their presence. The loader resamples
 * any source rate to 44.1 kHz and accepts 8/16/24/32-bit PCM and
 * float WAVs, so a 48 kHz / 24-bit drop works unconverted. */
int samples_breaks(void);
const char *samples_break_name(int i);
const int16_t *samples_break_data(int i, int *len);
/* wf12: the ORATIONS folder as its own list (section 4, the
 * INSPIRATION engine). Orations still ALSO count as one-shots —
 * the EVENTS behaviour is unchanged; this is a second view of the
 * same entries, in name order. */
int samples_orations(void);
const char *samples_oration_name(int i);
const int16_t *samples_oration_data(int i, int *len);

#ifdef __cplusplus
}
#endif

#endif /* PART_SAMPLES_H_ */
