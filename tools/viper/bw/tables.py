#!/usr/bin/env python3
"""Prints the Shard storm screen's table for machines/viper/tables.h (task 2731 spec).

    python3 tools/viper/bw/tables.py

kPop: the note's pop, 1 - the step response of a spring at 60 rad/s with damping 0.55, Q15, at
17 points 16 ms apart (0..256 ms). It starts at 1 on the note start, crosses zero at ~37 ms (about
two frames at 60.06 Hz), undershoots by ~12 % at ~63 ms and has settled by ~200 ms. Indexed by
`along(kPop, age_ms << 8)` for age_ms < 256, else 0.
"""
import math

W, Z = 60.0, 0.55


def pop(t):
    wd = W * math.sqrt(1 - Z * Z)
    return math.exp(-Z * W * t) * (math.cos(wd * t) + Z * W / wd * math.sin(wd * t))


def table():
    return [max(-32768, min(32767, round(32767 * pop(i * 0.016)))) for i in range(17)]


def fan_sines():
    # Exact draw::sine first-quadrant interpolation; avoids its general-angle divisions per shard.
    degrees = [round(1024 * math.sin(math.radians(i))) for i in range(91)]
    return [degrees[a // 10] + (degrees[min(90, a // 10 + 1)] - degrees[a // 10]) * (a % 10) // 10
            for a in range(901)]


if __name__ == '__main__':
    print('// The note pop (task 2731): 1 - a 60 rad/s, 0.55-damped spring step, Q15, 0..256 ms in 16 ms steps.')
    print('const opxy::i32 kPop[17] = {' + ', '.join(map(str, table())) + '};')
