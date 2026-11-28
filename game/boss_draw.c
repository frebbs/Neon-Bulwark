/* =============================================================================
 * game/boss_draw.c: drawing the bosses (rules are in boss.c)
 *
 * Every boss is drawn in layers: beams first (so the ship covers the beam's
 * root), then the hull (its generated sprite, or a vector outline), then
 * what shows STATE and so must be drawn in code: the parts (turrets, bays,
 * pods, alive or wrecked), the Bastion's turning shield and the core, whose
 * colour shows the phase. Takes a 'const Boss *': drawing never changes it.
 *
 * M16 (the tuning file): the hull outlines, part shapes and glow sizes are drawing coordinates. These numbers are ART, not tuning, so they
 * stay here rather than in data/tuning.cfg (shapes and
 * synth sounds are designed, not balanced).
 * ============================================================================= */

#include "game/boss.h"
#include "game/boss_internal.h"   /* boss_aim_dir (M14: was a copy here) */

#include "render/neon.h"
#include "core/tuning.h"   /* tune.*: the gameplay numbers (M15) */

static const Color DEAD_COLOR = { 0.35f, 0.25f, 0.4f, 0.8f };   /* a destroyed part */
static const Color WHITE      = { 2.0f, 2.0f, 2.0f, 1.0f };
static const Color CORE_COLORS[4] = {
    { 0.0f, 0.0f, 0.0f, 0.0f },
    { 0.2f, 1.0f, 1.0f, 1.0f },   /* phase 1: cyan */
    { 1.0f, 0.9f, 0.2f, 1.0f },   /* phase 2: yellow */
    { 1.0f, 0.2f, 0.25f, 1.0f },  /* phase 3: red */
};

/* Fills 'out' with 'count' points on an ellipse (rx, ry) round (0, 0),
 * starting at angle 'start', for neon_poly. A circle is rx == ry. */
static void ellipse_points(Vec2 *out, int count, float rx, float ry, float start)
{
    for (int i = 0; i < count; i++) {
        float a = start + (float)i * 2.0f * SDL_PI_F / (float)count;
        out[i] = vec2(rx * SDL_cosf(a), ry * SDL_sinf(a));
    }
}

/* Draws a closed outline from a table of points ('n' of them, at most 48)
 * at 'p', the points scaled by 'k' (the boss type's size). The scaled copy
 * lives in a local array: the table itself is read-only. */
static void outline(Renderer *r, const Vec2 *pts, int n, Vec2 p, float k, float width, Color c)
{
    Vec2 scaled[48];
    n = SDL_min(n, 48);
    for (int i = 0; i < n; i++) scaled[i] = vec2_scale(pts[i], k);
    neon_poly(r, scaled, n, p, width, c);
}

/* A point of a vector hull: (dx, dy) from the hull's centre 'p', scaled by
 * 'k'. A macro (not a function) because it uses the caller's p and k.
 * Careful with macro parameter names: a parameter called 'x' would also
 * replace the 'x' in 'p.x' (the preprocessor swaps WORDS, it doesn't know
 * C), so they are 'dx' and 'dy'. */
#define P(dx, dy) vec2(p.x + k * (dx), p.y + k * (dy))

static Color faint(Color c, float a)
{
    c.a *= a;
    return c;
}

/* ---------------------------------------------------------------------------
 * Vector hulls (used in vector mode, or when a sprite is missing). Each is
 * drawn round the hull's centre 'p' and roughly matches its sprite, so the
 * parts and core sit in the same places either way.
 * --------------------------------------------------------------------------- */

