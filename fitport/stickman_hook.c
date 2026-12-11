/* SPDX-License-Identifier: MIT
 * Hook Run: a compact native swinging-platformer for Samsung Galaxy Fit3.
 * Native LVGL scene with compact indexed-4 bitmap sprites and fixed-point physics.
 */
#include "ui.h"
#include "generated_assets.h"
typedef short i16;

#define MAX_HOOK_SPRITES 25
#define MAX_PLATFORM_SPRITES 40
#define ROPE_MAX_LENGTH 1536
#define ROPE_THICKNESS 4
#define SAVE_PATH "/user/hookrun.sav"
#define SAVE_MAGIC 0x50564c32u
#define GRAVITY SCREEN_H
#define PLAYER_RADIUS 9
#define PLAYER_HALF_HEIGHT 20
#define FAIL_RESTART_MS 850
#define EV_RELEASED 8
#define POSE_SPAWN 0
#define POSE_HOOKED0 1
#define POSE_HOOKED1 2
#define POSE_HOOKED2 3
#define POSE_BALL 4
#define POSE_VICTORY 5
#define CAMERA_ANCHOR (SCREEN_W / 2)
#define TIMER_PERIOD 33
#define HOOKRUN_IMG_SET_ZOOM(o,z) F(0x2c290f4c, void, (lv_obj_t *, u16))(o, z)
#define HOOKRUN_IMG_SET_PIVOT(o,x,y) F(0x2c290e60, void, (lv_obj_t *, i32, i32))(o, x, y)
#define HOOKRUN_IMG_SET_ANGLE(o,a) F(0x2c290d68, void, (lv_obj_t *, u16))(o, (u16)(a))
#define PHASE_PLAY 0
#define PHASE_WON 1
#define PHASE_FAILED 2

typedef struct { i16 x, y; } HookPoint;
typedef struct __attribute__((packed)) {
    i16 x, y;
    u8 w, h, rotation, bounce, bounce_angle;
} BumperSpec;
typedef struct {
    i16 spawn_x, spawn_y, finish_x;
    u16 hook_offset, bumper_offset;
    u8 hook_count, bumper_count, source_id;
} PartDef;
#include "generated_level_parts.h"

typedef struct {
    i16 start_x, start_y, goal_x, goal_y;
    u16 hook_count, platform_count;
    u8 background_id, reserved;
    HookPoint hooks[MAX_LEVEL_HOOKS];
    BumperSpec platforms[MAX_LEVEL_BUMPERS];
} LevelSpec;
typedef struct { u32 magic, level_number, level_seed; } ProgressFile;

typedef struct {
    lv_obj_t *field, *game_root, *menu_root;
    lv_obj_t *menu_background, *menu_hook, *menu_stickman, *play_button;
    lv_obj_t *platforms[MAX_PLATFORM_SPRITES];
    lv_obj_t *hooks[MAX_HOOK_SPRITES];
    lv_obj_t *hooks_near[MAX_HOOK_SPRITES];
    lv_obj_t *hooks_active[MAX_HOOK_SPRITES];
    lv_obj_t *rope_sprite;
    Icon rope_image;
    u8 rope_data[64 + ((ROPE_MAX_LENGTH + 1) / 2) * ROPE_THICKNESS];
    i32 hook_draw_indices[MAX_HOOK_SPRITES];
    i32 rope_draw_length, rope_draw_angle, nearest_hook;
    u16 near_zoom;
    lv_obj_t *background_sprite, *finish_line_sprite;
    lv_obj_t *player_sprite, *goal_sprite;
    lv_obj_t *score_images[4];
    lv_obj_t *level_label, *status_label;
    lv_obj_t *restart_button, *next_button, *next_label;
    lv_timer_t *timer;
    char level_text[TXT_MAX], status_text[TXT_MAX], next_text[TXT_MAX];
    i32 x, y, vx, vy;
    i32 theta_q8, omega_q8, rope_radius_q8, hook_pull_ms;
    i32 camera_x, last_tick, level, hook_index;
    u32 failed_at, rng_state, level_seed;
    LevelSpec current_level;
    u8 held, phase, shown_phase, player_pose, ignore_next_collision, in_menu;
} HookRun;

/* Quarter-wave sine table in Q15. No libm or floating-point helpers on watch. */
static const i16 SIN_Q15[65] = {
    0,804,1608,2410,3212,4011,4808,5602,6393,7179,7962,8739,9512,
    10278,11039,11793,12539,13279,14010,14732,15446,16151,16846,
    17530,18204,18868,19519,20159,20787,21403,22005,22594,23170,
    23731,24279,24811,25329,25832,26319,26790,27245,27683,28105,
    28510,28898,29268,29621,29956,30273,30571,30852,31113,31356,
    31580,31785,31971,32137,32285,32412,32521,32609,32678,32728,
    32757,32767
};

static i32 sin_q15(i32 angle) {
    i32 a = angle & 255;
    i32 quadrant = a >> 6;
    i32 offset = a & 63;
    if (quadrant == 0) return SIN_Q15[offset];
    if (quadrant == 1) return SIN_Q15[64 - offset];
    if (quadrant == 2) return -SIN_Q15[offset];
    return -SIN_Q15[64 - offset];
}
static i32 cos_q15(i32 angle) { return sin_q15(angle + 64); }
static i32 sin_turn_q15(i32 angle_q8) {
    i32 whole = angle_q8 / 256;
    i32 fraction = angle_q8 % 256;
    i32 a, b;
    if (fraction < 0) { fraction += 256; whole--; }
    a = sin_q15(whole);
    b = sin_q15(whole + 1);
    return a + ((b - a) * fraction) / 256;
}
static i32 cos_turn_q15(i32 angle_q8) {
    return sin_turn_q15(angle_q8 + (64 << 8));
}
static i32 abs_i32(i32 v) { return v < 0 ? -v : v; }

