"""Regenerates the sine table in machines/wavestack/sub.h (prints the C++ initializer)."""
import math

N = 2048
values = [round(math.sin(2 * math.pi * i / N) * 32767) for i in range(N)]
print(',\n'.join('    ' + ', '.join(str(v) for v in values[i:i + 16]) for i in range(0, N, 16)))