static void hull_warden(Renderer *r, Vec2 p, float k, Color c, float t)
{
    (void)t;
    static const Vec2 HULL[] = {
        { -190.0f, -30.0f }, { -120.0f, -60.0f }, { 120.0f, -60.0f }, { 190.0f, -30.0f },
        {  200.0f,  10.0f }, {  150.0f,  60.0f }, {  60.0f,  55.0f }, {  30.0f,  75.0f },
        {  -30.0f,  75.0f }, {  -60.0f,  55.0f }, { -150.0f, 60.0f }, { -200.0f, 10.0f },
    };
    enum { N = sizeof HULL / sizeof HULL[0] };   /* number of points: array size / one element */
    outline(r, HULL, N, p, k, 4.0f, c);
    Color inner = faint(c, 0.55f);
    neon_line(r, P(-120.0f, -35.0f), P(120.0f, -35.0f), 2.0f, inner);
    neon_line(r, P(-120.0f, -35.0f), P(-60.0f, 40.0f), 2.0f, inner);
    neon_line(r, P(120.0f, -35.0f), P(60.0f, 40.0f), 2.0f, inner);
    neon_line(r, P(-190.0f, -5.0f), P(-120.0f, -5.0f), 2.0f, inner);
    neon_line(r, P(120.0f, -5.0f), P(190.0f, -5.0f), 2.0f, inner);
}

static void hull_hive(Renderer *r, Vec2 p, float k, Color c, float t)
{
    /* A wide saucer deck with a dome on top and rows of hangar lights. */
    static const Vec2 DECK[] = {
        { -300.0f, 10.0f }, { -230.0f, -40.0f }, { -90.0f, -62.0f }, { 90.0f, -62.0f },
        {  230.0f, -40.0f }, { 300.0f, 10.0f }, { 230.0f, 70.0f }, { 120.0f, 112.0f },
        { -120.0f, 112.0f }, { -230.0f, 70.0f },
    };
    enum { N = sizeof DECK / sizeof DECK[0] };
    outline(r, DECK, N, p, k, 4.0f, c);
    Vec2 dome[14];
    ellipse_points(dome, 14, 80.0f, 34.0f, 0.0f);
    outline(r, dome, 14, P(0.0f, -62.0f), k, 2.5f, faint(c, 0.8f));
    neon_line(r, P(-280.0f, 10.0f), P(280.0f, 10.0f), 2.0f, faint(c, 0.5f));
    /* Blinking lights along the deck: each blinks on its own beat. */
    for (int i = 0; i < 10; i++) {
        float x = -225.0f + 50.0f * (float)i;
        bool on = ((int)(t * 3.0f) + i) % 3 != 0;
        renderer_rect(r, P(x, -12.0f), 8.0f, 5.0f, faint(c, on ? 1.0f : 0.3f));
    }
}

static void hull_prism(Renderer *r, Vec2 p, float k, Color c, float t)
{
    /* A tall crystal with two short arms at the core: a four-pointed cross. */
    static const Vec2 BODY[] = {
        { 0.0f, -184.0f }, { 42.0f, -125.0f }, { 42.0f, -30.0f }, { 125.0f, 10.0f },
        { 42.0f, 50.0f }, { 42.0f, 120.0f }, { 0.0f, 184.0f }, { -42.0f, 120.0f },
        { -42.0f, 50.0f }, { -125.0f, 10.0f }, { -42.0f, -30.0f }, { -42.0f, -125.0f },
    };
    enum { N = sizeof BODY / sizeof BODY[0] };
    outline(r, BODY, N, p, k, 4.0f, c);
    /* Facet lines that shimmer. */
    Color facet = faint(c, 0.4f + 0.25f * SDL_sinf(t * 3.0f));
    neon_line(r, P(0.0f, -184.0f), P(0.0f, -30.0f), 2.0f, facet);
    neon_line(r, P(0.0f, 50.0f), P(0.0f, 184.0f), 2.0f, facet);
    neon_line(r, P(-42.0f, -125.0f), P(20.0f, -60.0f), 2.0f, facet);
    neon_line(r, P(42.0f, 120.0f), P(-20.0f, 60.0f), 2.0f, facet);
}

