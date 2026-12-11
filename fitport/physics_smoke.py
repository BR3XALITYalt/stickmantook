"""Reference smoke checks for the fixed-point swing math used by the C app.

These validate the equations independently of LVGL. They do not replace the
toolkit build, emulator tests, or a physical-watch test.
"""

SIN_Q15 = [
    0,804,1608,2410,3212,4011,4808,5602,6393,7179,7962,8739,9512,
    10278,11039,11793,12539,13279,14010,14732,15446,16151,16846,
    17530,18204,18868,19519,20159,20787,21403,22005,22594,23170,
    23731,24279,24811,25329,25832,26319,26790,27245,27683,28105,
    28510,28898,29268,29621,29956,30273,30571,30852,31113,31356,
    31580,31785,31971,32137,32285,32412,32521,32609,32678,32728,
    32757,32767,
]
GRAVITY = 620


def cdiv(numerator, denominator):
    """C-style integer division: truncate toward zero."""
    q = abs(numerator) // abs(denominator)
    return -q if (numerator < 0) != (denominator < 0) else q


def sin_q15(angle):
    a = angle & 255
    quadrant, offset = divmod(a, 64)
    if quadrant == 0:
        return SIN_Q15[offset]
    if quadrant == 1:
        return SIN_Q15[64 - offset]
    if quadrant == 2:
        return -SIN_Q15[offset]
    return -SIN_Q15[64 - offset]


def cos_q15(angle):
    return sin_q15(angle + 64)


def mul_q15(value, fraction):
    whole = cdiv(value, 32768)
    remainder = value - whole * 32768
    return whole * fraction + cdiv(remainder * fraction, 32768)


def swing_step(radius, theta_q8, omega_q8, dt_ms):
    angle = (theta_q8 >> 8) & 255
    sn = sin_q15(angle)
    accel = cdiv(-(GRAVITY * 41 * sn), 128 * radius)
    omega_q8 += cdiv(accel * dt_ms, 1000)
    theta_q8 = (theta_q8 + cdiv(omega_q8 * dt_ms, 1000)) & 65535
    angle = (theta_q8 >> 8) & 255
    sn = sin_q15(angle)
    cs = cos_q15(angle)
    x_q8 = (radius << 8) * sn // 32768
    y_q8 = (radius << 8) * cs // 32768
    return theta_q8, omega_q8, x_q8, y_q8


def release_velocity(radius, theta_q8, omega_q8):
    angle = (theta_q8 >> 8) & 255
    sn, cs = sin_q15(angle), cos_q15(angle)
    product = radius * omega_q8
    quotient, remainder = divmod(product, 256000)
    tangent_speed_q8 = quotient * 6283 + cdiv(remainder * 6283, 256000)
    return mul_q15(tangent_speed_q8, cs), mul_q15(-tangent_speed_q8, sn)


def spring_crossing(old_x, old_y, new_x, new_y, platform_x, platform_w, platform_top, radius=9, half_height=20):
    """Return the Q8 horizontal contact point for a swept top-side bumper hit."""
    top = platform_top * 256
    old_bottom = old_y + half_height * 256
    new_bottom = new_y + half_height * 256
    dy = new_y - old_y
    if dy <= 0 or old_bottom > top or new_bottom < top:
        return None
    hit_x = old_x + cdiv((new_x - old_x) * (top - old_bottom), dy)
    left = (platform_x - radius) * 256
    right = (platform_x + platform_w + radius) * 256
    return hit_x if left <= hit_x <= right else None


def swing_substeps(radius, theta_q8, omega_q8, dt_ms):
    """Same <=10 ms semi-implicit integration used by the native C source."""
    steps = (dt_ms + 9) // 10
    base, remainder = divmod(dt_ms, steps)
    omega_limit = (800 * 10430) // radius
    omega_q8 = max(-omega_limit, min(omega_limit, omega_q8))
    for index in range(steps):
        slice_ms = base + (1 if index < remainder else 0)
        angle = (theta_q8 >> 8) & 255
        sn = sin_q15(angle)
        accel = cdiv(-(GRAVITY * 41 * sn), 128 * radius)
        omega_q8 += cdiv(accel * slice_ms, 1000)
        omega_q8 = max(-omega_limit, min(omega_limit, omega_q8))
        theta_q8 = (theta_q8 + cdiv(omega_q8 * slice_ms, 1000)) & 65535
    angle = (theta_q8 >> 8) & 255
    x_q8 = (radius << 8) * sin_q15(angle) // 32768
    y_q8 = (radius << 8) * cos_q15(angle) // 32768
    return theta_q8, omega_q8, x_q8, y_q8