static u32 isqrt_u32(u32 value) {
    u32 result = 0, bit = 1u << 30;
    while (bit > value) bit >>= 2;
    while (bit) {
        if (value >= result + bit) {
            value -= result + bit;
            result = (result >> 1) + bit;
        } else result >>= 1;
        bit >>= 2;
    }
    return result;
}

static i32 mul_q15(i32 value, i32 fraction) {
    i32 whole = value / 32768;
    i32 remainder = value % 32768;
    return whole * fraction + remainder * fraction / 32768;
}

static i32 mul_div_i32(i32 value, i32 multiplier, i32 divisor) {
    i32 whole = value / divisor;
    i32 remainder = value % divisor;
    return whole * multiplier + (remainder * multiplier) / divisor;
}

static i32 clamp_i32(i32 v, i32 lo, i32 hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}
static i32 bumper_angle_index(const BumperSpec *p) {
    return p->rotation;
}
static void world_to_bumper(const BumperSpec *p, i32 x, i32 y, i32 *lx, i32 *ly) {
    i32 a = bumper_angle_index(p), sn = sin_q15(a), cs = cos_q15(a);
    i32 dx = x - p->x, dy = y - p->y;
    *lx = mul_q15(dx, cs) + mul_q15(dy, sn);
    *ly = -mul_q15(dx, sn) + mul_q15(dy, cs);
}
static void bumper_to_world(const BumperSpec *p, i32 x, i32 y, i32 *wx, i32 *wy) {
    i32 a = bumper_angle_index(p), sn = sin_q15(a), cs = cos_q15(a);
    *wx = p->x + mul_q15(x, cs) - mul_q15(y, sn);
    *wy = p->y + mul_q15(x, sn) + mul_q15(y, cs);
}
static i32 vector_angle_deci(i32 dx, i32 dy) {
    i32 a, best = 0, best_dot = -2147480000;
    for (a = 0; a < 256; a++) {
        i32 dot = dx * cos_q15(a) + dy * sin_q15(a);
        if (dot > best_dot) { best_dot = dot; best = a; }
    }
    return best * 3600 / 256;
}
static u32 random_next(HookRun *s) {
    u32 x = s->rng_state;
    if (!x) x = 0x6d2b79f5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->rng_state = x ? x : 0x6d2b79f5u;
    return s->rng_state;
}
static void append_part(LevelSpec *out, const PartDef *part,
                        const HookPoint *part_hooks, const BumperSpec *part_bumpers,
                        i32 x_offset) {
    i32 i;
    for (i = 0; i < part->hook_count && out->hook_count < MAX_LEVEL_HOOKS; i++) {
        HookPoint h = part_hooks[part->hook_offset + i];
        h.x = (i16)(h.x + x_offset);
        out->hooks[out->hook_count++] = h;
    }
    for (i = 0; i < part->bumper_count && out->platform_count < MAX_LEVEL_BUMPERS; i++) {
        BumperSpec b = part_bumpers[part->bumper_offset + i];
        b.x = (i16)(b.x + x_offset);
        out->platforms[out->platform_count++] = b;
    }
}
static void generate_level(HookRun *s) {
    const PartDef *start, *middle, *finish;
    LevelSpec *level = &s->current_level;
    i32 offset;
    fill8(level, 0, sizeof(*level));
    s->level_seed = s->rng_state;
    start = &START_PARTS[random_next(s) % START_PART_COUNT];
    middle = &MIDDLE_PARTS[random_next(s) % MIDDLE_PART_COUNT];
    finish = &FINISH_PARTS[random_next(s) % FINISH_PART_COUNT];

    level->start_x = start->spawn_x;
    level->start_y = start->spawn_y;
    level->goal_y = SCREEN_H / 2;
    append_part(level, start, START_HOOKS, START_BUMPERS, 0);

    offset = start->finish_x;
    append_part(level, middle, MIDDLE_HOOKS, MIDDLE_BUMPERS, offset);
    offset += middle->finish_x;
    append_part(level, finish, FINISH_HOOKS, FINISH_BUMPERS, offset);
    level->goal_x = (i16)(offset + finish->finish_x);
    level->background_id = (u8)(random_next(s) & 1u);
}
static void hide_box(lv_obj_t *o) { lv_obj_add_flag(o, FL_HIDDEN); }
static void show_image(lv_obj_t *o, i32 x, i32 y) {
    lv_obj_clear_flag(o, FL_HIDDEN);
    lv_obj_set_pos(o, x, y);
}
static void set_player_pose(HookRun *s, u8 pose) {
    const Icon *image = &HOOKRUN_PLAYER_SPAWN_IMAGE;
    if (pose == POSE_HOOKED0) image = &HOOKRUN_PLAYER_HOOKED0_IMAGE;
    else if (pose == POSE_HOOKED1) image = &HOOKRUN_PLAYER_HOOKED1_IMAGE;
    else if (pose == POSE_HOOKED2) image = &HOOKRUN_PLAYER_HOOKED2_IMAGE;
    else if (pose == POSE_BALL) image = &HOOKRUN_PLAYER_BALL_IMAGE;
    else if (pose == POSE_VICTORY) image = &HOOKRUN_PLAYER_VICTORY_IMAGE;
    if (s->player_pose != pose) {
        s->player_pose = pose;
        lv_img_set_src(s->player_sprite, image);
    }
}

