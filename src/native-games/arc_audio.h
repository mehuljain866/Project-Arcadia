/* arc_audio.h - Tiny zero-dependency kernel-ALSA chiptune SFX synthesizer for Arcadia OS Native C Ports
 * Opens /dev/snd/pcmC0D0p directly (44100 Hz S16_LE stereo, non-blocking).
 * Gracefully silent if no sound card is present. ZERO libasound dependency! */
#ifndef ARC_AUDIO_H
#define ARC_AUDIO_H
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <sound/asound.h>

#define AA_RATE     44100
#define AA_PERIOD   1024
#define AA_PERIODS  4
#define AA_VOICES   4

enum {
    SFX_JUMP = 0, SFX_COIN, SFX_HIT, SFX_BOOM, SFX_POWER, SFX_BOOST,
    SFX_BREAK, SFX_PLACE, SFX_CRAFT, SFX_EAT, SFX_CLICK, SFX_LEVELUP
};

typedef struct {
    int active;
    int wave;       /* 0=square, 1=tri, 2=noise */
    float phase;
    float freq;
    float slide;    /* Hz per sample */
    float amp;
    float decay;    /* amp -= decay per sample */
    int samples_left;
} AAVoice;

static int g_aa_fd = -1;
static int g_aa_tried = 0;
static AAVoice g_aa_v[AA_VOICES];
static uint32_t g_aa_rng = 0xACE1u;
static float g_aa_engine_freq = 0.0f;
static float g_aa_engine_amp = 0.0f;
static float g_aa_engine_ph = 0.0f;
static int16_t g_aa_mix[AA_PERIOD * 2];

static void aa_mask(struct snd_pcm_hw_params *p, int param, unsigned bit) {
    struct snd_mask *m = &p->masks[param - SNDRV_PCM_HW_PARAM_FIRST_MASK];
    memset(m, 0, sizeof *m);
    m->bits[bit >> 5] = 1u << (bit & 31);
}
static void aa_val(struct snd_pcm_hw_params *p, int param, unsigned value) {
    struct snd_interval *i = &p->intervals[param - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL];
    memset(i, 0, sizeof *i);
    i->min = i->max = value;
    i->integer = 1;
}