static void hull_helix(Renderer *r, Vec2 p, float k, Color c, float t)
{
    /* A turbine ring: outer and inner circles with curved blades between
     * them that turn (each blade is two lines with a bend). */
    enum { RING_N = 40, BLADES = 14 };
    Vec2 ring[RING_N];
    ellipse_points(ring, RING_N, 160.0f, 160.0f, 0.0f);
    outline(r, ring, RING_N, p, k, 4.0f, c);
    ellipse_points(ring, RING_N, 62.0f, 62.0f, 0.0f);
    outline(r, ring, RING_N, p, k, 3.0f, c);
    Color blade = faint(c, 0.75f);
    for (int i = 0; i < BLADES; i++) {
        float a = (float)i * 2.0f * SDL_PI_F / (float)BLADES + t * 0.6f;
        Vec2 a0 = vec2(p.x + k * 66.0f * SDL_cosf(a), p.y + k * 66.0f * SDL_sinf(a));
        Vec2 a1 = vec2(p.x + k * 110.0f * SDL_cosf(a + 0.25f), p.y + k * 110.0f * SDL_sinf(a + 0.25f));
        Vec2 a2 = vec2(p.x + k * 154.0f * SDL_cosf(a + 0.35f), p.y + k * 154.0f * SDL_sinf(a + 0.35f));
        neon_line(r, a0, a1, 2.5f, blade);
        neon_line(r, a1, a2, 2.5f, blade);
    }
    /* Struts out to the side pods. */
    neon_line(r, P(-160.0f, -20.0f), P(-195.0f, -20.0f), 3.0f, c);
    neon_line(r, P(-160.0f, 20.0f), P(-195.0f, 20.0f), 3.0f, c);
    neon_line(r, P(160.0f, -20.0f), P(195.0f, -20.0f), 3.0f, c);
    neon_line(r, P(160.0f, 20.0f), P(195.0f, 20.0f), 3.0f, c);
}

static void hull_stinger(Renderer *r, Vec2 p, float k, Color c, float t)
{
    /* An arrowhead pointing down at the player, with swept wings. */
    static const Vec2 BODY[] = {
        { 0.0f, -150.0f }, { 35.0f, -120.0f }, { 60.0f, -40.0f }, { 165.0f, -10.0f },
        { 165.0f, 40.0f }, { 70.0f, 60.0f }, { 0.0f, 210.0f }, { -70.0f, 60.0f },
        { -165.0f, 40.0f }, { -165.0f, -10.0f }, { -60.0f, -40.0f }, { -35.0f, -120.0f },
    };
    enum { N = sizeof BODY / sizeof BODY[0] };
    outline(r, BODY, N, p, k, 4.0f, c);
    Color inner = faint(c, 0.55f);
    neon_line(r, P(0.0f, -210.0f), P(0.0f, -150.0f), 3.0f, c);   /* the sting at the back */
    neon_line(r, P(-30.0f, -100.0f), P(-20.0f, 150.0f), 2.0f, inner);
    neon_line(r, P(30.0f, -100.0f), P(20.0f, 150.0f), 2.0f, inner);
    /* Tail fins. */
    neon_line(r, P(-35.0f, -120.0f), P(-80.0f, -165.0f), 3.0f, c);
    neon_line(r, P(35.0f, -120.0f), P(80.0f, -165.0f), 3.0f, c);
    /* Engine glow flicker at the back. */
    renderer_rect(r, P(0.0f, -140.0f), 10.0f, 10.0f + 4.0f * SDL_sinf(t * 25.0f), c);
}