static void render_level_label(HookRun *s) {
    char b[TXT_MAX];
    char *p;
    p = put(b, "LEVEL ");
    p = putn(p, (u32)(s->level + 1), 1);
    set_txt(s->level_label, s->level_text, b);
}
static void render_status(HookRun *s) {
    const char *message = "HOLD TO SWING / RELEASE";
    if (s->phase == PHASE_WON) message = "LEVEL CLEAR - TAP NEXT";
    else if (s->phase == PHASE_FAILED) message = "MISSED - TAP TO RETRY";
    set_txt(s->status_label, s->status_text, message);
    set_txt(s->next_label, s->next_text, "NEXT");
    if (s->shown_phase != s->phase) {
        set_bg_color(s->next_button, s->phase == PHASE_WON ? C_BTN : C_BTN_OFF);
        s->shown_phase = s->phase;
    }
}

static const Icon *score_glyph(u32 digit) {
    switch (digit) {
        case 0: return &HOOKRUN_SCORE_0_IMAGE;
        case 1: return &HOOKRUN_SCORE_1_IMAGE;
        case 2: return &HOOKRUN_SCORE_2_IMAGE;
        case 3: return &HOOKRUN_SCORE_3_IMAGE;
        case 4: return &HOOKRUN_SCORE_4_IMAGE;
        case 5: return &HOOKRUN_SCORE_5_IMAGE;
        case 6: return &HOOKRUN_SCORE_6_IMAGE;
        case 7: return &HOOKRUN_SCORE_7_IMAGE;
        case 8: return &HOOKRUN_SCORE_8_IMAGE;
        case 9: return &HOOKRUN_SCORE_9_IMAGE;
        default: return &HOOKRUN_SCORE_PERCENT_IMAGE;
    }
}
static void render_score(HookRun *s) {
    const LevelSpec *level = &s->current_level;
    i32 range = level->goal_x - level->start_x;
    i32 progress = range > 0 ? ((s->x >> 8) - level->start_x) * 100 / range : 0;
    u32 digits[4];
    i32 i;
    if (progress < 0) progress = 0;
    if (progress > 100) progress = 100;
    digits[0] = (u32)(progress / 100);
    digits[1] = (u32)((progress / 10) % 10);
    digits[2] = (u32)(progress % 10);
    digits[3] = 10;
    for (i = 0; i < 4; i++) {
        lv_img_set_src(s->score_images[i], score_glyph(digits[i]));
        show_image(s->score_images[i], SCREEN_W - 54 + i * 12, 7);
    }
}

static void save_progress(HookRun *s) {
    ProgressFile f;
    f.magic = SAVE_MAGIC;
    f.level_number = (u32)s->level;
    f.level_seed = s->level_seed;
    blob_save(SAVE_PATH, &f, sizeof(f));
}
static void reset_level(HookRun *s) {
    const LevelSpec *level = &s->current_level;
    if (s->background_sprite)
        lv_img_set_src(s->background_sprite, level->background_id ?
                       &HOOKRUN_BACKGROUND_1_IMAGE : &HOOKRUN_BACKGROUND_0_IMAGE);
    s->x = (i32)level->start_x << 8;
    s->y = (i32)level->start_y << 8;
    s->vx = 0; s->vy = 0;
    s->theta_q8 = 0; s->omega_q8 = 0; s->rope_radius_q8 = 0; s->hook_pull_ms = 0;
    s->camera_x = 0; s->hook_index = -1;
    s->held = 0; s->phase = PHASE_PLAY;
    s->nearest_hook = -1;
    s->near_zoom = 102;
    s->rope_draw_length = -1;
    s->rope_draw_angle = -1;
    set_player_pose(s, POSE_SPAWN);
    render_level_label(s);
    render_status(s);
}
static void start_next_level(HookRun *s) {
    if (s->phase != PHASE_WON) return;
    if (s->level < 2147483000) s->level++;
    generate_level(s);
    save_progress(s);
    reset_level(s);
}

static void mark_won(HookRun *s) {
    s->phase = PHASE_WON;
    s->held = 0; s->hook_index = -1; s->omega_q8 = 0;
    s->rope_radius_q8 = 0; s->hook_pull_ms = 0;
    set_player_pose(s, POSE_VICTORY);
    render_status(s);
}

static void mark_failed(HookRun *s) {
    s->phase = PHASE_FAILED;
    s->failed_at = lv_tick_get();
    set_player_pose(s, POSE_BALL);
    s->held = 0; s->hook_index = -1; s->omega_q8 = 0;
    render_status(s);
}

/* The original selects the nearest hook every frame and has no range cutoff.
 * Refine the angle to fractional table steps to avoid snapping at attachment. */
