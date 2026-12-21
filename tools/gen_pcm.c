/* gen_pcm.c — host-only offline generator for the M4 cue waveforms.
 *
 * Bakes the six deterministic cue waveforms (previously synthesized at init by
 * platform_audio.c) into src/platform/platform_audio_pcm.h as const read-only
 * arrays. Runtime synthesis was removed because writing ~50 KB into .bss at
 * boot deterministically broke GX 3D rendering in Dolphin (stores into the
 * PCM region were causal; see PROGRESS.md "M4 rendering regression"). The
 * read-only arrays eliminate those stores entirely.
 *
 * Regenerate with:  make pcm
 *
 * The generator is pure: fixed LCG seeds, scalar sine, no rand/time/heap, so
 * output is byte-identical on any IEEE-754 host (build with
 * -ffp-contract=off, which the Makefile target does).
 */
#include <stdint.h>
#include <stdio.h>

#define NF_AUDIO_SAMPLE_RATE 32000.0f
#define NF_AUDIO_TWO_PI      6.28318530717958647692f

#define PCM_FIRE_SAMPLES     4000 /* 0.125 s crackle loop  */
#define PCM_AMB_SAMPLES      8000 /* 0.250 s night bed     */
#define PCM_PICKUP_SAMPLES   1600 /* 0.050 s blip          */
#define PCM_STOKE_SAMPLES    2400 /* 0.075 s wood thump    */
#define PCM_HISS_SAMPLES     4000 /* 0.125 s enemy hiss    */
#define PCM_FIRE_OUT_SAMPLES 4800 /* 0.150 s extinguish    */

static uint32_t lcg_next(uint32_t *state) {
    *state = *state * 1664525u + 1013904223u;
    return *state;
}

/* Scalar sine, no libm. Range-reduces x to [-pi, pi] against the nearest
 * multiple of 2*pi, folds into [-pi/2, pi/2], evaluates a 7th-order odd
 * polynomial. Max abs error ~2e-4; phase arguments stay below ~470 rad. */
static float nf_sinf(float x) {
    const float k = x * 0.15915494f; /* x / (2*pi) */
    const int n = (int)(k + (k >= 0.0f ? 0.5f : -0.5f));
    float r = x - (float)n * NF_AUDIO_TWO_PI; /* [-pi, pi] */
    if (r > 1.5707963f)
        r = 3.1415927f - r;
    else if (r < -1.5707963f)
        r = -3.1415927f - r;
    const float r2 = r * r;
    return r * (1.0f + r2 * (-0.16666666f
                             + r2 * (0.0083333333f
                                     + r2 * -0.0001984127f)));
}

static int16_t to_s16(float sample) {
    float v = sample * 32767.0f;
    if (v < -32768.0f)
        v = -32768.0f;
    else if (v > 32767.0f)
        v = 32767.0f;
    return (int16_t)v;
}

/* Fire crackle loop: low-passed noise bed with sparse crackle pops. */
static void gen_fire(int16_t *out) {
    uint32_t rng = 0x46495245u; /* "FIRE" */
    float lp = 0.0f;
    for (uint32_t i = 0u; i < PCM_FIRE_SAMPLES; i++) {
        const uint32_t r = lcg_next(&rng);
        const float white = ((float)(int32_t)(r >> 16) - 32768.0f) / 32768.0f;
        lp = lp * 0.78f + white * 0.22f;
        float v = lp * 0.22f;
        if ((r & 0xFFu) < 7u)
            v += white * 0.45f;
        out[i] = to_s16(v);
    }
}

/* Night ambience loop: soft integer-cycle hum (seamless at 0.25 s). */
static void gen_amb(int16_t *out) {
    for (uint32_t i = 0u; i < PCM_AMB_SAMPLES; i++) {
        const float t = (float)i / NF_AUDIO_SAMPLE_RATE;
        const float v = 0.12f * nf_sinf(NF_AUDIO_TWO_PI * 100.0f * t)
                    + 0.07f * nf_sinf(NF_AUDIO_TWO_PI * 200.0f * t)
                    + 0.04f * nf_sinf(NF_AUDIO_TWO_PI * 300.0f * t);
        out[i] = to_s16(v);
    }
}

/* Pickup: rising blip with decay envelope. */
static void gen_pickup(int16_t *out) {
    float phase = 0.0f;
    for (uint32_t i = 0u; i < PCM_PICKUP_SAMPLES; i++) {
        const float k = (float)i / (float)PCM_PICKUP_SAMPLES;
        const float freq = 660.0f + 660.0f * k;
        phase += NF_AUDIO_TWO_PI * freq / NF_AUDIO_SAMPLE_RATE;
        const float env = 1.0f - k;
        out[i] = to_s16(0.45f * nf_sinf(phase) * env * env);
    }
}

/* Stoke: low thump plus decaying noise burst. */
static void gen_stoke(int16_t *out) {
    uint32_t rng = 0x53544F4Bu; /* "STOK" */
    for (uint32_t i = 0u; i < PCM_STOKE_SAMPLES; i++) {
        const float k = (float)i / (float)PCM_STOKE_SAMPLES;
        const float t = (float)i / NF_AUDIO_SAMPLE_RATE;
        const float env = 1.0f - k;
        const float noise = ((float)(int32_t)(lcg_next(&rng) >> 16) - 32768.0f)
                        / 32768.0f;
        const float v = 0.45f * nf_sinf(NF_AUDIO_TWO_PI * 140.0f * t) * env * env
                    + 0.35f * noise * env * env;
        out[i] = to_s16(v);
    }
}