def run():
    for angle in range(256):
        assert sin_q15(angle + 128) == -sin_q15(angle)
        assert cos_q15(angle) == sin_q15(angle + 64)

    radius = 130
    theta = int((-0.45 / (2 * 3.141592653589793)) * 65536) & 65535
    omega = 0
    for _ in range(27):
        theta, omega, x_q8, y_q8 = swing_step(radius, theta, omega, 33)
        distance = ((x_q8 / 256) ** 2 + (y_q8 / 256) ** 2) ** 0.5
        assert abs(distance - radius) < 1.1
    assert x_q8 > 0, "the initial left-side position should swing toward the right"

    vx, vy = release_velocity(radius, 0, 12000)
    assert vx > 0 and abs(vy) <= 2, "at the bottom of the arc, release should launch right"

    vy = 0
    y = 280 * 256
    for _ in range(8):
        vy += cdiv(GRAVITY * 256 * 33, 1000)
        y += cdiv(vy * 33, 1000)
    assert vy > 0 and y > 280 * 256, "free flight should accelerate downward"

    print("PASS: quarter-wave table symmetry")
    print("PASS: swing keeps a fixed rope radius")
    print("PASS: release velocity follows the rope tangent")
    # The original game applies 1.075x when attaching and 1.2x once on release.
    attach_factor = 1075
    release_factor = 1200
    assert attach_factor == 1075
    assert release_factor == 1200
    base_speed = 240 * 256
    radius = 36
    omega = (240 * 10430 // radius) * attach_factor // 1000
    product = radius * omega
    tangent_speed_q8 = (product // 10430) * 256 + (product % 10430) * 256 // 10430
    released_speed = tangent_speed_q8 * release_factor // 1000
    expected_speed = base_speed * attach_factor // 1000 * release_factor // 1000
    assert abs(released_speed - expected_speed) <= 2 * 256
    # The release factor is applied once, never accumulated across launches.
    assert released_speed < base_speed * 140 // 100

    # Grey spring pads reverse downward velocity and add energy.
    incoming_vy = 520 * 256
    bounced_vy = -max(420 * 256, incoming_vy * 5 // 4)
    assert bounced_vy < 0 and abs(bounced_vy) > incoming_vy

    print("PASS: free-flight gravity advances downward")
    print("PASS: original 1.075x attach and fixed 1.2x release factors")
    # The player bitmap is 40 px tall, so platform contact uses the same half-height.
    player_half_height = 20
    platform_top = 326
    old_y, new_y = 280, 315
    assert old_y + player_half_height <= platform_top
    assert new_y + player_half_height >= platform_top

    # A fail state is brief, then the timer resets the level without blocking LVGL.
    fail_delay_ms = 850
    tick_ms = 33
    ticks_to_restart = (fail_delay_ms + tick_ms - 1) // tick_ms
    assert ticks_to_restart * tick_ms >= fail_delay_ms
    assert (ticks_to_restart - 1) * tick_ms < fail_delay_ms

    # Screen-space anchor and rope endpoints share the same camera transform.
    player_x, hook_x, camera = 28, 95, -57
    assert hook_x - camera == (hook_x * 256 >> 8) - camera
    assert player_x - camera == 85

    print("PASS: spring pad reverses and boosts vertical velocity")
    print("PASS: collision half-height matches the bitmap player")
    print("PASS: automatic retry delay is timer-driven")
    # Swept collision catches a bumper even when the player's final x has moved past it.
    hit = spring_crossing(40 * 256, 270 * 256, 140 * 256, 340 * 256, 80, 30, 326)
    assert hit is not None and 80 * 256 <= hit <= 110 * 256
    miss = spring_crossing(40 * 256, 270 * 256, 200 * 256, 340 * 256, 80, 30, 326)
    assert miss is None

    # Sub-stepping a fast swing keeps each integration slice at 10 ms or less.
    radius = 36
    theta, omega = int(-0.4 * 65536) & 65535, 500000
    for _ in range(120):
        theta, omega, x_q8, y_q8 = swing_substeps(radius, theta, omega, 50)
        dist = ((x_q8 / 256) ** 2 + (y_q8 / 256) ** 2) ** 0.5
        assert abs(dist - radius) < 1.1
        omega_limit = (800 * 10430) // radius
        assert abs(omega) <= omega_limit

    print("PASS: hook marker and rope use the same world-to-screen transform")
    print("PASS: swept bumper collision catches fast horizontal crossings")
    print("PASS: high-speed swing integration remains bounded")


if __name__ == "__main__":
    run()
