/* =============================================================================
 * audio/sfx.c: the retro sound synthesiser (see sfx.h)
 *
 * Each sound is made of one or two LAYERS mixed together. A layer is:
 *
 *   oscillator (square/saw/triangle/sine/noise) at a frequency that slides
 *   from freq_start to freq_end   ->  low-pass filter  ->  volume envelope
 *
 * All values are plain data in the SFX_DEFS table below: to change how a
 * sound feels, change its numbers, not the code.
 * ============================================================================= */

#include "audio/sfx.h"

#include <SDL3/SDL.h>

typedef enum Wave { WAVE_SQUARE, WAVE_SAW, WAVE_TRIANGLE, WAVE_SINE, WAVE_NOISE } Wave;

typedef struct Layer {
    Wave  wave;
    float freq_start, freq_end;   /* Hz; slides exponentially (sounds even to the ear) */
    float duration;               /* seconds */
    float attack;                 /* seconds to fade in (avoids a click) */
    float decay_power;            /* volume falls as (1 - t)^power: 1 = straight line,
                                     >1 drops fast then tails off, <1 holds then drops */
    float volume;
    float duty;                   /* square only: fraction of the cycle spent "high" */
    float filter_start, filter_end; /* low-pass amount, 1 = off, small = muffled */
    int   steps;                  /* >1: jump the pitch in 'steps' notes (an arpeggio)... */
    float step_ratio;             /* ...multiplying the frequency by this each note */
} Layer;

typedef struct SfxDef {
    Layer layers[2];
    int   layer_count;
} SfxDef;

/* Designated initialisers ([SFX_X] = ...) tie each entry to its enum value,
 * so the table can't get out of order. Unmentioned fields are zero.
 * M16: these are the sounds' designs (waveforms, pitches, envelopes), not
 * tuning, so they stay here rather than in data/tuning.cfg. */