/* Enemy hiss: filtered noise with quick attack and decay. */
static void gen_hiss(int16_t *out) {
    uint32_t rng = 0x48495353u; /* "HISS" */
    float lp = 0.0f;
    for (uint32_t i = 0u; i < PCM_HISS_SAMPLES; i++) {
        const float k = (float)i / (float)PCM_HISS_SAMPLES;
        const float white = ((float)(int32_t)(lcg_next(&rng) >> 16) - 32768.0f)
                        / 32768.0f;
        lp = lp * 0.35f + white * 0.65f;
        float env = k < 0.15f ? (k / 0.15f) : (1.0f - (k - 0.15f) / 0.85f);
        if (env < 0.0f)
            env = 0.0f;
        out[i] = to_s16(0.32f * (white - lp * 0.5f) * env);
    }
}

/* Fire-out: descending tone with an airy noise puff. */
static void gen_fire_out(int16_t *out) {
    uint32_t rng = 0x4F555421u; /* "OUT!" */
    float phase = 0.0f;
    for (uint32_t i = 0u; i < PCM_FIRE_OUT_SAMPLES; i++) {
        const float k = (float)i / (float)PCM_FIRE_OUT_SAMPLES;
        const float freq = 480.0f - 360.0f * k;
        phase += NF_AUDIO_TWO_PI * freq / NF_AUDIO_SAMPLE_RATE;
        const float env = 1.0f - k;
        const float noise = ((float)(int32_t)(lcg_next(&rng) >> 16) - 32768.0f)
                        / 32768.0f;
        const float v = 0.40f * nf_sinf(phase) * env * env
                    + 0.20f * noise * env * env * env;
        out[i] = to_s16(v);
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

int main(void) {
    static int16_t fire[PCM_FIRE_SAMPLES];
    static int16_t amb[PCM_AMB_SAMPLES];
    static int16_t pickup[PCM_PICKUP_SAMPLES];
    static int16_t stoke[PCM_STOKE_SAMPLES];
    static int16_t hiss[PCM_HISS_SAMPLES];
    static int16_t fire_out[PCM_FIRE_OUT_SAMPLES];

    gen_fire(fire);
    gen_amb(amb);
    gen_pickup(pickup);
    gen_stoke(stoke);
    gen_hiss(hiss);
    gen_fire_out(fire_out);

    printf("/* platform_audio_pcm.h — GENERATED FILE, DO NOT EDIT.\n");
    printf(" * Regenerate with: make pcm   (host tool: tools/gen_pcm.c)\n");
    printf(" *\n");
    printf(" * Deterministic M4 cue waveforms (mono int16, 32 kHz), baked into\n");
    printf(" * read-only memory. They used to be synthesized into .bss at audio\n");
    printf(" * init; those runtime stores deterministically broke GX 3D rendering\n");
    printf(" * in Dolphin, so the waveforms are precomputed here instead (see\n");
    printf(" * PROGRESS.md \"M4 rendering regression\"). Pure generator: fixed LCG\n");
    printf(" * seeds + scalar sine, byte-identical output on any IEEE-754 host.\n");
    printf(" */\n");
    printf("#ifndef NF_PLATFORM_AUDIO_PCM_H\n");
    printf("#define NF_PLATFORM_AUDIO_PCM_H\n\n");
    printf("#include <stdint.h>\n\n");
    /* Same guard style as libogc's gccore.h: no-op when gccore.h came first,
     * keeps the header self-contained otherwise. */
    printf("#ifndef ATTRIBUTE_ALIGN\n");
    printf("# define ATTRIBUTE_ALIGN(v) __attribute__((aligned(v)))\n");
    printf("#endif\n\n");
    printf("#define NF_PCM_FIRE_SAMPLES     %u\n", PCM_FIRE_SAMPLES);
    printf("#define NF_PCM_AMB_SAMPLES      %u\n", PCM_AMB_SAMPLES);
    printf("#define NF_PCM_PICKUP_SAMPLES   %u\n", PCM_PICKUP_SAMPLES);
    printf("#define NF_PCM_STOKE_SAMPLES    %u\n", PCM_STOKE_SAMPLES);
    printf("#define NF_PCM_HISS_SAMPLES     %u\n", PCM_HISS_SAMPLES);
    printf("#define NF_PCM_FIRE_OUT_SAMPLES %u\n", PCM_FIRE_OUT_SAMPLES);
    printf("\n");
    emit_array("g_pcm_fire", PCM_FIRE_SAMPLES, fire);
    emit_array("g_pcm_amb", PCM_AMB_SAMPLES, amb);
    emit_array("g_pcm_pickup", PCM_PICKUP_SAMPLES, pickup);
    emit_array("g_pcm_stoke", PCM_STOKE_SAMPLES, stoke);
    emit_array("g_pcm_hiss", PCM_HISS_SAMPLES, hiss);
    emit_array("g_pcm_fire_out", PCM_FIRE_OUT_SAMPLES, fire_out);
    printf("#endif /* NF_PLATFORM_AUDIO_PCM_H */\n");
    return 0;
}
