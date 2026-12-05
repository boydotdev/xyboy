"""Write docs/xyscreen/vectors.json from the protocol reference (xyscreen.py).

    python3 tools/xyscreen/vectors.py FRAMES.565|- [--check]

FRAMES.565 is a tools/screens render of Maul as N x 480x224 RGB565 LE row-major
frames (the #2674 conversion: 480x220 PNGs with two black rows above and below).
Frames 45 and 46 are a knob turn; `-` takes those two from the committed vectors.json. --check regenerates in memory, compares with the
committed file and runs the self-test (decode every message back to its frame).
"""
import base64, hashlib, json, struct, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
import xyscreen as x

OUT = Path(__file__).resolve().parents[2] / 'docs/xyscreen/vectors.json'


def xorshift_frame(seed):
    s, px = seed, []
    for _ in range(x.WIDTH * x.HEIGHT):
        s ^= (s << 13) & 0xFFFFFFFF
        s ^= s >> 17
        s ^= (s << 5) & 0xFFFFFFFF
        px.append(s & 0xFFFF)
    return px


def b64(frame):
    return base64.b64encode(struct.pack('<%dH' % len(frame), *frame)).decode()


def tile_case(name, pixels):
    return {'name': name, 'pixels': struct.pack('<256H', *pixels).hex(), 'encoded': x.encode_tile(pixels).hex()}