static const SfxDef SFX_DEFS[SFX_COUNT] = {
    [SFX_PLAYER_SHOT] = { .layer_count = 1, .layers = {
        { .wave = WAVE_SQUARE, .freq_start = 1400, .freq_end = 350, .duration = 0.11f,
          .attack = 0.002f, .decay_power = 1.5f, .volume = 0.30f, .duty = 0.35f,
          .filter_start = 0.6f, .filter_end = 0.3f } } },
    [SFX_ENEMY_SHOT] = { .layer_count = 1, .layers = {
        { .wave = WAVE_SAW, .freq_start = 420, .freq_end = 160, .duration = 0.16f,
          .attack = 0.004f, .decay_power = 1.2f, .volume = 0.18f,
          .filter_start = 0.35f, .filter_end = 0.2f } } },
    [SFX_ENEMY_EXPLODE] = { .layer_count = 2, .layers = {
        { .wave = WAVE_NOISE, .freq_start = 2400, .freq_end = 200, .duration = 0.38f,
          .attack = 0.001f, .decay_power = 1.8f, .volume = 0.45f,
          .filter_start = 0.9f, .filter_end = 0.15f },
        { .wave = WAVE_SQUARE, .freq_start = 220, .freq_end = 55, .duration = 0.2f,
          .attack = 0.001f, .decay_power = 2.0f, .volume = 0.15f, .duty = 0.5f,
          .filter_start = 0.4f, .filter_end = 0.2f } } },
    [SFX_PLAYER_EXPLODE] = { .layer_count = 2, .layers = {
        { .wave = WAVE_NOISE, .freq_start = 1800, .freq_end = 60, .duration = 1.3f,
          .attack = 0.002f, .decay_power = 1.3f, .volume = 0.6f,
          .filter_start = 0.8f, .filter_end = 0.05f },
        { .wave = WAVE_SINE, .freq_start = 90, .freq_end = 30, .duration = 0.9f,
          .attack = 0.002f, .decay_power = 1.0f, .volume = 0.6f,
          .filter_start = 1.0f, .filter_end = 1.0f } } },
    [SFX_BULLET_CLASH] = { .layer_count = 2, .layers = {
        { .wave = WAVE_TRIANGLE, .freq_start = 2200, .freq_end = 3000, .duration = 0.07f,
          .attack = 0.001f, .decay_power = 1.0f, .volume = 0.25f,
          .filter_start = 1.0f, .filter_end = 1.0f },
        { .wave = WAVE_NOISE, .freq_start = 6000, .freq_end = 3000, .duration = 0.05f,
          .attack = 0.001f, .decay_power = 2.0f, .volume = 0.12f,
          .filter_start = 0.7f, .filter_end = 0.5f } } },
    [SFX_GROUND_FIZZLE] = { .layer_count = 1, .layers = {
        { .wave = WAVE_NOISE, .freq_start = 3000, .freq_end = 800, .duration = 0.12f,
          .attack = 0.002f, .decay_power = 1.5f, .volume = 0.10f,
          .filter_start = 0.5f, .filter_end = 0.3f } } },
    /* M12: the three-note rise, over a filtered noise whoosh that opens and
     * closes like the warp jump the stars make at the same moment. */
    [SFX_WAVE_START] = { .layer_count = 2, .layers = {
        { .wave = WAVE_TRIANGLE, .freq_start = 220, .freq_end = 220, .duration = 0.6f,
          .attack = 0.005f, .decay_power = 0.7f, .volume = 0.35f,
          .filter_start = 1.0f, .filter_end = 1.0f, .steps = 3, .step_ratio = 1.5f },
        { .wave = WAVE_NOISE, .freq_start = 3000, .freq_end = 600, .duration = 1.4f,
          .attack = 0.45f, .decay_power = 1.4f, .volume = 0.10f,
          .filter_start = 0.08f, .filter_end = 0.5f } } },
    [SFX_WAVE_CLEAR] = { .layer_count = 1, .layers = {
        { .wave = WAVE_SQUARE, .freq_start = 523, .freq_end = 523, .duration = 0.5f,
          .attack = 0.003f, .decay_power = 0.6f, .volume = 0.22f, .duty = 0.5f,
          .filter_start = 0.5f, .filter_end = 0.5f, .steps = 4, .step_ratio = 1.26f } } },
    /* UI: a short, soft blip for moving and a two-note rise for confirming. */
    [SFX_MENU_MOVE] = { .layer_count = 1, .layers = {
        { .wave = WAVE_SQUARE, .freq_start = 880, .freq_end = 880, .duration = 0.045f,
          .attack = 0.002f, .decay_power = 1.0f, .volume = 0.12f, .duty = 0.25f,
          .filter_start = 0.4f, .filter_end = 0.4f } } },
    [SFX_MENU_SELECT] = { .layer_count = 1, .layers = {
        { .wave = WAVE_SQUARE, .freq_start = 660, .freq_end = 660, .duration = 0.14f,
          .attack = 0.002f, .decay_power = 0.8f, .volume = 0.16f, .duty = 0.5f,
          .filter_start = 0.45f, .filter_end = 0.45f, .steps = 2, .step_ratio = 1.5f } } },
    /* Achievement: a bright rising arpeggio (4 notes, each a major third up
     * = x1.26) over a softer triangle an octave below, held a little. */
    [SFX_ACHIEVEMENT] = { .layer_count = 2, .layers = {
        { .wave = WAVE_SQUARE, .freq_start = 784, .freq_end = 784, .duration = 0.72f,
          .attack = 0.003f, .decay_power = 0.5f, .volume = 0.17f, .duty = 0.25f,
          .filter_start = 0.5f, .filter_end = 0.35f, .steps = 4, .step_ratio = 1.26f },
        { .wave = WAVE_TRIANGLE, .freq_start = 392, .freq_end = 392, .duration = 0.72f,
          .attack = 0.003f, .decay_power = 0.7f, .volume = 0.22f,
          .filter_start = 1.0f, .filter_end = 1.0f, .steps = 4, .step_ratio = 1.26f } } },
    /* Shield hit: a short metallic "ting" (high triangle, slight upward
     * bend) with a click of noise on top. */
    [SFX_SHIELD_HIT] = { .layer_count = 2, .layers = {
        { .wave = WAVE_TRIANGLE, .freq_start = 1500, .freq_end = 1800, .duration = 0.14f,
          .attack = 0.001f, .decay_power = 2.2f, .volume = 0.28f,
          .filter_start = 1.0f, .filter_end = 1.0f },
        { .wave = WAVE_NOISE, .freq_start = 8000, .freq_end = 5000, .duration = 0.03f,
          .attack = 0.001f, .decay_power = 2.0f, .volume = 0.10f,
          .filter_start = 0.8f, .filter_end = 0.6f } } },
    /* Dive: a falling whistle, like something swooping down. */
    [SFX_DIVE] = { .layer_count = 1, .layers = {
        { .wave = WAVE_SINE, .freq_start = 1400, .freq_end = 380, .duration = 0.55f,
          .attack = 0.02f, .decay_power = 0.9f, .volume = 0.16f,
          .filter_start = 1.0f, .filter_end = 1.0f } } },
    /* Bomb drop: a short, soft downward "bloop". */
    [SFX_BOMB_DROP] = { .layer_count = 1, .layers = {
        { .wave = WAVE_SQUARE, .freq_start = 700, .freq_end = 320, .duration = 0.12f,
          .attack = 0.002f, .decay_power = 1.2f, .volume = 0.12f, .duty = 0.25f,
          .filter_start = 0.4f, .filter_end = 0.3f } } },
    /* Ground blast: a deep thump (falling sine) under a rumble of noise
     * whose filter closes as it fades, so it sounds heavy and far-reaching. */
    [SFX_BLAST] = { .layer_count = 2, .layers = {
        { .wave = WAVE_SINE, .freq_start = 140, .freq_end = 40, .duration = 0.5f,
          .attack = 0.002f, .decay_power = 1.2f, .volume = 0.5f,
          .filter_start = 1.0f, .filter_end = 1.0f },
        { .wave = WAVE_NOISE, .freq_start = 1500, .freq_end = 200, .duration = 0.45f,
          .attack = 0.002f, .decay_power = 1.4f, .volume = 0.3f,
          .filter_start = 0.6f, .filter_end = 0.15f } } },
    /* Barrier hit: a tiny electric "tsk", quiet because it happens a lot. */
    [SFX_BARRIER_HIT] = { .layer_count = 2, .layers = {
        { .wave = WAVE_SQUARE, .freq_start = 1800, .freq_end = 1200, .duration = 0.05f,
          .attack = 0.001f, .decay_power = 1.5f, .volume = 0.08f, .duty = 0.5f,
          .filter_start = 0.5f, .filter_end = 0.4f },
        { .wave = WAVE_NOISE, .freq_start = 7000, .freq_end = 4000, .duration = 0.04f,
          .attack = 0.001f, .decay_power = 2.0f, .volume = 0.08f,
          .filter_start = 0.6f, .filter_end = 0.5f } } },
    /* Barrier break: a crackle of noise falling away, with a dropping tone,
     * like a glass tube shattering. */
    [SFX_BARRIER_BREAK] = { .layer_count = 2, .layers = {
        { .wave = WAVE_NOISE, .freq_start = 4000, .freq_end = 600, .duration = 0.22f,
          .attack = 0.001f, .decay_power = 1.3f, .volume = 0.18f,
          .filter_start = 0.7f, .filter_end = 0.2f },
        { .wave = WAVE_TRIANGLE, .freq_start = 600, .freq_end = 200, .duration = 0.2f,
          .attack = 0.001f, .decay_power = 1.2f, .volume = 0.14f,
          .filter_start = 1.0f, .filter_end = 1.0f } } },
    /* Boss alarm: four falling notes (steps = 4, each x0.75 of the last) of
     * a square wave over a triangle an octave down: a warning klaxon. */
    [SFX_BOSS_ALARM] = { .layer_count = 2, .layers = {
        { .wave = WAVE_SQUARE, .freq_start = 660, .freq_end = 660, .duration = 0.9f,
          .attack = 0.005f, .decay_power = 0.4f, .volume = 0.16f, .duty = 0.5f,
          .filter_start = 0.4f, .filter_end = 0.35f, .steps = 4, .step_ratio = 0.75f },
        { .wave = WAVE_TRIANGLE, .freq_start = 330, .freq_end = 330, .duration = 0.9f,
          .attack = 0.005f, .decay_power = 0.5f, .volume = 0.2f,
          .filter_start = 1.0f, .filter_end = 1.0f, .steps = 4, .step_ratio = 0.75f } } },
    /* Boss hit: a low metallic thud. */
    [SFX_BOSS_HIT] = { .layer_count = 2, .layers = {
        { .wave = WAVE_TRIANGLE, .freq_start = 260, .freq_end = 140, .duration = 0.12f,
          .attack = 0.001f, .decay_power = 1.6f, .volume = 0.32f,
          .filter_start = 1.0f, .filter_end = 1.0f },
        { .wave = WAVE_NOISE, .freq_start = 3000, .freq_end = 1200, .duration = 0.05f,
          .attack = 0.001f, .decay_power = 2.0f, .volume = 0.10f,
          .filter_start = 0.5f, .filter_end = 0.3f } } },
    /* Laser charge: a rising whine over the warning time. */
    [SFX_LASER_CHARGE] = { .layer_count = 1, .layers = {
        { .wave = WAVE_SAW, .freq_start = 200, .freq_end = 1400, .duration = 0.9f,
          .attack = 0.6f, .decay_power = 0.3f, .volume = 0.12f,
          .filter_start = 0.2f, .filter_end = 0.6f } } },
    /* Laser fire: a buzzing low saw with noise, held for the beam. */
    [SFX_LASER_FIRE] = { .layer_count = 2, .layers = {
        { .wave = WAVE_SAW, .freq_start = 110, .freq_end = 90, .duration = 0.6f,
          .attack = 0.005f, .decay_power = 0.6f, .volume = 0.28f,
          .filter_start = 0.6f, .filter_end = 0.3f },
        { .wave = WAVE_NOISE, .freq_start = 5000, .freq_end = 2000, .duration = 0.6f,
          .attack = 0.005f, .decay_power = 0.8f, .volume = 0.14f,
          .filter_start = 0.5f, .filter_end = 0.25f } } },
    /* M9 power-ups. A drop is a quiet "ting-ting" (a fifth up), so the
     * player notices a capsule without it being a big moment. */
    [SFX_PICKUP_DROP] = { .layer_count = 1, .layers = {
        { .wave = WAVE_TRIANGLE, .freq_start = 1175, .freq_end = 1175, .duration = 0.22f,
          .attack = 0.002f, .decay_power = 1.2f, .volume = 0.22f,
          .filter_start = 1.0f, .filter_end = 1.0f, .steps = 2, .step_ratio = 1.5f } } },
    /* Caught: six quick notes climbing a whole tone each (x1.122), with a
     * square on top and a triangle an octave down for body. */
    [SFX_POWERUP] = { .layer_count = 2, .layers = {
        { .wave = WAVE_SQUARE, .freq_start = 523, .freq_end = 523, .duration = 0.36f,
          .attack = 0.002f, .decay_power = 0.6f, .volume = 0.16f, .duty = 0.25f,
          .filter_start = 0.55f, .filter_end = 0.45f, .steps = 6, .step_ratio = 1.122f },
        { .wave = WAVE_TRIANGLE, .freq_start = 262, .freq_end = 262, .duration = 0.36f,
          .attack = 0.002f, .decay_power = 0.8f, .volume = 0.2f,
          .filter_start = 1.0f, .filter_end = 1.0f, .steps = 6, .step_ratio = 1.122f } } },
    /* Ran out: two notes going DOWN (step ratio below 1), soft and short. */
    [SFX_POWER_DOWN] = { .layer_count = 1, .layers = {
        { .wave = WAVE_SQUARE, .freq_start = 660, .freq_end = 660, .duration = 0.3f,
          .attack = 0.003f, .decay_power = 0.9f, .volume = 0.15f, .duty = 0.5f,
          .filter_start = 0.4f, .filter_end = 0.3f, .steps = 2, .step_ratio = 0.667f } } },
    /* Laser: a fast downward sweep from very high, sine plus a little noise. */
    [SFX_PLAYER_LASER] = { .layer_count = 2, .layers = {
        { .wave = WAVE_SINE, .freq_start = 3200, .freq_end = 500, .duration = 0.14f,
          .attack = 0.001f, .decay_power = 1.3f, .volume = 0.30f,
          .filter_start = 1.0f, .filter_end = 1.0f },
        { .wave = WAVE_NOISE, .freq_start = 8000, .freq_end = 3000, .duration = 0.06f,
          .attack = 0.001f, .decay_power = 2.0f, .volume = 0.08f,
          .filter_start = 0.6f, .filter_end = 0.4f } } },
    /* M9 stage 2: specials. */
    [SFX_SPECIAL_USE] = { .layer_count = 2, .layers = {
        { .wave = WAVE_NOISE, .freq_start = 800, .freq_end = 6000, .duration = 0.35f,
          .attack = 0.05f, .decay_power = 1.2f, .volume = 0.18f,
          .filter_start = 0.2f, .filter_end = 0.7f },
        { .wave = WAVE_TRIANGLE, .freq_start = 660, .freq_end = 660, .duration = 0.4f,
          .attack = 0.002f, .decay_power = 0.7f, .volume = 0.22f,
          .filter_start = 1.0f, .filter_end = 1.0f, .steps = 3, .step_ratio = 1.335f } } },
    [SFX_SMART_BOMB] = { .layer_count = 2, .layers = {
        { .wave = WAVE_NOISE, .freq_start = 2500, .freq_end = 40, .duration = 1.8f,
          .attack = 0.002f, .decay_power = 1.1f, .volume = 0.7f,
          .filter_start = 0.9f, .filter_end = 0.04f },
        { .wave = WAVE_SINE, .freq_start = 120, .freq_end = 25, .duration = 1.4f,
          .attack = 0.002f, .decay_power = 0.9f, .volume = 0.7f,
          .filter_start = 1.0f, .filter_end = 1.0f } } },
    [SFX_SLOWMO] = { .layer_count = 1, .layers = {
        { .wave = WAVE_SAW, .freq_start = 900, .freq_end = 90, .duration = 0.9f,
          .attack = 0.01f, .decay_power = 0.8f, .volume = 0.22f,
          .filter_start = 0.5f, .filter_end = 0.15f } } },
    [SFX_SHIELD_BREAK] = { .layer_count = 2, .layers = {
        { .wave = WAVE_NOISE, .freq_start = 9000, .freq_end = 2500, .duration = 0.3f,
          .attack = 0.001f, .decay_power = 1.6f, .volume = 0.3f,
          .filter_start = 0.9f, .filter_end = 0.5f },
        { .wave = WAVE_TRIANGLE, .freq_start = 1800, .freq_end = 600, .duration = 0.25f,
          .attack = 0.001f, .decay_power = 1.4f, .volume = 0.25f,
          .filter_start = 1.0f, .filter_end = 1.0f } } },
    [SFX_COMBO_UP] = { .layer_count = 1, .layers = {
        { .wave = WAVE_SQUARE, .freq_start = 988, .freq_end = 988, .duration = 0.12f,
          .attack = 0.002f, .decay_power = 0.8f, .volume = 0.13f, .duty = 0.25f,
          .filter_start = 0.5f, .filter_end = 0.5f, .steps = 2, .step_ratio = 1.335f } } },
    /* Extra life: eight notes up a major arpeggio-ish ladder, held at the end. */
    [SFX_EXTRA_LIFE] = { .layer_count = 2, .layers = {
        { .wave = WAVE_SQUARE, .freq_start = 523, .freq_end = 523, .duration = 0.9f,
          .attack = 0.003f, .decay_power = 0.4f, .volume = 0.17f, .duty = 0.5f,
          .filter_start = 0.5f, .filter_end = 0.4f, .steps = 8, .step_ratio = 1.19f },
        { .wave = WAVE_TRIANGLE, .freq_start = 262, .freq_end = 262, .duration = 0.9f,
          .attack = 0.003f, .decay_power = 0.5f, .volume = 0.22f,
          .filter_start = 1.0f, .filter_end = 1.0f, .steps = 4, .step_ratio = 1.26f } } },
    [SFX_MEDAL] = { .layer_count = 2, .layers = {
        { .wave = WAVE_SINE, .freq_start = 2093, .freq_end = 2093, .duration = 0.18f,
          .attack = 0.001f, .decay_power = 1.4f, .volume = 0.25f,
          .filter_start = 1.0f, .filter_end = 1.0f, .steps = 2, .step_ratio = 1.5f },
        { .wave = WAVE_NOISE, .freq_start = 9000, .freq_end = 6000, .duration = 0.05f,
          .attack = 0.001f, .decay_power = 2.0f, .volume = 0.05f,
          .filter_start = 0.8f, .filter_end = 0.6f } } },
    /* Carrier: a triangle climbing in six small steps (a semitone each, x1.06)
     * like a rising siren, over a low filtered saw for the engine hum. */
    [SFX_CARRIER] = { .layer_count = 2, .layers = {
        { .wave = WAVE_TRIANGLE, .freq_start = 440, .freq_end = 440, .duration = 1.0f,
          .attack = 0.05f, .decay_power = 0.6f, .volume = 0.2f,
          .filter_start = 1.0f, .filter_end = 1.0f, .steps = 6, .step_ratio = 1.06f },
        { .wave = WAVE_SAW, .freq_start = 80, .freq_end = 90, .duration = 1.0f,
          .attack = 0.08f, .decay_power = 0.7f, .volume = 0.14f,
          .filter_start = 0.25f, .filter_end = 0.2f } } },
    /* Teleport (M11): a sine leaping up in quick steps (x1.5 each, a fifth)
     * over a short hiss: "blink". */
    [SFX_TELEPORT] = { .layer_count = 2, .layers = {
        { .wave = WAVE_SINE, .freq_start = 520, .freq_end = 520, .duration = 0.22f,
          .attack = 0.002f, .decay_power = 1.0f, .volume = 0.16f,
          .filter_start = 1.0f, .filter_end = 1.0f, .steps = 4, .step_ratio = 1.5f },
        { .wave = WAVE_NOISE, .freq_start = 7000, .freq_end = 3000, .duration = 0.08f,
          .attack = 0.001f, .decay_power = 1.5f, .volume = 0.04f,
          .filter_start = 0.7f, .filter_end = 0.4f } } },
    /* Kamikaze (M11): a saw climbing as it winds up and goes, the filter
     * opening with it: a scream that tells you to look up. */
    [SFX_KAMIKAZE] = { .layer_count = 1, .layers = {
        { .wave = WAVE_SAW, .freq_start = 220, .freq_end = 900, .duration = 0.8f,
          .attack = 0.05f, .decay_power = 0.6f, .volume = 0.12f,
          .filter_start = 0.2f, .filter_end = 0.7f } } },
    [SFX_DENIED] = { .layer_count = 1, .layers = {
        { .wave = WAVE_SQUARE, .freq_start = 140, .freq_end = 130, .duration = 0.12f,
          .attack = 0.003f, .decay_power = 0.8f, .volume = 0.14f, .duty = 0.5f,
          .filter_start = 0.3f, .filter_end = 0.3f } } },
};