static void try_attach(HookRun *s) {
    const LevelSpec *level = &s->current_level;
    i32 px = s->x >> 8, py = s->y >> 8;
    i32 best_distance_sq = 2147480000, best_index = -1, i;
    for (i = 0; i < level->hook_count; i++) {
        i32 dx = px - level->hooks[i].x, dy = py - level->hooks[i].y;
        i32 distance_sq = dx * dx + dy * dy;
        if (distance_sq < best_distance_sq) {
            best_distance_sq = distance_sq;
            best_index = i;
        }
    }
    if (best_index < 0) return;
    if (best_distance_sq < 1) best_distance_sq = 1;
    {
        i32 dx = px - level->hooks[best_index].x;
        i32 dy = py - level->hooks[best_index].y;
        i32 angle, best_angle = 0, best_dot = -2147480000;
        i32 candidate, first_candidate, last_candidate;
        i32 refined_angle, refined_dot = -2147480000;
        for (angle = 0; angle < 256; angle++) {
            i32 dot = dx * sin_q15(angle) + dy * cos_q15(angle);
            if (dot > best_dot) { best_dot = dot; best_angle = angle; }
        }
        refined_angle = best_angle << 8;
        first_candidate = refined_angle - 128;
        last_candidate = refined_angle + 128;
        for (candidate = first_candidate; candidate <= last_candidate; candidate++) {
            i32 dot = dx * sin_turn_q15(candidate) + dy * cos_turn_q15(candidate);
            if (dot > refined_dot) {
                refined_dot = dot;
                refined_angle = candidate;
            }
        }
        /* atan2 in the original returns the principal angle [-pi, pi]. */
        if (refined_angle > (128 << 8)) refined_angle -= (256 << 8);
        s->theta_q8 = refined_angle;
        s->rope_radius_q8 = (i32)isqrt_u32((u32)best_distance_sq) << 8;
        {
            i32 tangent_q8 = mul_q15(s->vx, cos_turn_q15(refined_angle)) -
                            mul_q15(s->vy, sin_turn_q15(refined_angle));
            s->omega_q8 = mul_div_i32(tangent_q8, 10430, s->rope_radius_q8);
            s->omega_q8 = s->omega_q8 * 1075 / 1000;
        }
    }
    s->hook_index = best_index;
    s->hook_pull_ms = 200;
}

static void release_hook(HookRun *s) {
    if (s->hook_index < 0) return;
    {
        i32 angle = s->theta_q8;
        i32 speed_q8 = mul_div_i32(s->rope_radius_q8, s->omega_q8, 10430);
        s->vx = mul_q15(speed_q8, cos_turn_q15(angle));
        s->vy = mul_q15(-speed_q8, sin_turn_q15(angle));
    }
    s->vx = s->vx * 6 / 5;
    s->vy = s->vy * 6 / 5;
    set_player_pose(s, POSE_BALL);
    s->hook_index = -1;
    s->rope_radius_q8 = 0;
    s->hook_pull_ms = 0;
}

static void check_platforms(HookRun *s) {
    const LevelSpec *level = &s->current_level;
    const i32 minimum = (SCREEN_H * 256) / 10;
    const i32 maximum = SCREEN_H * 3 * 256;
    i32 i;
    for (i = 0; i < level->platform_count; i++) {
        const BumperSpec *p = &level->platforms[i];
        i32 px = s->x >> 8, py = s->y >> 8, lx, ly;
        i32 half_w = p->w / 2, half_h = p->h / 2;
        i32 near_x, near_y, dx, dy, use_y, face;
        i32 local_vx, local_vy, velocity, magnitude, wx, wy;
        i32 angle, sn, cs;

        world_to_bumper(p, px, py, &lx, &ly);
        near_x = clamp_i32(lx, -half_w, half_w);
        near_y = clamp_i32(ly, -half_h, half_h);
        dx = lx - near_x; dy = ly - near_y;
        if (dx * dx + dy * dy > PLAYER_RADIUS * PLAYER_RADIUS) continue;

        use_y = abs_i32(ly) - half_h > abs_i32(lx) - half_w;
        face = use_y ? (ly >= 0 ? half_h + PLAYER_RADIUS : -half_h - PLAYER_RADIUS)
                     : (lx >= 0 ? half_w + PLAYER_RADIUS : -half_w - PLAYER_RADIUS);
        if (use_y) ly = face;
        else lx = face;

        angle = bumper_angle_index(p);
        sn = sin_q15(angle); cs = cos_q15(angle);
        local_vx = mul_q15(s->vx, cs) + mul_q15(s->vy, sn);
        local_vy = -mul_q15(s->vx, sn) + mul_q15(s->vy, cs);
        velocity = use_y ? local_vy : local_vx;

        if (p->bounce & 0x80u) {
            magnitude = (i32)(p->bounce & 0x7fu) * SCREEN_H * 8;
            velocity = velocity > 0 ? -magnitude : magnitude;
        } else {
            i32 bounce = p->bounce ? ((i32)p->bounce << 3) : 307;
            velocity = -(velocity * bounce) / 256;
        }
        magnitude = clamp_i32(abs_i32(velocity), minimum, maximum);
        velocity = velocity < 0 ? -magnitude : magnitude;
        if (use_y) local_vy = velocity;
        else local_vx = velocity;

        s->vx = mul_q15(local_vx, cs) - mul_q15(local_vy, sn);
        s->vy = mul_q15(local_vx, sn) + mul_q15(local_vy, cs);
        if (p->bounce_angle != 255) {
            i32 speed = (i32)isqrt_u32((u32)((s->vx / 16) * (s->vx / 16) +
                                               (s->vy / 16) * (s->vy / 16))) * 16;
            i32 target = p->bounce_angle;
            s->vx = mul_q15(speed, cos_q15(target));
            s->vy = mul_q15(speed, sin_q15(target));
        }
        bumper_to_world(p, lx, ly, &wx, &wy);
        s->x = wx << 8;
        set_player_pose(s, POSE_BALL);
        s->y = wy << 8;
        return;
    }
}