static void hull_bastion(Renderer *r, Vec2 p, float k, Color c, float t)
{
    (void)t;
    /* A square citadel with a tower on each corner and a ring channel in
     * the middle (the shield turns inside it). */
    static const Vec2 WALL[] = {
        { -200.0f, -120.0f }, { 200.0f, -120.0f }, { 200.0f, 120.0f }, { -200.0f, 120.0f },
    };
    outline(r, WALL, 4, p, k, 4.0f, c);
    static const Vec2 INNER[] = {
        { -160.0f, -88.0f }, { 160.0f, -88.0f }, { 160.0f, 88.0f }, { -160.0f, 88.0f },
    };
    outline(r, INNER, 4, p, k, 2.0f, faint(c, 0.5f));
    Vec2 tower[8];
    ellipse_points(tower, 8, 42.0f, 36.0f, SDL_PI_F / 8.0f);
    const Vec2 corners[4] = { { -200.0f, -120.0f }, { 200.0f, -120.0f }, { 200.0f, 120.0f }, { -200.0f, 120.0f } };
    for (int i = 0; i < 4; i++) outline(r, tower, 8, P(corners[i].x, corners[i].y), k, 3.5f, c);
    Vec2 channel[32];
    ellipse_points(channel, 32, 92.0f, 54.0f, 0.0f);
    outline(r, channel, 32, P(-1.0f, -4.0f), k, 2.5f, faint(c, 0.8f));
}

/* ---------------------------------------------------------------------------
 * Parts, shield, core
 * --------------------------------------------------------------------------- */

/* The unit vector for an angle from straight down (positive towards +x). */
static void draw_part(Renderer *r, BossPartKind kind, Vec2 p, float k, float aim, Color c, bool alive, float t)
{
    enum { N = 20 };
    Vec2 pts[N];
    switch (kind) {
    case PART_TURRET:   /* a round gun pod with a barrel turned to its aim */
        ellipse_points(pts, N, 18.0f, 18.0f, 0.0f);
        outline(r, pts, N, p, k, 3.0f, c);
        if (alive) {
            Vec2 d = boss_aim_dir(aim);
            renderer_rect(r, p, 8.0f, 8.0f, c);
            neon_line(r, vec2_add(p, vec2_scale(d, 18.0f * k)), vec2_add(p, vec2_scale(d, 34.0f * k)), 5.0f, c);
        }
        break;
    case PART_BAY:      /* a hexagonal hangar mouth with a glowing inside */
        ellipse_points(pts, 6, 30.0f, 24.0f, 0.0f);
        outline(r, pts, 6, p, k, 3.0f, c);
        if (alive) {
            Color glow = c;
            glow.a = 0.35f + 0.2f * SDL_sinf(t * 4.0f);
            renderer_glow(r, p, 26.0f * k, glow);
        }
        break;
    case PART_POD:      /* a round emitter with a pulsing centre */
        ellipse_points(pts, N, 17.0f, 17.0f, 0.0f);
        outline(r, pts, N, p, k, 3.0f, c);
        if (alive) {
            float s = 7.0f + 2.0f * SDL_sinf(t * 6.0f);
            renderer_rect(r, p, s, s, c);
        }
        break;
    }
    if (!alive) {   /* wrecked: a crack across it */
        neon_line(r, P(-13.0f, -13.0f), P(13.0f, 13.0f), 2.0f, c);
    }
}

/* The Bastion's shield: an ellipse of segments, the solid ones drawn, the
 * whole ring turned by shield_angle. Each segment is a short curve (3 lines). */
static void draw_shield(Renderer *r, const Boss *b, Vec2 core, float k, Color c)
{
    const float rx = BOSS_SHIELD_RX * k, ry = BOSS_SHIELD_RY * k;
    Color seg = c;
    seg.a = 0.8f + 0.2f * SDL_sinf(b->time * 5.0f);
    const float step = 2.0f * SDL_PI_F / (float)BOSS_SHIELD_SEGMENTS;
    for (int i = 0; i < BOSS_SHIELD_SEGMENTS; i++) {
        if (!boss_shield_solid(i)) continue;
        float a0 = b->shield_angle + (float)i * step + 0.06f;
        for (int j = 0; j < 3; j++) {
            float u = a0 + (step - 0.12f) * (float)j / 3.0f;
            float v = a0 + (step - 0.12f) * (float)(j + 1) / 3.0f;
            neon_line(r, vec2(core.x + rx * SDL_cosf(u), core.y + ry * SDL_sinf(u)),
                         vec2(core.x + rx * SDL_cosf(v), core.y + ry * SDL_sinf(v)), 4.0f, seg);
        }
    }
}