def build(source):
    if source == '-':
        old = json.loads(OUT.read_text())['frames']
        frame = {45: old['maul45'], 46: old['maul46']}
        get = lambda i: list(struct.unpack('<%dH' % (x.WIDTH * x.HEIGHT), base64.b64decode(frame[i])))
    else:
        raw = Path(source).read_bytes()
        assert len(raw) // (x.WIDTH * x.HEIGHT * 2) > 46
        get = lambda i: list(struct.unpack_from('<%dH' % (x.WIDTH * x.HEIGHT), raw, i * x.WIDTH * x.HEIGHT * 2))
    key, turn, noise = get(45), get(46), xorshift_frame(2675)
    frames = {'maul45': key, 'maul46': turn}
    grad = [(i * 37) & 0xFFFF for i in range(256)]
    collide = []                       # two colours that share a cache slot, alternating
    a = 0x1234
    b = next(c for c in range(1, 65536) if c != a and x.tile_hash(c) == x.tile_hash(a))
    for i in range(256):
        collide.append(a if (i // 3) % 2 == 0 else b)
    tiles = [
        tile_case('black', [0] * 256),
        tile_case('solid', [0xF800] * 256),
        tile_case('run boundary 59/60/61', [0] * 59 + [0x07E0] * 60 + [0x001F] * 61 + [0xFFFF] * 76),
        tile_case('two-colour text', [0xFFFF if (i * 7) % 11 < 4 else 0 for i in range(256)]),
        tile_case('index reuse', [[0x1111, 0x2222, 0x3333, 0x4444][i % 4] for i in range(256)]),
        tile_case('hash collision', collide),
        tile_case('gradient (no repeats)', grad),
        tile_case('noise (worst case)', x.tile_pixels(noise, 0)),
        tile_case('maul tile 200', x.tile_pixels(key, 200)),
    ]
    cases = []
    def frame_case(name, frame_id, previous, tiles, seq, time_ms, dropped=0, complete=True, frame=None):
        frame = frame if frame is not None else frames[frame_id]
        msgs = x.encode_frame(frame, tiles, seq, time_ms, dropped, complete)
        cases.append({'name': name, 'frame': frame_id, 'previous': previous, 'tiles': tiles, 'seq': seq,
                      'time_ms': time_ms, 'dropped': dropped, 'complete': complete,
                      'messages': [m.hex() for m in msgs]})
    frame_case('keyframe (Maul, from black)', 'maul45', None, x.changed_tiles(None, key), 0, 1000)
    frame_case('knob turn (Maul delta)', 'maul46', 'maul45', x.changed_tiles(key, turn), 1, 1017)
    frame_case('worst-case tiles, partial, time wrap', {'xorshift32': 2675}, None, [0, 1, 2, 419], 127,
               0x0FFFFFFF, dropped=3, complete=False, frame=noise)
    frame_case('heartbeat (no tiles)', 'maul46', 'maul46', [], 2, 2017)
    commands = {
        'hello': x.host(x.HELLO), 'start 30 fps': x.host(x.START, 30), 'start default': x.host(x.START, 0),
        'start 30 fps, budget 4 ms': x.host(x.START, 30, 16),
        'stop': x.host(x.STOP), 'keepalive': x.host(x.KEEPALIVE), 'keyframe': x.host(x.KEYFRAME),
        'key 10 down': x.host(x.KEY, 10, 1), 'key 10 up': x.host(x.KEY, 10, 0),
        'knob 0 -3': x.host(x.KNOB, 0, -3), 'knob 3 +5': x.host(x.KNOB, 3, 5),
        'knob 1 -64': x.host(x.KNOB, 1, -64), 'knob 2 +63': x.host(x.KNOB, 2, 63),
    }
    device = {
        'hello_reply idle': x.hello_reply('open-xy mirror 4', streaming=False),
        'hello_reply streaming': x.hello_reply('open-xy mirror 4', streaming=True),
        'stopped host': x.message(x.STOPPED, bytes([x.STOP_HOST])),
        'stopped timeout': x.message(x.STOPPED, bytes([x.STOP_TIMEOUT])),
        'stopped disconnect': x.message(x.STOPPED, bytes([x.STOP_DISCONNECT])),
        'stats': x.stats(window_ms=1000, presents=60, scans=30, frames=30, tiles=517, bytes=104857,
                         scan_avg=700000, scan_max=1234567, work_avg=1100000, work_max=3400000, ring_min=6100,
                         budget=800000),
        'stats saturated': x.stats(window_ms=0x3FFF, presents=0x3FFF, bytes=0x0FFFFFFF, work_max=0x0FFFFFFF),
    }
    return {
        'protocol': 1,
        'about': 'xyscreen v1 test vectors, written by xyboy tools/xyscreen/vectors.py from xyscreen.py. '
                 'Frames: base64 of 480x224 RGB565 little-endian, row-major. Tile pixels: 256 u16 LE, '
                 'column-major within the tile. A {"xorshift32": seed} frame is generated: s ^= s<<13; '
                 's ^= s>>17; s ^= s<<5 (u32), pixel = s & 0xFFFF, once per pixel in row-major order. '
                 'Painting a case\'s messages over its previous frame (black when null) must give its frame '
                 'on every listed tile.',
        'frames': {k: b64(v) for k, v in frames.items()},
        'frame_sha256': {k: hashlib.sha256(struct.pack('<%dH' % len(v), *v)).hexdigest() for k, v in frames.items()},
        'tiles': tiles,
        'frames_cases': cases,
        'host_commands': {k: v.hex() for k, v in commands.items()},
        'device_messages': {k: v.hex() for k, v in device.items()},
    }


def self_test(v):
    frames = {k: list(struct.unpack('<%dH' % (x.WIDTH * x.HEIGHT), base64.b64decode(b))) for k, b in v['frames'].items()}
    for t in v['tiles']:
        px = list(struct.unpack('<256H', bytes.fromhex(t['pixels'])))
        got, end = x.decode_tile(bytes.fromhex(t['encoded']))
        assert got == px and end == len(t['encoded']) // 2, t['name']
    for c in v['frames_cases']:
        frame = xorshift_frame(c['frame']['xorshift32']) if isinstance(c['frame'], dict) else frames[c['frame']]
        canvas = list(frames[c['previous']]) if c['previous'] else [0] * (x.WIDTH * x.HEIGHT)
        msgs = [bytes.fromhex(m) for m in c['messages']]
        assert all(len(m) <= x.MAX_MESSAGE for m in msgs), c['name']
        sent = []
        for m in msgs[:-1]:
            p = x.apply(canvas, m)
            assert p['type'] == 'tiles' and p['seq'] == c['seq']
            sent += [t for t, _ in p['tiles']]
        end = x.parse(msgs[-1])
        assert end['type'] == 'frame' and end['tiles'] == len(sent) and sent == c['tiles'], c['name']
        for t in c['tiles']:
            assert x.tile_pixels(canvas, t) == x.tile_pixels(frame, t), (c['name'], t)
        if c['complete']:
            assert canvas == frame, c['name']
    for k, m in {**v['host_commands'], **v['device_messages']}.items():
        x.parse(bytes.fromhex(m))
    return True


if __name__ == '__main__':
    v = build(sys.argv[1])
    self_test(v)
    text = json.dumps(v, indent=1) + '\n'
    if '--check' in sys.argv:
        same = OUT.read_text() == text
        print('vectors.json', 'matches' if same else 'DIFFERS from', 'the reference')
        sys.exit(0 if same else 1)
    OUT.write_text(text)
    print('wrote', OUT, len(text), 'bytes;',
          ', '.join('%s: %d msgs %d B' % (c['name'], len(c['messages']), sum(len(m) // 2 for m in c['messages']))
                    for c in v['frames_cases']))