static void check_swing_bumpers(HookRun *s) {
    const LevelSpec *level = &s->current_level;
    i32 px = s->x >> 8, py = s->y >> 8, i;
    if (s->ignore_next_collision) return;
    for (i = 0; i < level->platform_count; i++) {
        const BumperSpec *p = &level->platforms[i];
        i32 lx, ly, half_w = p->w / 2, half_h = p->h / 2;
        i32 near_x, near_y, dx, dy, radius_px, incoming;
        world_to_bumper(p, px, py, &lx, &ly);
        near_x = clamp_i32(lx, -half_w, half_w);
        near_y = clamp_i32(ly, -half_h, half_h);
        dx = lx - near_x; dy = ly - near_y;
        if (dx * dx + dy * dy > PLAYER_RADIUS * PLAYER_RADIUS) continue;

        radius_px = s->rope_radius_q8 >> 8;
        incoming = s->omega_q8;
        s->theta_q8 -= incoming / 60;
        if ((p->bounce & 0x80u) && s->rope_radius_q8 > 0) {
            i32 force_q8 = (i32)(p->bounce & 0x7fu) * SCREEN_H * 8;
            i32 speed = mul_div_i32(force_q8, 10430, s->rope_radius_q8);
            s->omega_q8 = incoming > 0 ? -speed : speed;
        } else {
            i32 bounce = p->bounce ? ((i32)p->bounce << 3) : 307;
            s->omega_q8 = -(incoming * bounce) / 256;
        }
        if (radius_px < 1) radius_px = 1;
        if (radius_px * s->omega_q8 / 10430 > SCREEN_H * 3)
            s->omega_q8 = (SCREEN_H * 3 * 10430) / radius_px;
        s->ignore_next_collision = 1;
        return;
    }
}


static void simulate_step(HookRun *s, i32 dt) {
    const LevelSpec *level = &s->current_level;
    if (s->phase != PHASE_PLAY) return;
    if (s->held && s->hook_index < 0) try_attach(s);
    if (s->hook_index >= 0) {
        const HookPoint *h = &level->hooks[s->hook_index];
        i32 angle, sn, cs;
        if (s->hook_pull_ms > 0) {
            i32 shrink_ms = s->hook_pull_ms < dt ? s->hook_pull_ms : dt;
            i32 shrink_q8 = (SCREEN_H * 3 * 256 * shrink_ms) / 10000;
            i32 minimum_q8 = (SCREEN_H * 5 * 256) / 100;
            s->rope_radius_q8 -= shrink_q8;
            if (s->rope_radius_q8 < minimum_q8) {
                s->rope_radius_q8 = minimum_q8;
                s->hook_pull_ms = 0;
            } else s->hook_pull_ms -= shrink_ms;
        }
        angle = s->theta_q8;
        sn = sin_turn_q15(angle);
        {
            /* Convert -g*sin(theta)/r from radians to 65536-unit turns. */
            i32 angular_accel = -(GRAVITY * 82 * sn) / s->rope_radius_q8;
            s->omega_q8 += angular_accel * dt / 1000;
            s->theta_q8 += s->omega_q8 * dt / 1000;
        }
        angle = s->theta_q8;
        sn = sin_turn_q15(angle);
        cs = cos_turn_q15(angle);
        s->x = ((i32)h->x << 8) + (s->rope_radius_q8 * sn) / 32768;
        s->y = ((i32)h->y << 8) + (s->rope_radius_q8 * cs) / 32768;
        check_swing_bumpers(s);
        {
            if (abs_i32(s->omega_q8) < 5215) set_player_pose(s, POSE_HOOKED0);
            else if ((s->theta_q8 < 0 && s->omega_q8 < 0) ||
                     (s->theta_q8 > 0 && s->omega_q8 > 0)) set_player_pose(s, POSE_HOOKED1);
            else set_player_pose(s, POSE_HOOKED2);
        }
    } else {
        /* AIR_FRICTION is zero in the original game. */
        s->vy += GRAVITY * 256 * dt / 1000;
        s->x += s->vx * dt / 1000;
        s->y += s->vy * dt / 1000;
        check_platforms(s);
    }
    {
        i32 px = s->x >> 8, py = s->y >> 8;
        if (px >= level->goal_x) { mark_won(s); return; }
        /* Keep the fail boundary outside the visible play area. A small
         * overshoot is recoverable; only fail once the player is clearly gone. */
        if (s->hook_index < 0 && s->vy > 0 &&
            (py > (SCREEN_H * 140 / 100) || px < -(PLAYER_RADIUS * 2)))
            mark_failed(s);
    }
}

static void simulate(HookRun *s, i32 dt) {
    i32 n, base = dt / 4, remainder = dt % 4;
    s->ignore_next_collision = 0;
    for (n = 0; n < 4 && s->phase == PHASE_PLAY; n++)
        simulate_step(s, base + (n < remainder ? 1 : 0));
}

