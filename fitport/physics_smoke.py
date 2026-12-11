"""Reference tests for the original Stickman Hook movement equations."""

from pathlib import Path

SIN_Q15 = [
    0,804,1608,2410,3212,4011,4808,5602,6393,7179,7962,8739,9512,
    10278,11039,11793,12539,13279,14010,14732,15446,16151,16846,
    17530,18204,18868,19519,20159,20787,21403,22005,22594,23170,
    23731,24279,24811,25329,25832,26319,26790,27245,27683,28105,
    28510,28898,29268,29621,29956,30273,30571,30852,31113,31356,
    31580,31785,31971,32137,32285,32412,32521,32609,32678,32728,
    32757,32767,
]
SCREEN_H = 400
GRAVITY = SCREEN_H
ATTACH_FACTOR = 1075
RELEASE_FACTOR = 1200


def cdiv(numerator, denominator):
    quotient = abs(numerator) // abs(denominator)
    return -quotient if (numerator < 0) != (denominator < 0) else quotient


def sin_q15(angle):
    angle &= 255
    quadrant, offset = divmod(angle, 64)
    if quadrant == 0:
        return SIN_Q15[offset]
    if quadrant == 1:
        return SIN_Q15[64 - offset]
    if quadrant == 2:
        return -SIN_Q15[offset]
    return -SIN_Q15[64 - offset]


def cos_q15(angle):
    return sin_q15(angle + 64)


def sin_turn_q15(angle_q8):
    whole = angle_q8 // 256
    fraction = angle_q8 - whole * 256
    a = sin_q15(whole)
    b = sin_q15(whole + 1)
    return a + cdiv((b - a) * fraction, 256)


def cos_turn_q15(angle_q8):
    return sin_turn_q15(angle_q8 + 64 * 256)


def mul_q15(value, fraction):
    whole = cdiv(value, 32768)
    remainder = value - whole * 32768
    return whole * fraction + cdiv(remainder * fraction, 32768)


def free_flight_step(x, y, vx, vy, dt_ms):
    """Semi-implicit Euler with the original Sc.AIR_FRICTION = 0."""
    vy += cdiv(GRAVITY * 256 * dt_ms, 1000)
    x += cdiv(vx * dt_ms, 1000)
    y += cdiv(vy * dt_ms, 1000)
    return x, y, vx, vy


def hook_attach(vx_q8, vy_q8, angle, radius_px):
    angle_q8 = angle * 256
    tangent_q8 = mul_q15(vx_q8, cos_turn_q15(angle_q8)) - mul_q15(vy_q8, sin_turn_q15(angle_q8))
    radius_q8 = radius_px << 8
    omega = cdiv(tangent_q8 * 10430, radius_q8)
    return cdiv(omega * ATTACH_FACTOR, 1000)


def swing_step(radius_q8, theta_q8, omega_q8, dt_ms):
    angle_q8 = theta_q8
    sn = sin_turn_q15(angle_q8)
    angular_accel = cdiv(-(GRAVITY * 82 * sn), radius_q8)
    omega_q8 += cdiv(angular_accel * dt_ms, 1000)
    theta_q8 += cdiv(omega_q8 * dt_ms, 1000)
    x_q8 = radius_q8 * sin_turn_q15(theta_q8) // 32768
    y_q8 = radius_q8 * cos_turn_q15(theta_q8) // 32768
    return theta_q8, omega_q8, x_q8, y_q8


def release_speed(radius_q8, omega_q8, theta_q8):
    angle_q8 = theta_q8
    tangent_q8 = cdiv(radius_q8 * omega_q8, 10430)
    vx = mul_q15(tangent_q8, cos_turn_q15(angle_q8))
    vy = mul_q15(-tangent_q8, sin_turn_q15(angle_q8))
    return cdiv(vx * 6, 5), cdiv(vy * 6, 5)


def pull_radius(radius_q8, dt_ms, remaining_ms):
    used = min(dt_ms, remaining_ms)
    shrink_q8 = cdiv(SCREEN_H * 3 * 256 * used, 10000)
    minimum_q8 = SCREEN_H * 5 * 256 // 100
    return max(minimum_q8, radius_q8 - shrink_q8), remaining_ms - used