/* A tiny "xorshift" random number generator for the noise waveform. A fixed
 * starting value means every run generates exactly the same sounds. */
static Uint32 noise_next(Uint32 *state)
{
    Uint32 x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

/* Renders one layer and ADDS it into 'out' (which holds 'count' samples). */
static void render_layer(const Layer *L, int sample_rate, float *out, int count)
{
    Uint32 rng   = 0x9E3779B9u;
    float  phase = 0.0f;        /* position in the current cycle, 0..1 */
    float  noise = 0.0f;        /* current held noise value */
    float  lp    = 0.0f;        /* low-pass filter memory (its last output) */
    int    n     = (int)(L->duration * (float)sample_rate);
    if (n > count) n = count;

    for (int i = 0; i < n; i++) {
        float t = (float)i / (float)n;   /* 0..1 through the layer */

        /* Pitch: exponential slide, optionally stepped into notes. */
        float freq = L->freq_start * SDL_powf(L->freq_end / L->freq_start, t);
        if (L->steps > 1) {
            int step = (int)(t * (float)L->steps);
            freq = L->freq_start * SDL_powf(L->step_ratio, (float)step);
        }

        /* Advance the oscillator. 'phase' counts cycles; we only keep the
         * fractional part, so it always stays within 0..1. */
        float prev_phase = phase;
        phase += freq / (float)sample_rate;
        phase -= SDL_floorf(phase);

        float s = 0.0f;
        switch (L->wave) {
        case WAVE_SQUARE:   s = (phase < L->duty) ? 1.0f : -1.0f;           break;
        case WAVE_SAW:      s = 2.0f * phase - 1.0f;                        break;
        case WAVE_TRIANGLE: s = 1.0f - 4.0f * SDL_fabsf(phase - 0.5f);      break;
        case WAVE_SINE:     s = SDL_sinf(phase * 2.0f * SDL_PI_F);          break;
        case WAVE_NOISE:
            /* Pick a new random value once per cycle ("sample and hold"):
             * higher frequency = hissier, lower = rumblier. */
            if (phase < prev_phase) {
                noise = (float)(noise_next(&rng) & 0xFFFF) / 32767.5f - 1.0f;
            }
            s = noise;
            break;
        }

        /* One-pole low-pass filter: move only part of the way towards the
         * new sample each step, which smooths out the harsh high tones. */
        float k = L->filter_start + (L->filter_end - L->filter_start) * t;
        lp += k * (s - lp);

        /* Volume envelope: quick fade-in, then the decay curve. */
        float tsec = (float)i / (float)sample_rate;
        float env  = SDL_powf(1.0f - t, L->decay_power);
        if (L->attack > 0.0f && tsec < L->attack) {
            env *= tsec / L->attack;
        }
        out[i] += lp * env * L->volume;
    }
}

bool sfx_generate(SfxId id, int sample_rate, float **out_samples, int *out_count)
{
    const SfxDef *def = &SFX_DEFS[id];

    /* The sound is as long as its longest layer. */
    float longest = 0.0f;
    for (int l = 0; l < def->layer_count; l++) {
        longest = SDL_max(longest, def->layers[l].duration);
    }
    int count = (int)(longest * (float)sample_rate);
    if (count <= 0) {
        return false;
    }

    /* SDL_calloc allocates 'count' floats and sets every byte to zero, so
     * the layers can simply be ADDED in. This runs at start-up only, never
     * during gameplay. */
    float *samples = SDL_calloc((size_t)count, sizeof *samples);
    if (samples == NULL) {
        return false;
    }
    for (int l = 0; l < def->layer_count; l++) {
        render_layer(&def->layers[l], sample_rate, samples, count);
    }
    /* Make sure layers adding up can never go past full scale. */
    for (int i = 0; i < count; i++) {
        samples[i] = SDL_clamp(samples[i], -1.0f, 1.0f);
    }

    *out_samples = samples;   /* hand ownership to the caller */
    *out_count   = count;
    return true;
}

const char *sfx_name(SfxId id)
{
    static const char *const NAMES[SFX_COUNT] = {
        [SFX_PLAYER_SHOT]    = "player_shot",
        [SFX_ENEMY_SHOT]     = "enemy_shot",
        [SFX_ENEMY_EXPLODE]  = "enemy_explode",
        [SFX_PLAYER_EXPLODE] = "player_explode",
        [SFX_BULLET_CLASH]   = "bullet_clash",
        [SFX_GROUND_FIZZLE]  = "ground_fizzle",
        [SFX_WAVE_START]     = "wave_start",
        [SFX_WAVE_CLEAR]     = "wave_clear",
        [SFX_MENU_MOVE]      = "menu_move",
        [SFX_MENU_SELECT]    = "menu_select",
        [SFX_ACHIEVEMENT]    = "achievement",
        [SFX_SHIELD_HIT]     = "shield_hit",
        [SFX_DIVE]           = "dive",
        [SFX_BOMB_DROP]      = "bomb_drop",
        [SFX_BLAST]          = "blast",
        [SFX_BARRIER_HIT]    = "barrier_hit",
        [SFX_BARRIER_BREAK]  = "barrier_break",
        [SFX_BOSS_ALARM]     = "boss_alarm",
        [SFX_BOSS_HIT]       = "boss_hit",
        [SFX_LASER_CHARGE]   = "laser_charge",
        [SFX_LASER_FIRE]     = "laser_fire",
        [SFX_PICKUP_DROP]    = "pickup_drop",
        [SFX_POWERUP]        = "powerup",
        [SFX_POWER_DOWN]     = "power_down",
        [SFX_PLAYER_LASER]   = "player_laser",
        [SFX_SPECIAL_USE]    = "special_use",
        [SFX_SMART_BOMB]     = "smart_bomb",
        [SFX_SLOWMO]         = "slowmo",
        [SFX_SHIELD_BREAK]   = "shield_break",
        [SFX_DENIED]         = "denied",
        [SFX_COMBO_UP]       = "combo_up",
        [SFX_EXTRA_LIFE]     = "extra_life",
        [SFX_MEDAL]          = "medal",
        [SFX_CARRIER]        = "carrier",
        [SFX_TELEPORT]       = "teleport",
        [SFX_KAMIKAZE]       = "kamikaze",
    };
    return (id >= 0 && id < SFX_COUNT) ? NAMES[id] : "unknown";
}

bool sfx_important(SfxId id)
{
    switch (id) {
    case SFX_SMART_BOMB: case SFX_PLAYER_EXPLODE: case SFX_EXTRA_LIFE: case SFX_ACHIEVEMENT:
        return true;
    default:
        return false;
    }
}