static void arc_audio_init(void) {
    if (g_aa_tried) return;
    g_aa_tried = 1;
    int fd = open("/dev/snd/pcmC0D0p", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return;
    struct snd_pcm_hw_params hp;
    struct snd_pcm_sw_params sp;
    memset(&hp, 0, sizeof hp);
    for (int k = 0; k <= SNDRV_PCM_HW_PARAM_LAST_MASK - SNDRV_PCM_HW_PARAM_FIRST_MASK; k++)
        memset(&hp.masks[k], 0xff, sizeof hp.masks[k]);
    for (int k = 0; k <= SNDRV_PCM_HW_PARAM_LAST_INTERVAL - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL; k++)
        hp.intervals[k].max = ~0u;
    hp.rmask = ~0u; hp.info = ~0u;
    aa_mask(&hp, SNDRV_PCM_HW_PARAM_ACCESS, SNDRV_PCM_ACCESS_RW_INTERLEAVED);
    aa_mask(&hp, SNDRV_PCM_HW_PARAM_FORMAT, SNDRV_PCM_FORMAT_S16_LE);
    aa_mask(&hp, SNDRV_PCM_HW_PARAM_SUBFORMAT, SNDRV_PCM_SUBFORMAT_STD);
    aa_val(&hp, SNDRV_PCM_HW_PARAM_CHANNELS, 2);
    aa_val(&hp, SNDRV_PCM_HW_PARAM_RATE, AA_RATE);
    aa_val(&hp, SNDRV_PCM_HW_PARAM_PERIOD_SIZE, AA_PERIOD);
    aa_val(&hp, SNDRV_PCM_HW_PARAM_PERIODS, AA_PERIODS);
    if (ioctl(fd, SNDRV_PCM_IOCTL_HW_PARAMS, &hp) < 0) { close(fd); return; }
    memset(&sp, 0, sizeof sp);
    sp.period_step = 1;
    sp.avail_min = AA_PERIOD;
    sp.xfer_align = 1;
    sp.start_threshold = AA_PERIOD;
    sp.stop_threshold = AA_PERIOD * AA_PERIODS;
    if (ioctl(fd, SNDRV_PCM_IOCTL_SW_PARAMS, &sp) < 0 || ioctl(fd, SNDRV_PCM_IOCTL_PREPARE) < 0) {
        close(fd); return;
    }
    g_aa_fd = fd;
}

static void arc_audio_shutdown(void) {
    if (g_aa_fd >= 0) {
        ioctl(g_aa_fd, SNDRV_PCM_IOCTL_DROP);
        close(g_aa_fd);
        g_aa_fd = -1;
    }
}

static void arc_tone(int wave, float f0, float f1, float dur_s, float vol) {
    if (g_aa_fd < 0) return;
    int slot = 0;
    for (int i = 0; i < AA_VOICES; i++) {
        if (!g_aa_v[i].active) { slot = i; break; }
        if (g_aa_v[i].samples_left < g_aa_v[slot].samples_left) slot = i;
    }
    int n = (int)(dur_s * (float)AA_RATE);
    if (n < 64) n = 64;
    AAVoice *v = &g_aa_v[slot];
    v->active = 1;
    v->wave = wave;
    v->phase = 0.0f;
    v->freq = f0;
    v->slide = (f1 - f0) / (float)n;
    v->amp = vol;
    v->decay = vol / (float)n;
    v->samples_left = n;
}

static void arc_sfx(int id) {
    switch (id) {
        case SFX_JUMP:    arc_tone(0, 260, 560, 0.11f, 0.16f); break;
        case SFX_COIN:    arc_tone(0, 880, 1320, 0.09f, 0.14f); break;
        case SFX_HIT:     arc_tone(2, 300, 80, 0.16f, 0.22f); break;
        case SFX_BOOM:    arc_tone(2, 180, 40, 0.34f, 0.28f); break;
        case SFX_POWER:   arc_tone(1, 440, 990, 0.22f, 0.18f); break;
        case SFX_BOOST:   arc_tone(2, 520, 240, 0.08f, 0.10f); break;
        case SFX_BREAK:   arc_tone(2, 420, 140, 0.09f, 0.18f); break;
        case SFX_PLACE:   arc_tone(1, 180, 290, 0.06f, 0.16f); break;
        case SFX_CRAFT:   arc_tone(0, 523, 784, 0.14f, 0.15f); break;
        case SFX_EAT:     arc_tone(1, 320, 520, 0.08f, 0.14f); break;
        case SFX_CLICK:   arc_tone(0, 680, 480, 0.03f, 0.10f); break;
        case SFX_LEVELUP: arc_tone(0, 523, 1046, 0.28f, 0.16f); break;
    }
}

static void arc_engine(float freq, float amp) {
    g_aa_engine_freq = freq;
    g_aa_engine_amp = amp;
}

static void arc_audio_pump(void) {
    if (g_aa_fd < 0) return;
    int any = (g_aa_engine_amp > 0.005f);
    for (int i = 0; i < AA_VOICES; i++) if (g_aa_v[i].active) any = 1;
    if (!any) return;

    int frames = 735; /* ~1 frame @ 60 Hz */
    for (int s = 0; s < frames; s++) {
        float acc = 0.0f;
        for (int i = 0; i < AA_VOICES; i++) {
            AAVoice *v = &g_aa_v[i];
            if (!v->active) continue;
            float w = 0.0f;
            if (v->wave == 0) w = (v->phase < 0.5f) ? 1.0f : -1.0f;
            else if (v->wave == 1) w = (v->phase < 0.5f) ? (4.0f * v->phase - 1.0f) : (3.0f - 4.0f * v->phase);
            else {
                g_aa_rng = g_aa_rng * 1664525u + 1013904223u;
                w = (float)((int32_t)(g_aa_rng >> 16) - 32768) / 32768.0f;
            }
            acc += w * v->amp;
            v->phase += v->freq / (float)AA_RATE;
            if (v->phase >= 1.0f) v->phase -= 1.0f;
            v->freq += v->slide;
            if (v->freq < 20.0f) v->freq = 20.0f;
            v->amp -= v->decay;
            if (--v->samples_left <= 0 || v->amp <= 0.0f) v->active = 0;
        }
        if (g_aa_engine_amp > 0.005f) {
            float ew = (g_aa_engine_ph < 0.35f) ? 0.8f : -0.6f;
            acc += ew * g_aa_engine_amp;
            g_aa_engine_ph += g_aa_engine_freq / (float)AA_RATE;
            if (g_aa_engine_ph >= 1.0f) g_aa_engine_ph -= 1.0f;
        }
        int32_t pcm = (int32_t)(acc * 22000.0f);
        if (pcm > 32767) pcm = 32767;
        if (pcm < -32768) pcm = -32768;
        g_aa_mix[s * 2] = (int16_t)pcm;
        g_aa_mix[s * 2 + 1] = (int16_t)pcm;
    }
    struct snd_xferi x;
    memset(&x, 0, sizeof x);
    x.buf = g_aa_mix;
    x.frames = frames;
    if (ioctl(g_aa_fd, SNDRV_PCM_IOCTL_WRITEI_FRAMES, &x) < 0) {
        if (errno == EPIPE || errno == ESTRPIPE) ioctl(g_aa_fd, SNDRV_PCM_IOCTL_PREPARE);
    }
}

#endif