static void render_world(HookRun *s, i32 dt) {
    const LevelSpec *level = &s->current_level;
    i32 player_x = s->x >> 8, player_y = s->y >> 8;
    i32 camera = player_x - CAMERA_ANCHOR;
    i32 screen_x, i, visible = 0;
    i32 nearest = -1, nearest_distance_sq = 2147480000;
    /* Keep the player at the original camera anchor from the first frame.
     * Clamping to world x=0 pushed early spawn points against the screen edge. */
    s->camera_x = camera;
    screen_x = player_x - camera;

    for (i = 0; i < level->platform_count && visible < MAX_PLATFORM_SPRITES; i++) {
        const BumperSpec *p = &level->platforms[i];
        i32 extent = (i32)isqrt_u32((u32)(p->w * p->w + p->h * p->h)) / 2 + 8;
        if (p->x + extent < camera || p->x - extent > camera + SCREEN_W) continue;
        show_image(s->platforms[visible], p->x - camera - 40, p->y - 10);
        HOOKRUN_IMG_SET_PIVOT(s->platforms[visible], 40, 10);
        HOOKRUN_IMG_SET_ANGLE(s->platforms[visible], ((i32)p->rotation * 3600) / 256);
        visible++;
    }
    for (i = visible; i < MAX_PLATFORM_SPRITES; i++) hide_box(s->platforms[i]);

    for (i = 0; i < level->hook_count; i++) {
        i32 dx = player_x - level->hooks[i].x;
        i32 dy = player_y - level->hooks[i].y;
        i32 distance_sq = dx * dx + dy * dy;
        if (distance_sq < nearest_distance_sq) {
            nearest_distance_sq = distance_sq;
            nearest = i;
        }
    }
    if (nearest != s->nearest_hook) {
        s->nearest_hook = nearest;
        s->near_zoom = 102;
    }
    s->near_zoom = (u16)clamp_i32((i32)s->near_zoom + (5 * dt * 256) / 1000, 102, 256);

    visible = 0;
    for (i = 0; i < MAX_HOOK_SPRITES; i++) s->hook_draw_indices[i] = -1;
    for (i = 0; i < level->hook_count; i++) {
        i32 hx = level->hooks[i].x - camera;
        if (hx < -40 || hx > SCREEN_W + 40) continue;
        if (visible < MAX_HOOK_SPRITES) s->hook_draw_indices[visible++] = i;
    }
    {
        i32 nearest_drawn = 0;
        for (i = 0; i < visible; i++)
            if (s->hook_draw_indices[i] == nearest) nearest_drawn = 1;
        if (nearest >= 0 && !nearest_drawn) {
            i32 slot = visible < MAX_HOOK_SPRITES ? visible++ : MAX_HOOK_SPRITES - 1;
            s->hook_draw_indices[slot] = nearest;
        }
    }
    for (i = 0; i < MAX_HOOK_SPRITES; i++) {
        i32 source_index = s->hook_draw_indices[i];
        if (source_index >= 0) {
            const HookPoint *h = &level->hooks[source_index];
            i32 hx = h->x - camera - 16, hy = h->y - 20;
            show_image(s->hooks[i], hx, hy);
            if (source_index == nearest) {
                show_image(s->hooks_near[i], hx, hy);
                HOOKRUN_IMG_SET_ZOOM(s->hooks_near[i], s->near_zoom);
            } else hide_box(s->hooks_near[i]);
            if (source_index == s->hook_index)
                show_image(s->hooks_active[i], hx, hy);
            else hide_box(s->hooks_active[i]);
        } else {
            hide_box(s->hooks[i]);
            hide_box(s->hooks_near[i]);
            hide_box(s->hooks_active[i]);
        }
    }

    show_image(s->finish_line_sprite, level->goal_x - camera - 8, 0);
    show_image(s->goal_sprite, level->goal_x - camera - 42, level->goal_y - 20);

    if (s->hook_index >= 0) {
        const HookPoint *h = &level->hooks[s->hook_index];
        i32 hx = h->x - camera;
        i32 dx = screen_x - hx;
        i32 dy = player_y - h->y;
        i32 length = (i32)isqrt_u32((u32)(dx * dx + dy * dy));
        i32 angle = vector_angle_deci(dx, dy);
        if (length < 1) length = 1;
        if (length > ROPE_MAX_LENGTH) length = ROPE_MAX_LENGTH;
        if (length != s->rope_draw_length) {
            i32 stride = (length + 1) / 2;
            i32 row;
            u8 *pixels = s->rope_data + 64;
            /* Indexed-4 palette entry 1 is opaque white; entry 0 stays transparent. */
            fill8(s->rope_data, 0, sizeof(s->rope_data));
            s->rope_data[4] = 255;
            s->rope_data[5] = 255;
            s->rope_data[6] = 255;
            s->rope_data[7] = 255;
            for (row = 0; row < ROPE_THICKNESS; row++) {
                fill8(pixels + row * stride, 0x11, (u32)stride);
                if (length & 1) pixels[row * stride + stride - 1] = 0x10;
            }
            s->rope_image.hdr = HOOKRUN_HDR_I4(length, ROPE_THICKNESS);
            s->rope_image.data_size = 64u + (u32)(stride * ROPE_THICKNESS);
            s->rope_image.data = s->rope_data;
            s->rope_image.pad = 0;
            lv_img_set_src(s->rope_sprite, &s->rope_image);
            s->rope_draw_length = length;
        }
        if (angle != s->rope_draw_angle) {
            HOOKRUN_IMG_SET_ANGLE(s->rope_sprite, angle);
            s->rope_draw_angle = angle;
        }
        show_image(s->rope_sprite, hx, h->y - ROPE_THICKNESS / 2);
    } else hide_box(s->rope_sprite);

    show_image(s->player_sprite, screen_x - 15, player_y - 20);
    render_score(s);
}

