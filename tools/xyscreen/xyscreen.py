"""xyscreen protocol v1 reference (docs/xyscreen/protocol.md).

Pure Python, no dependencies. The firmware (open-xy sdk/platform/opxy-1.2.0/mirror*.cpp)
and the web app (xyscreen/proto.js) must produce and accept exactly these bytes;
vectors.py writes docs/xyscreen/vectors.json from this file.
"""

WIDTH, HEIGHT, TILE = 480, 224, 16
TILES_X, TILES_Y = WIDTH // TILE, HEIGHT // TILE            # 30 x 14
TILE_COUNT = TILES_X * TILES_Y                             # 420
VISIBLE = (0, 2, 480, 220)                                 # x, y, w, h on the glass (unverified offset)
MAX_MESSAGE = 1024                                         # bytes, F0..F7 inclusive
MAX_TILES_PER_MESSAGE = 127
HEADER = bytes([0xF0, 0x7D, 0x58, 0x01])                   # SysEx, non-commercial ID, 'X', version 1
PROTOCOL = 1
FORMAT_RGB565 = 1
MAX_FPS = 60
RUN_MAX = 60

# Host -> device
HELLO, START, STOP, KEEPALIVE, KEYFRAME, KEY, KNOB = 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07
# Device -> host
HELLO_REPLY, TILES, FRAME, STOPPED, STATS = 0x41, 0x42, 0x43, 0x44, 0x45
STOP_HOST, STOP_TIMEOUT, STOP_DISCONNECT = 0, 1, 2
CAP_FRAMES, CAP_KEYS, CAP_KNOBS = 1, 2, 4
FLAG_COMPLETE = 1
BUDGET_STEP_MS = 0.25                                      # START's optional encode budget unit
STATS_FIELDS = (('window_ms', 14), ('presents', 14), ('scans', 14), ('frames', 14), ('tiles', 14), ('bytes', 28),
                ('scan_avg', 28), ('scan_max', 28), ('work_avg', 28), ('work_max', 28), ('ring_min', 14),
                ('budget', 28))                            # cycles at 400 MHz for scan/work/budget


def tile_hash(c):
    """Index-cache slot of an RGB565 value: top 6 bits of c * 0x9E3779B1 (mod 2^32)."""
    return ((c * 0x9E3779B1) & 0xFFFFFFFF) >> 26