static void draw_core(Renderer *r, const Boss *b, Vec2 cp, float radius)
{
    Color cc = CORE_COLORS[SDL_clamp(b->phase, 1, 3)];
    if (b->flash > 0.0f) cc = r->style.reduce_flashing ? color_scale(cc, 1.3f) : WHITE;
    float pulse = 1.0f + 0.12f * SDL_sinf(b->time * (3.0f + 2.0f * (float)b->phase));
    enum { CORE_N = 24 };
    Vec2 orb[CORE_N], inner[CORE_N];
    ellipse_points(orb, CORE_N, radius * pulse, radius * pulse, 0.0f);
    ellipse_points(inner, CORE_N, radius * 0.46f * pulse, radius * 0.46f * pulse, 0.0f);
    Color glow = cc;
    glow.a = 0.5f;
    renderer_glow(r, cp, radius * 1.8f * pulse, glow);
    neon_poly(r, orb, CORE_N, cp, 4.0f, cc);
    neon_poly(r, inner, CORE_N, cp, 2.5f, color_scale(cc, 1.5f));
}

/* ---------------------------------------------------------------------------
 * Beams
 * --------------------------------------------------------------------------- */

static void draw_warden_laser(const Boss *b, Renderer *r, float top, float ground_y)
{
    float hw = tune.boss_laser_width * 0.5f;
    if (b->laser == LASER_WARNING) {
        /* A thin flickering line and a mark on the ground: "it fires HERE". */
        bool on = r->style.reduce_flashing || ((int)(b->laser_timer * 16.0f) % 2) == 0;
        Color warn = { 1.0f, 0.15f, 0.2f, on ? 0.9f : 0.4f };
        if (r->style.colour_aid) warn = color_with_alpha(NEON_AID_DANGER, warn.a);
        neon_warning_line(r, vec2(b->laser_x, top), vec2(b->laser_x, ground_y), 2.0f, warn);
        neon_line(r, vec2(b->laser_x - hw, ground_y + 10.0f), vec2(b->laser_x + hw, ground_y + 10.0f), 3.0f, warn);
    } else {
        Color edge = { 2.2f, 0.3f, 0.4f, 1.0f };
        Color fill = { 1.6f, 0.4f, 0.5f, 0.55f };
        Color core = { 2.5f, 2.0f, 2.0f, 1.0f };
        if (r->style.reduce_flashing) core = color_scale(core, 0.55f);   /* no white-hot centre */
        float mid = (top + ground_y) * 0.5f, h = ground_y - top;
        renderer_rect(r, vec2(b->laser_x, mid), tune.boss_laser_width, h, fill);
        renderer_rect(r, vec2(b->laser_x, mid), tune.boss_laser_width * 0.3f, h, core);
        neon_line(r, vec2(b->laser_x - hw, top), vec2(b->laser_x - hw, ground_y), 3.0f, edge);
        neon_line(r, vec2(b->laser_x + hw, top), vec2(b->laser_x + hw, ground_y), 3.0f, edge);
    }
}

/* The Prism's beam: from its tip along beam_angle, 'reach' units long
 * (it stops at the first wall in its way). */