static void restart_click(lv_event_t *e) {
    HookRun *s = (HookRun *)lv_event_get_user_data(e);
    if (lv_event_get_code(e) == EV_CLICKED) reset_level(s);
}
static void next_click(lv_event_t *e) {
    HookRun *s = (HookRun *)lv_event_get_user_data(e);
    if (lv_event_get_code(e) == EV_CLICKED) start_next_level(s);
}
static void field_touch(lv_event_t *e) {
    HookRun *s = (HookRun *)lv_event_get_user_data(e);
    u32 code = lv_event_get_code(e);
    if (code == EV_PRESSED) {
        if (s->phase == PHASE_WON) start_next_level(s);
        else if (s->phase == PHASE_FAILED) reset_level(s);
        else if (s->phase == PHASE_PLAY) {
            s->held = 1;
            /* Attach on the press event, not one timer tick later. */
            if (s->hook_index < 0) try_attach(s);
        }
    } else if (code == EV_RELEASED || code == 3) {
        s->held = 0;
        if (s->hook_index >= 0) release_hook(s);
    }
}
static void hook_tick(lv_timer_t *timer) {
    HookRun *s = (HookRun *)timer_user_data(timer);
    u32 now = lv_tick_get();
    i32 dt = (i32)(now - (u32)s->last_tick);
    if (dt < 1) dt = TIMER_PERIOD;
    if (dt > 50) dt = 50;
    s->last_tick = (i32)now;
    if (s->in_menu) return;
    simulate(s, dt);
    if (s->phase == PHASE_FAILED && (u32)(now - s->failed_at) >= FAIL_RESTART_MS)
        reset_level(s);
    render_world(s, dt);
    render_status(s);
}

