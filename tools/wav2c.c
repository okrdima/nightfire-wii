/* wav2c.c — host-only offline baker: trimmed WAV recordings -> const C arrays.
 *
 * Reads the seven 32 kHz / 16-bit / mono WAVs in assets/audio/ (trimmed and
 * peak-normalized from the CC0 freesound originals; sources and licenses in
 * assets/audio/CREDITS.md) and emits src/platform/platform_audio_pcm.h with
 * the same g_pcm_* interface platform_audio.c consumes. Regenerate with:
 *
 *     make pcm
 *
 * The generated header is checked in, so `make all` never runs this tool.
 * The arrays are const .rodata and must stay that way: runtime stores into a
 * PCM region deterministically broke GX 3D rendering in Dolphin (evidence in
 * PROGRESS.md, "M4 rendering regression"), so playback memory is never
 * written after link time.
 *
 * Edge fades are applied here, not in the checked-in WAVs: looping beds get
 * a 10 ms raised-cosine fade at both edges (the loop seam otherwise clicks
 * where the buffer wraps), one-shot cues get 1 ms to kill endpoint steps.
 *
 * Usage:  wav2c [assets/audio]     (defaults to assets/audio)
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define NF_WAV2C_RATE       32000u
#define NF_WAV2C_MAX_SAMPLES 600000u /* night_ambience: 16 s @ 32 kHz */
#define NF_WAV2C_PI         3.14159265358979323846f

static const struct {
    const char *file;        /* assets/audio/<file>            */
    const char *symbol;      /* emitted array name             */
    const char *define_name; /* NF_PCM_*_SAMPLES macro         */
    unsigned fade_ms;        /* edge fade length               */
} SOUNDS[] = {
    { "fire_crackle.wav",   "g_pcm_fire",     "NF_PCM_FIRE_SAMPLES",    10u },
    { "night_ambience.wav", "g_pcm_amb",      "NF_PCM_AMB_SAMPLES",     10u },
    { "pickup.wav",         "g_pcm_pickup",   "NF_PCM_PICKUP_SAMPLES",   1u },
    { "stoke.wav",          "g_pcm_stoke",    "NF_PCM_STOKE_SAMPLES",    1u },
    { "enemy_hiss.wav",     "g_pcm_hiss",     "NF_PCM_HISS_SAMPLES",     1u },
    { "fire_out.wav",       "g_pcm_fire_out", "NF_PCM_FIRE_OUT_SAMPLES", 1u },
    { "theft.wav",          "g_pcm_theft",    "NF_PCM_THEFT_SAMPLES",    1u },
};
#define NF_WAV2C_N_SOUNDS (sizeof SOUNDS / sizeof SOUNDS[0])

static unsigned char g_file_buf[2 * 1024 * 1024]; /* whole-file scratch */
static int16_t g_samples[NF_WAV2C_MAX_SAMPLES];   /* one file's PCM     */
static unsigned g_counts[NF_WAV2C_N_SOUNDS];

static uint32_t rd_le16(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8);
}

static uint32_t rd_le32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Load one WAV into g_samples as native-endian int16 (host is little-endian,
 * same as the Wii target). Validates RIFF/WAVE, PCM format tag 1, mono,
 * 16-bit, 32 kHz. Returns sample count, or 0 on error (message printed). */
static unsigned load_wav(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        fprintf(stderr, "wav2c: cannot open %s\n", path);
        return 0u;
    }
    const size_t n = fread(g_file_buf, 1, sizeof g_file_buf, f);
    fclose(f);
    if (n < 12u || memcmp(g_file_buf, "RIFF", 4) != 0
        || memcmp(g_file_buf + 8, "WAVE", 4) != 0) {
        fprintf(stderr, "wav2c: %s is not a RIFF/WAVE file\n", path);
        return 0u;
    }

    const unsigned char *p = g_file_buf + 12;
    const unsigned char *end = g_file_buf + n;
    const unsigned char *data = NULL;
    uint32_t data_len = 0u;
    int have_fmt = 0;

    while (p + 8u <= end) {
        const uint32_t size = rd_le32(p + 4);
        const unsigned char *payload = p + 8;
        if (payload + size > end) {
            fprintf(stderr, "wav2c: %s: chunk overruns file\n", path);
            return 0u;
        }
        if (memcmp(p, "fmt ", 4) == 0) {
            if (size < 16u) {
                fprintf(stderr, "wav2c: %s: fmt chunk too small\n", path);
                return 0u;
            }
            const uint32_t format = rd_le16(payload);
            const uint32_t channels = rd_le16(payload + 2);
            const uint32_t rate = rd_le32(payload + 4);
            const uint32_t bits = rd_le16(payload + 14);
            if (format != 1u || channels != 1u || rate != NF_WAV2C_RATE
                || bits != 16u) {
                fprintf(stderr,
                        "wav2c: %s: need PCM/mono/%u Hz/16-bit, got "
                        "format=%u ch=%u rate=%u bits=%u\n",
                        path, NF_WAV2C_RATE, format, channels, rate, bits);
                return 0u;
            }
            have_fmt = 1;
        } else if (memcmp(p, "data", 4) == 0) {
            data = payload;
            data_len = size;
        }
        p = payload + size + (size & 1u); /* chunks are word-aligned */
    }

    if (!have_fmt || data == NULL) {
        fprintf(stderr, "wav2c: %s: missing fmt or data chunk\n", path);
        return 0u;
    }
    if (data_len == 0u || (data_len & 1u) != 0u) {
        fprintf(stderr, "wav2c: %s: bad data chunk size %u\n", path, data_len);
        return 0u;
    }
    const unsigned count = data_len / 2u;
    if (count > NF_WAV2C_MAX_SAMPLES) {
        fprintf(stderr, "wav2c: %s: %u samples exceed buffer\n", path, count);
        return 0u;
    }
    memcpy(g_samples, data, data_len);
    return count;
}