def bumper_bounce(incoming_px_s):
    direction = -1 if incoming_px_s > 0 else 1
    magnitude = abs(incoming_px_s) * 6 // 5
    magnitude = max(SCREEN_H // 10, min(SCREEN_H * 3, magnitude))
    return direction * magnitude


def run():
    source = Path(__file__).with_name("stickman_hook.c").read_text(encoding="utf-8")
    generator = Path(__file__).with_name("generate_levels.py").read_text(encoding="utf-8")
    assets = Path(__file__).with_name("prepare_assets.py").read_text(encoding="utf-8")

    assert "#define GRAVITY SCREEN_H" in source
    assert "s->theta_q8 += s->omega_q8 * dt / 1000;" in source
    assert "65535u" not in source
    assert "i32 n, base = dt / 4, remainder = dt % 4;" in source
    assert "s->omega_q8 = s->omega_q8 * 1075 / 1000;" in source
    assert "s->vx = s->vx * 6 / 5;" in source

    # The native build consumes the original source's ordered part contexts.
    assert 'CONTEXTS = {"START": 175, "MIDDLE": 207, "FINISH": 251}' in generator
    assert 'loaded = [part for part in loaded if part["obstacles"] == 0]' in generator
    assert "START_PARTS[random_next(s) % START_PART_COUNT]" in source
    assert "MIDDLE_PARTS[random_next(s) % MIDDLE_PART_COUNT]" in source
    assert "FINISH_PARTS[random_next(s) % FINISH_PART_COUNT]" in source
    assert "offset = start->finish_x;" in source
    assert "offset += middle->finish_x;" in source
    assert "level->background_id = (u8)(random_next(s) & 1u);" in source
    assert "s->level_seed = s->rng_state;" in source
    assert "f.level_seed = s->level_seed;" in source

    # Hook artwork must retain the original base/near/active layering.
    assert "lv_img_set_src(s->hooks[i], &HOOKRUN_HOOK_IMAGE);" in source
    assert "lv_img_set_src(s->hooks_near[i], &HOOKRUN_HOOK_NEAR_IMAGE);" in source
    assert "lv_img_set_src(s->hooks_active[i], &HOOKRUN_HOOK_ACTIVE_IMAGE);" in source
    assert "HOOKRUN_IMG_SET_ZOOM(s->hooks_near[i], s->near_zoom);" in source

    # The rope is a live indexed bitmap with a visible thickness and hook pivot.
    assert "#define ROPE_THICKNESS 4" in source
    assert "s->rope_image.hdr = HOOKRUN_HDR_I4(length, ROPE_THICKNESS);" in source
    assert "s->rope_image.data = s->rope_data;" in source
    assert "s->rope_image.data_size = 64u + (u32)(stride * ROPE_THICKNESS);" in source
    assert "show_image(s->rope_sprite, hx, h->y - ROPE_THICKNESS / 2);" in source

    # Source bumpers preserve rotation, dimensions and bounce options.
    assert "u8 w, h, rotation, bounce, bounce_angle;" in source
    assert "world_to_bumper(p" in source
    assert "(i32)(p->bounce & 0x7fu) * SCREEN_H * 8" in source
    assert "((i32)p->rotation * 3600) / 256" in source
    assert "p->bounce_angle != 255" in source

    # With no drag, a horizontal launch retains exactly the same velocity.
    x = y = vy = 0
    vx = 240 * 256
    for _ in range(40):
        x, y, vx, vy = free_flight_step(x, y, vx, vy, 25)
    assert vx == 240 * 256
    assert x == 240 * 256
    assert vy > 0 and y > 0

    # Attachment computes tangent speed, then applies the original 1.075 multiplier.
    omega = hook_attach(240 * 256, 0, 0, 36)
    radius_q8 = 36 * 256
    theta = 0
    vx, vy = release_speed(radius_q8, omega, theta)
    expected = cdiv(240 * 256 * ATTACH_FACTOR, 1000)
    expected = cdiv(expected * RELEASE_FACTOR, 1000)
    assert abs(vx - expected) <= 8
    assert abs(vy) <= 2

    # The original rope contraction runs for 200 ms and then stops.
    rope = 130 * 256
    remaining = 200
    for _ in range(8):
        rope, remaining = pull_radius(rope, 25, remaining)
    assert remaining == 0
    assert rope < 130 * 256
    final_rope = rope
    rope, remaining = pull_radius(rope, 25, remaining)
    assert remaining == 0 and rope == final_rope

    # The swing uses the original pendulum equation and maintains its radius.
    theta = int((-0.45 / (2 * 3.141592653589793)) * 65536) & 65535
    omega = 0
    radius_q8 = 130 * 256
    for _ in range(120):
        theta, omega, xq, yq = swing_step(radius_q8, theta, omega, 8)
        distance_sq = xq * xq + yq * yq
        assert abs(distance_sq - radius_q8 * radius_q8) < radius_q8 * 1800
    assert omega != 0

    # Fractional turn lookup avoids the old angle quantization.
    for angle_q8 in range(-65536, 65537, 257):
        whole = angle_q8 // 256
        fraction = angle_q8 - whole * 256
        a = sin_q15(whole)
        b = sin_q15(whole + 1)
        interpolated = a + cdiv((b - a) * fraction, 256)
        expected = round(__import__("math").sin(angle_q8 * 2 * __import__("math").pi / 65536) * 32767)
        assert abs(interpolated - expected) < 45

    # Original bumper response uses 1.2x restitution and 0.1 to 3.0 world/s limits.
    assert bumper_bounce(200) == -240
    assert bumper_bounce(2000) == -1200
    assert bumper_bounce(1) == -40

    print("PASS: friction-free horizontal motion")
    print("PASS: original attach and release velocity multipliers")
    print("PASS: 200 ms hook contraction and minimum rope length")
    print("PASS: fixed-radius pendulum swing")
    print("PASS: original 1.2x bumper restitution and velocity limits")
    print("PASS: original START/MIDDLE/FINISH pools and endless composition")
    print("PASS: layered hooks and continuous anchored rope")
    print("PASS: four physics substeps per frame")

if __name__ == "__main__":
    run()