static void play_click(lv_event_t *e) {
    HookRun *s = (HookRun *)lv_event_get_user_data(e);
    if (lv_event_get_code(e) != EV_CLICKED || !s->in_menu) return;
    s->in_menu = 0;
    lv_obj_add_flag(s->menu_root, FL_HIDDEN);
    lv_obj_clear_flag(s->game_root, FL_HIDDEN);
    reset_level(s);
    s->last_tick = (i32)lv_tick_get();
}
static void *hook_create(lv_obj_t *root) {
    HookRun *s = (HookRun *)app_malloc(sizeof(HookRun));
    ProgressFile saved;
    i32 i;
    u16 zoom_h = (u16)((SCREEN_H * 256) / 80);
    u16 zoom_w = (u16)((SCREEN_W * 256) / 52);
    u16 zoom = zoom_h > zoom_w ? zoom_h : zoom_w;
    if (!s) return 0;
    fill8(s, 0, sizeof(HookRun));
    s->game_root = lv_obj_create(root);
    lv_obj_set_size(s->game_root, SCREEN_W, SCREEN_H);
    lv_obj_set_pos(s->game_root, 0, 0);
    set_bg_opa(s->game_root, 0);
    set_border_width(s->game_root, 0);
    lv_obj_clear_flag(s->game_root, FL_CLICKABLE);
    s->level = 0;
    s->hook_index = -1;
    s->nearest_hook = -1;
    s->shown_phase = 255;
    s->rng_state = lv_tick_get() ^ 0x9e3779b9u;
    if (!s->rng_state) s->rng_state = 0x6d2b79f5u;
    if (blob_load(SAVE_PATH, &saved, sizeof(saved)) && saved.magic == SAVE_MAGIC) {
        s->level = (i32)saved.level_number;
        s->rng_state = saved.level_seed;
        if (!s->rng_state) s->rng_state = 0x6d2b79f5u;
    }
    generate_level(s);
    save_progress(s);

    s->background_sprite = lv_img_create(s->game_root);
    lv_img_set_src(s->background_sprite, &HOOKRUN_BACKGROUND_0_IMAGE);
    HOOKRUN_IMG_SET_PIVOT(s->background_sprite, 0, 0);
    HOOKRUN_IMG_SET_ZOOM(s->background_sprite, zoom);
    lv_obj_clear_flag(s->background_sprite, FL_CLICKABLE);
    lv_obj_set_pos(s->background_sprite, (SCREEN_W - (52 * zoom / 256)) / 2, 0);

    s->field = mk_box(root, 0, 0, SCREEN_W, SCREEN_H, 0, 0x0000);
    set_bg_opa(s->field, 0);
    set_border_width(s->field, 0);
    lv_obj_add_flag(s->field, FL_CLICKABLE);
    lv_obj_add_event_cb(s->field, field_touch, 0, s);

    s->rope_sprite = lv_img_create(s->game_root);
    lv_img_set_src(s->rope_sprite, &HOOKRUN_ROPE_IMAGE);
    HOOKRUN_IMG_SET_PIVOT(s->rope_sprite, 0, ROPE_THICKNESS / 2);
    lv_obj_clear_flag(s->rope_sprite, FL_CLICKABLE);
    hide_box(s->rope_sprite);
    s->rope_draw_length = -1;
    s->rope_draw_angle = -1;

    for (i = 0; i < MAX_PLATFORM_SPRITES; i++) {
        s->platforms[i] = lv_img_create(s->game_root);
        lv_img_set_src(s->platforms[i], &HOOKRUN_BUMPER_IMAGE);
        HOOKRUN_IMG_SET_PIVOT(s->platforms[i], 40, 10);
        lv_obj_clear_flag(s->platforms[i], FL_CLICKABLE);
        hide_box(s->platforms[i]);
    }

    for (i = 0; i < MAX_HOOK_SPRITES; i++) {
        s->hooks[i] = lv_img_create(s->game_root);
        lv_img_set_src(s->hooks[i], &HOOKRUN_HOOK_IMAGE);
        HOOKRUN_IMG_SET_PIVOT(s->hooks[i], 16, 20);
        lv_obj_clear_flag(s->hooks[i], FL_CLICKABLE);
        hide_box(s->hooks[i]);

        s->hooks_near[i] = lv_img_create(s->game_root);
        lv_img_set_src(s->hooks_near[i], &HOOKRUN_HOOK_NEAR_IMAGE);
        HOOKRUN_IMG_SET_PIVOT(s->hooks_near[i], 16, 20);
        HOOKRUN_IMG_SET_ZOOM(s->hooks_near[i], 102);
        lv_obj_clear_flag(s->hooks_near[i], FL_CLICKABLE);
        hide_box(s->hooks_near[i]);

        s->hooks_active[i] = lv_img_create(s->game_root);
        lv_img_set_src(s->hooks_active[i], &HOOKRUN_HOOK_ACTIVE_IMAGE);
        HOOKRUN_IMG_SET_PIVOT(s->hooks_active[i], 16, 20);
        lv_obj_clear_flag(s->hooks_active[i], FL_CLICKABLE);
        hide_box(s->hooks_active[i]);
    }

    s->finish_line_sprite = lv_img_create(s->game_root);
    lv_img_set_src(s->finish_line_sprite, &HOOKRUN_FINISH_LINE_IMAGE);
    HOOKRUN_IMG_SET_PIVOT(s->finish_line_sprite, 0, 0);
    HOOKRUN_IMG_SET_ZOOM(s->finish_line_sprite, zoom);
    lv_obj_clear_flag(s->finish_line_sprite, FL_CLICKABLE);

    s->goal_sprite = lv_img_create(s->game_root);
    lv_img_set_src(s->goal_sprite, &HOOKRUN_FINISH_IMAGE);
    lv_obj_clear_flag(s->goal_sprite, FL_CLICKABLE);

    s->player_sprite = lv_img_create(s->game_root);
    lv_img_set_src(s->player_sprite, &HOOKRUN_PLAYER_SPAWN_IMAGE);
    lv_obj_clear_flag(s->player_sprite, FL_CLICKABLE);
    s->player_pose = 255;

    for (i = 0; i < 4; i++) {
        s->score_images[i] = lv_img_create(s->game_root);
        lv_obj_clear_flag(s->score_images[i], FL_CLICKABLE);
    }

    s->level_label = mk_text(root, 0, 7, SCREEN_W, FT_SMALL, C_WHITE, ALIGN_CENTER, "");
    s->status_label = mk_text(root, 0, 33, SCREEN_W, FT_SMALL, C_MUTED, ALIGN_CENTER, "");
    s->restart_button = mk_pill(root, 6, 344, 118, "Restart", 0, restart_click, s);
    s->next_button = mk_pill(root, 132, 344, 118, "Next", &s->next_label, next_click, s);
    s->menu_root = mk_box(root, 0, 0, SCREEN_W, SCREEN_H, 0, 0x1085);
    s->menu_background = lv_img_create(s->menu_root);
    lv_img_set_src(s->menu_background, &HOOKRUN_BACKGROUND_1_IMAGE);
    HOOKRUN_IMG_SET_PIVOT(s->menu_background, 0, 0);
    HOOKRUN_IMG_SET_ZOOM(s->menu_background, zoom);
    lv_obj_set_pos(s->menu_background, (SCREEN_W - (52 * zoom / 256)) / 2, 0);
    lv_obj_clear_flag(s->menu_background, FL_CLICKABLE);
    mk_text(s->menu_root, 0, 48, SCREEN_W, FT_NAME, C_WHITE, ALIGN_CENTER, "PROJECT VELCRO");
    s->play_button = mk_pill(s->menu_root, (SCREEN_W - 176) / 2, SCREEN_H / 2 + 28,
                             176, "PLAY", 0, play_click, s);
    s->menu_hook = lv_img_create(s->menu_root);
    lv_img_set_src(s->menu_hook, &HOOKRUN_HOOK_ACTIVE_IMAGE);
    lv_obj_clear_flag(s->menu_hook, FL_CLICKABLE);
    lv_obj_set_pos(s->menu_hook, SCREEN_W / 2 - 14, SCREEN_H / 2 - 40);
    s->menu_stickman = lv_img_create(s->menu_root);
    lv_img_set_src(s->menu_stickman, &HOOKRUN_PLAYER_HOOKED0_IMAGE);
    lv_obj_clear_flag(s->menu_stickman, FL_CLICKABLE);
    lv_obj_set_pos(s->menu_stickman, SCREEN_W / 2 - 15, SCREEN_H / 2 - 4);
    s->in_menu = 1;
    lv_obj_add_flag(s->game_root, FL_HIDDEN);
    s->timer = lv_timer_create(hook_tick, TIMER_PERIOD, s);
    s->last_tick = (i32)lv_tick_get();
    reset_level(s);
    render_world(s, 0);
    return s;
}
static int hook_back(void *state) { (void)state; return 0; }
static void hook_destroy(void *state) {
    HookRun *s = (HookRun *)state;
    if (s->timer) lv_timer_del(s->timer);
    s->timer = 0;
    app_free(s);
}
APP_EXPORT(hookrun, "Project Velcro", 0, hook_create, hook_back, hook_destroy)