def tile_pixels(frame, t):
    """The 256 pixels of tile t, column-major (x outer, y inner), from a row-major frame."""
    x0, y0 = (t % TILES_X) * TILE, (t // TILES_X) * TILE
    return [frame[(y0 + y) * WIDTH + x0 + x] for x in range(TILE) for y in range(TILE)]


def encode_tile(pixels):
    assert len(pixels) == TILE * TILE
    out, cache, prev, run = bytearray(), [0] * 64, 0, 0
    for c in pixels:
        if c == prev:
            run += 1
            if run == RUN_MAX:
                out.append(0x40 + run - 1)
                run = 0
            continue
        if run:
            out.append(0x40 + run - 1)
            run = 0
        h = tile_hash(c)
        if cache[h] == c:
            out.append(h)
        else:
            out += bytes([0x7C | (c >> 14), (c >> 7) & 0x7F, c & 0x7F])
            cache[h] = c
        prev = c
    if run:
        out.append(0x40 + run - 1)
    return bytes(out)


def decode_tile(data, at=0):
    """Decode one tile's ops starting at data[at]; returns (pixels, next offset)."""
    px, cache, prev = [], [0] * 64, 0
    while len(px) < TILE * TILE:
        b = data[at]
        if b < 0x40:
            prev = cache[b]
            px.append(prev)
            at += 1
        elif b < 0x7C:
            n = b - 0x40 + 1
            if len(px) + n > TILE * TILE:
                raise ValueError('run crosses the tile end')
            px += [prev] * n
            at += 1
        elif b < 0x80:
            prev = ((b & 3) << 14) | (data[at + 1] << 7) | data[at + 2]
            if data[at + 1] > 0x7F or data[at + 2] > 0x7F:
                raise ValueError('8-bit byte in tile data')
            cache[tile_hash(prev)] = prev
            px.append(prev)
            at += 3
        else:
            raise ValueError('8-bit byte in tile data')
    return px, at


def u14(v):
    assert 0 <= v < 1 << 14
    return bytes([v >> 7, v & 0x7F])


def u28(v):
    assert 0 <= v < 1 << 28
    return bytes([(v >> 21) & 0x7F, (v >> 14) & 0x7F, (v >> 7) & 0x7F, v & 0x7F])


def message(kind, body=b''):
    assert all(b < 0x80 for b in body)
    return HEADER + bytes([kind]) + bytes(body) + b'\xf7'


def encode_frame(frame, tiles, seq, time_ms, dropped=0, complete=True):
    """Messages for one frame: TILES messages packing `tiles` in the given order, then FRAME."""
    out, records, size = [], [], 8          # 4 header + type + seq + count + F7
    def flush():
        nonlocal records, size
        if records:
            out.append(message(TILES, bytes([seq & 0x7F, len(records)]) + b''.join(records)))
        records, size = [], 8
    for t in tiles:
        record = u14(t) + encode_tile(tile_pixels(frame, t))
        if size + len(record) > MAX_MESSAGE or len(records) == MAX_TILES_PER_MESSAGE:
            flush()
        records.append(record)
        size += len(record)
    flush()
    flags = FLAG_COMPLETE if complete else 0
    out.append(message(FRAME, bytes([seq & 0x7F]) + u14(len(tiles)) + u28(time_ms & 0xFFFFFFF)
                       + bytes([flags]) + u14(min(dropped, 0x3FFF))))
    return out


def changed_tiles(previous, frame):
    """Tiles whose pixels differ; every tile when there is no previous frame."""
    return [t for t in range(TILE_COUNT)
            if previous is None or tile_pixels(previous, t) != tile_pixels(frame, t)]


def hello_reply(build, streaming=False, caps=CAP_FRAMES | CAP_KEYS | CAP_KNOBS):
    text = build.encode('ascii')
    assert len(text) < 128 and all(b < 0x80 for b in text)
    body = (bytes([PROTOCOL]) + u14(caps) + u14(WIDTH) + u14(HEIGHT) + b''.join(u14(v) for v in VISIBLE)
            + bytes([TILE, FORMAT_RGB565, MAX_FPS]) + u14(MAX_MESSAGE) + bytes([1 if streaming else 0, len(text)]) + text)
    return message(HELLO_REPLY, body)


def stats(**fields):
    """STATS: the device's cost report (protocol "Device cost"); missing fields are 0."""
    return message(STATS, b''.join((u14 if bits == 14 else u28)(fields.get(k, 0)) for k, bits in STATS_FIELDS))


def host(kind, *args):
    """Host -> device commands. KNOB delta is -64..63, sent as 7-bit two's complement."""
    if kind == KNOB:
        encoder, delta = args
        assert 0 <= encoder < 4 and -64 <= delta <= 63
        return message(KNOB, bytes([encoder, delta & 0x7F]))
    return message(kind, bytes(args))


def parse(msg):
    """Decode any v1 message into a dict; raises on anything malformed."""
    if msg[:4] != HEADER or msg[-1] != 0xF7 or len(msg) < 6:
        raise ValueError('not an xyscreen v1 message')
    kind, body = msg[4], msg[5:-1]
    if any(b > 0x7F for b in body):
        raise ValueError('8-bit byte in body')
    g14 = lambda i: body[i] << 7 | body[i + 1]
    if kind == TILES:
        seq, n, at, tiles = body[0], body[1], 2, []
        for _ in range(n):
            t = g14(at)
            if t >= TILE_COUNT:
                raise ValueError('tile index out of range')
            px, at = decode_tile(body, at + 2)
            tiles.append((t, px))
        if at != len(body):
            raise ValueError('trailing bytes after tiles')
        return {'type': 'tiles', 'seq': seq, 'tiles': tiles}
    if kind == FRAME:
        return {'type': 'frame', 'seq': body[0], 'tiles': g14(1),
                'time_ms': body[3] << 21 | body[4] << 14 | body[5] << 7 | body[6],
                'complete': bool(body[7] & FLAG_COMPLETE), 'dropped': g14(8)}
    if kind == HELLO_REPLY:
        return _hello(body)
    if kind == STOPPED:
        return {'type': 'stopped', 'reason': body[0]}
    if kind == STATS:
        out, at = {'type': 'stats'}, 0
        for k, bits in STATS_FIELDS:
            out[k] = g14(at) if bits == 14 else body[at] << 21 | body[at + 1] << 14 | body[at + 2] << 7 | body[at + 3]
            at += bits // 7
        if at != len(body):
            raise ValueError('STATS length')
        return out
    names = {HELLO: 'hello', START: 'start', STOP: 'stop', KEEPALIVE: 'keepalive', KEYFRAME: 'keyframe'}
    if kind in names:
        return {'type': names[kind], 'args': list(body)}
    if kind == KEY:
        return {'type': 'key', 'code': body[0], 'down': bool(body[1])}
    if kind == KNOB:
        return {'type': 'knob', 'encoder': body[0], 'delta': body[1] - 128 if body[1] & 0x40 else body[1]}
    raise ValueError('unknown message type %#x' % kind)


def _hello(body):
    g14 = lambda i: body[i] << 7 | body[i + 1]
    n = body[21]
    return {'type': 'hello_reply', 'protocol': body[0], 'caps': g14(1), 'width': g14(3), 'height': g14(5),
            'visible': [g14(7), g14(9), g14(11), g14(13)], 'tile': body[15], 'format': body[16],
            'max_fps': body[17], 'max_message': g14(18), 'streaming': bool(body[20]),
            'build': bytes(body[22:22 + n]).decode('ascii')}


def apply(canvas, msg):
    """Paint a TILES message into a row-major canvas (what a host does)."""
    p = parse(msg)
    for t, px in p.get('tiles', []):
        x0, y0 = (t % TILES_X) * TILE, (t // TILES_X) * TILE
        for i, c in enumerate(px):
            canvas[(y0 + i % TILE) * WIDTH + x0 + i // TILE] = c
    return p