static void draw_prism_beam(const Boss *b, Renderer *r, Vec2 origin, float reach, float ground_y)
{
    if (b->laser == LASER_WARNING) {
        /* Where the sweep will start, and an arrow-ish tick showing which way it goes. */
        Vec2 d = boss_aim_dir(b->beam_from);
        float len = (ground_y - origin.y) / SDL_max(d.y, 0.2f);
        bool on = r->style.reduce_flashing || ((int)(b->laser_timer * 16.0f) % 2) == 0;
        Color warn = { 0.4f, 1.0f, 1.2f, on ? 0.9f : 0.35f };
        if (r->style.colour_aid) warn = color_with_alpha(NEON_AID_DANGER, warn.a);
        neon_warning_line(r, origin, vec2_add(origin, vec2_scale(d, len)), 2.0f, warn);
        Vec2 d2 = boss_aim_dir(b->beam_from + (b->beam_to - b->beam_from) * 0.12f);
        neon_line(r, origin, vec2_add(origin, vec2_scale(d2, len * 0.5f)), 1.5f, faint(warn, 0.6f));
        return;
    }
    Vec2 d   = boss_aim_dir(b->beam_angle);
    Vec2 end = vec2_add(origin, vec2_scale(d, reach));
    Color fill = { 0.6f, 1.6f, 1.8f, 0.6f };
    Color core = { 2.0f, 2.5f, 2.5f, 1.0f };
    if (r->style.reduce_flashing) core = color_scale(core, 0.55f);
    renderer_line(r, origin, end, tune.boss_beam_width, fill);
    renderer_line(r, origin, end, tune.boss_beam_width * 0.3f, core);
    renderer_glow(r, end, 40.0f, (Color){ 0.6f, 1.6f, 1.8f, 0.7f });   /* where it hits */
}

/* ---------------------------------------------------------------------------
 * The whole boss
 * --------------------------------------------------------------------------- */

void boss_draw(const Boss *b, Renderer *r, const Texture *hull_sprite, float alpha,
               float ground_y, float beam_stop)
{
    if (b->state == BOSS_NONE) return;
    const BossTypeInfo *t = boss_type_info(b->type);
    Vec2 p = vec2_lerp(b->prev_pos, b->pos, alpha);

    /* Dying: the whole ship flickers as it breaks up. */
    /* (Reduce flashing: no flicker, the explosions around it are enough.) */
    if (b->state == BOSS_DYING && !r->style.reduce_flashing && ((int)(b->death_timer * 20.0f) % 2) == 0) {
        return;
    }

    /* Beams first, so the hull is drawn over their roots. */
    if (b->state == BOSS_FIGHTING && (b->laser == LASER_WARNING || b->laser == LASER_FIRING)) {
        float top = boss_bottom(b) - (b->pos.y - p.y);
        if (b->type == BOSS_WARDEN) draw_warden_laser(b, r, top, ground_y);
        if (b->type == BOSS_PRISM)  draw_prism_beam(b, r, vec2(p.x, top), beam_stop, ground_y);
    }

    if (hull_sprite != NULL) {
        /* Keep the image's proportions; x1.3 makes its lines bloom like the
         * vector outlines (the same trick as the enemy sprites). */
        float h = t->sprite_width * (float)hull_sprite->height / (float)hull_sprite->width;
        renderer_sprite(r, hull_sprite, p, t->sprite_width, h, 0.0f, (Color){ 1.3f, 1.3f, 1.3f, 1.0f });
    } else {
        /* A table of function pointers, one per type: calling HULLS[type]
         * picks the right drawing function without a switch. */
        typedef void (*HullFn)(Renderer *, Vec2, float, Color, float);
        static const HullFn HULLS[BOSS_TYPE_COUNT] = {
            [BOSS_WARDEN] = hull_warden, [BOSS_HIVE] = hull_hive, [BOSS_PRISM] = hull_prism,
            [BOSS_HELIX] = hull_helix, [BOSS_STINGER] = hull_stinger, [BOSS_BASTION] = hull_bastion,
        };
        HULLS[b->type](r, p, t->scale, t->hull_color, b->time);
    }

    for (int i = 0; i < t->part_count; i++) {
        bool alive = b->turret_hp[i] > 0;
        Color c = !alive ? DEAD_COLOR : t->part_color;
        if (alive && b->turret_flash[i] > 0.0f) c = r->style.reduce_flashing ? color_scale(c, 1.3f) : WHITE;
        draw_part(r, t->part_kind, vec2_add(p, t->part_offset[i]), t->scale, b->turret_aim[i], c, alive, b->time);
    }

    Vec2 cp = vec2_add(p, t->core_offset);
    if (b->type == BOSS_BASTION) draw_shield(r, b, cp, t->scale, t->part_color);
    draw_core(r, b, cp, t->core_radius);
}