/* Raised-cosine edge fades: fade_ms at each end, gain 0 at the very edge and
 * 1 at the inner boundary. |sample * gain| never exceeds the input range, so
 * no clamping is needed. */
static void apply_fades(unsigned n, unsigned fade_ms) {
    unsigned fade = (fade_ms * NF_WAV2C_RATE) / 1000u;
    if (fade > n / 2u)
        fade = n / 2u;
    if (fade < 2u)
        return;
    const float inv = 1.0f / (float)(fade - 1u);
    for (unsigned k = 0u; k < fade; k++) {
        const float g = 0.5f - 0.5f * cosf(NF_WAV2C_PI * (float)k * inv);
        g_samples[k] = (int16_t)((float)g_samples[k] * g);
        const unsigned j = n - 1u - k;
        g_samples[j] = (int16_t)((float)g_samples[j] * g);
    }
}

static void emit_array(const char *name, unsigned n, const int16_t *data) {
    printf("static const int16_t %s[%u] ATTRIBUTE_ALIGN(32) = {\n", name, n);
    for (unsigned i = 0u; i < n; i++) {
        printf("%d,", data[i]);
        if ((i % 8u) == 7u)
            printf("\n");
    }
    if ((n % 8u) != 0u)
        printf("\n");
    printf("};\n\n");
}

int main(int argc, char **argv) {
    const char *dir = (argc > 1) ? argv[1] : "assets/audio";
    char path[512];

    /* Pass 1: load + validate every file before emitting anything. */
    for (unsigned i = 0u; i < NF_WAV2C_N_SOUNDS; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, SOUNDS[i].file);
        g_counts[i] = load_wav(path);
        if (g_counts[i] == 0u)
            return 1;
    }

    printf("/* platform_audio_pcm.h — GENERATED FILE, DO NOT EDIT.\n");
    printf(" * Regenerate with: make pcm   (host tool: tools/wav2c.c)\n");
    printf(" *\n");
    printf(" * Baked audio samples (mono int16, %u Hz) for the M4 aesnd voices,\n",
           NF_WAV2C_RATE);
    printf(" * from the trimmed recordings in assets/audio/ (sources and\n");
    printf(" * licenses: assets/audio/CREDITS.md). Pipeline: freesound originals\n");
    printf(" * -> trim + peak-normalize -> afconvert 32 kHz/16-bit mono ->\n");
    printf(" * tools/wav2c.c (this file).\n");
    printf(" *\n");
    printf(" * The arrays are const .rodata and never written at runtime: runtime\n");
    printf(" * stores into a PCM region deterministically broke GX 3D rendering in\n");
    printf(" * Dolphin (see PROGRESS.md \"M4 rendering regression\"). Looping beds\n");
    printf(" * carry 10 ms edge fades; one-shot cues carry 1 ms.\n");
    printf(" */\n");
    printf("#ifndef NF_PLATFORM_AUDIO_PCM_H\n");
    printf("#define NF_PLATFORM_AUDIO_PCM_H\n\n");
    printf("#include <stdint.h>\n\n");
    /* Same guard style as libogc's gccore.h: no-op when gccore.h came first,
     * keeps the header self-contained otherwise. */
    printf("#ifndef ATTRIBUTE_ALIGN\n");
    printf("# define ATTRIBUTE_ALIGN(v) __attribute__((aligned(v)))\n");
    printf("#endif\n\n");
    for (unsigned i = 0u; i < NF_WAV2C_N_SOUNDS; i++)
        printf("#define %-24s %u\n", SOUNDS[i].define_name, g_counts[i]);
    printf("\n");

    /* Pass 2: reload, fade, emit (g_samples was consumed by pass 1). */
    for (unsigned i = 0u; i < NF_WAV2C_N_SOUNDS; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, SOUNDS[i].file);
        if (load_wav(path) != g_counts[i]) {
            fprintf(stderr, "wav2c: %s changed between passes\n", path);
            return 1;
        }
        apply_fades(g_counts[i], SOUNDS[i].fade_ms);
        printf("/* %s — %.2f s, %u ms edge fades */\n", SOUNDS[i].file,
               (double)g_counts[i] / (double)NF_WAV2C_RATE, SOUNDS[i].fade_ms);
        emit_array(SOUNDS[i].symbol, g_counts[i], g_samples);
    }

    printf("#endif /* NF_PLATFORM_AUDIO_PCM_H */\n");
    return 0;
}