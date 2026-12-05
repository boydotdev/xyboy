#include "display.h"
#include <opxy/haas.hpp>
#include "dirtview.h"
#include "shape.h"
#include "wall.h"

// Raked map: retained perspective cells, modeled energy and 1.6 seconds of history.
namespace hoover {
namespace {
using opxy::i32;
using opxy::u32;
using namespace opxy::draw;
using dirtview::cos14;
using dirtview::sin14;

// The 0 dB line: a plain saw's fundamental at the voice's level hold
// (0.85 of half scale, Q12 3481), as log2 of its power (Q24), Q8.
const i32 kReference = 6024;
// The display's dB range over its energy range, Q8: 40 dB.
const i32 kRange = 40 << 8;
// The display's slope, as analyzers show one, dB Q8 an octave from the
// fundamental: a saw falls 6 dB an octave, so its upper partials still read.
const i32 kSlope = 5 << 8;

// "60%": a control as whole percent.
void percent(char* out, i32 control) {
    const u32 p = ((position(control) * 100u) + 32768u) >> 16;
    char text[6];
    u32 n = 0;
    if (p >= 100) text[n++] = '1';
    if (p >= 10) text[n++] = static_cast<char>('0' + p / 10 % 10);
    text[n++] = static_cast<char>('0' + p % 10);
    text[n++] = '%';
    text[n] = 0;
    copy(out, header_capacity, text);
}
// Dive: where the swoop starts, "+12st" above, "-7st" below, "+.3st" under
// a semitone, "0st" at the centre.
void semitones(char* out, i32 control) {
    const Swoop s = swoop(control);
    char text[8];
    u32 n = 0;
    if (!s.direction) {
        text[n++] = '0';
    } else {
        const u32 depth = along(kDiveDepth, s.amount);  // semitones Q16
        text[n++] = s.direction > 0 ? '+' : '-';
        if (depth < 62259) {  // under 0.95: tenths
            text[n++] = '.';
            text[n++] = static_cast<char>('0' + ((depth * 10 + 32768) >> 16));
        } else {
            const u32 whole = (depth + 32768) >> 16;
            if (whole >= 10) text[n++] = static_cast<char>('0' + whole / 10);
            text[n++] = static_cast<char>('0' + whole % 10);
        }
    }
    text[n++] = 's';
    text[n++] = 't';
    text[n] = 0;
    copy(out, header_capacity, text);
}

// Per Q10 second, a per-sample phase increment (44100 / 1024 samples).
u32 per_unit(u32 increment) { return increment * 43u + (increment * 17u >> 8); }
// The swoop in octaves Q12, from semitones Q16.
i32 octaves(i32 semitones) { return semitones * 341 >> 16; }
// The frequency axis: x (Q10 pixels) of a partial log2(u) octaves above the
// sub octave (u in half-fundamentals), mel-like (wall.h); far off either edge
// beyond the table.
i32 axis(i32 octave) {
    const i32 at = octave - wall::kLow;
    if (at < 0) return -64 * unit;
    const i32 i = at >> 9;
    if (i >= 73) return 640 * unit;
    return wall::kWarp[i] + ((wall::kWarp[i + 1] - wall::kWarp[i]) * (at & 511) >> 9);
}

// log2(x), Q8, for x > 0.
i32 log2q8(u32 x) {
    // The top set bit by halving (firmware links no libgcc count-leading-zeros).
    i32 top = 0;
    if (x >> 16) { top += 16; }
    if (x >> (top + 8)) top += 8;
    if (x >> (top + 4)) top += 4;
    if (x >> (top + 2)) top += 2;
    if (x >> (top + 1)) top += 1;
    const u32 mantissa = top >= 4 ? (x >> (top - 4)) & 15 : (x << (4 - top)) & 15;
    return top * 256 + wall::kLogFraction[mantissa];
}
// A MIDI note's per-sample phase increment, 2^32 a cycle.
u32 increment(u32 note) {
    u32 octave = 0;
    while (note >= 12) {
        note -= 12;
        ++octave;
    }
    return wall::kTopIncrement[note] >> (10 - (octave > 10 ? 10 : octave));
}
// The voice's own increment scaling (engine.cpp): increment times a Q12
// ratio, held at the 8.3 kHz ceiling, which silences a stacked layer.
const u32 kLayerCeiling = 0x30000000u;
u32 scaled(u32 increment, u32 r) {
    if ((increment >> 16) * r >= kLayerCeiling >> 4) return kLayerCeiling;
    return (increment >> 12) * r + ((increment & 4095) * r >> 12);
}
// |re + i im| within 4 %, Q14 (alpha max plus beta min).
i32 magnitude(i32 re, i32 im) {
    if (re < 0) re = -re;
    if (im < 0) im = -im;
    return re > im ? (re * 123 + im * 51) >> 7 : (im * 123 + re * 51) >> 7;
}

// Each layer's spacing on the half-fundamental grid: the note is on every
// second line, the sub octave every line, the octave every fourth, the fifth
// every third (shape.h's order).
// Noise's grain amplitude along the knob (0..255 of the field): front-loaded,
// so the first quarter already shows, the way the hiss is heard from the
// first detent; its top is the old one (255), so full Noise looks as it did.
const u32 kGrain[17] = {0, 130, 165, 185, 200, 212, 222, 230, 237, 243, 247, 250, 252, 254, 255, 255, 255};
const u32 kEvery[4] = {2, 1, 4, 3};

// What one sample sees of the voice.
struct Knobs { u32 morph, stack, ensemble, noise, squash, drive; };

// Heights and hiss floors in Q4 screen pixels.
void sample(Spectrum& row, DisplayState& s, const Knobs& k, u32 held, u32 first, u32 last) {
    for (u32 j=first;j<last;++j) row.h[j]=0;

    // Morph: the second saw's weight and offset, as the voice runs them.
    const i32 blend = static_cast<i32>(k.morph >> 1);  // Q15
    const u32 width = pwm_width(s.pwm, k.morph);
    // Stack: the layers' levels and the voice's loudness hold (engine.cpp).
    u32 level[4], extra = 0;
    for (u32 l = 0; l < 4; ++l) {
        level[l] = layer_level(k.stack, l);
        if (l) extra += level[l];
    }
    const u32 denominator = ((4096 + (static_cast<u32>(blend) >> 3)) * (4096 + (extra * 9 >> 4))) >> 12;
    const u32 norm = 14260633u / denominator;  // Q12
    const i32 spread = static_cast<i32>(k.stack * 11796u >> 16);  // semitones Q16
    // The note, swooping, and each layer's gain and detune from the grid
    // (its share of the spread, as a ratio deviation Q16).
    const u32 base = increment(s.note);
    const u32 note = scaled(base, ratio(s.dive));
    i32 gain[4];
    for (u32 l = 0; l < 4; ++l) {
        const i32 offset = spread * kSpread[l] / 8;
        gain[l] = static_cast<i32>(level[l] * norm >> 12);  // Q12
        if (l && scaled(base, ratio((kInterval[l] << 16) + offset + s.dive)) == kLayerCeiling) gain[l] = 0;
    }

    const u32 half = note >> 1;
    // Noise: hiss above about 900 Hz, its level breathing with the voice.
    const i32 hiss_level = dirt::along(dirt::kNoiseLevel, k.noise);  // Q15 of the voice
    const i32 breathe = 819 + (s.dirt.loud * 3277 >> 12);            // 0.2 at rest, Q12
    const i32 hiss = (hiss_level * 3481 >> 17) * breathe >> 12;      // amplitude Q12 at a line (a quarter)
    const u32 low = 43826400u, high = 87652801u;                     // 450 and 900 Hz

    // Squash: the gain it holds now (the jaws' spring) and its make-up, in dB,
    // and how much it flattens the beating (its slope).
    const i32 held_gain = 4096 - (clamp(s.dirt.bite, 0, 6144) * 683 >> 10);  // bite = (4096 - gain) 24 / 16
    const i32 squash_gain = dirt::along(dirt::kSquashMakeup, k.squash) * held_gain >> 12;  // Q12
    // The voice's loudness (eased, a ghost at -12 dB at rest) and Squash, as one dB offset.
    const i32 loudness = 1028 + (s.dirt.loud * 3068 >> 12);  // Q12
    const i32 offset_db = wall::kChord[held > 8 ? 8 : held] + ((log2q8(static_cast<u32>(loudness)) - 3072) * 1541 >> 8) +
                          ((log2q8(static_cast<u32>(squash_gain)) - 3072) * 1541 >> 8);  // dB Q8
    // Drive: a tilt of up to about 3 dB an octave from the fundamental, the
    // clipper's push in octaves times its wet share.
    const i32 push = dirt::drive_push(k.drive);  // Q8
    const i32 tilt = k.drive ? (log2q8(static_cast<u32>(push)) - 2048) * 230 >> 8 : 0;  // dB Q8 per octave
    // A loud voice drives the clipper harder than its quiet tail or the ghost.
    const i32 tilt_share = k.drive ? dirt::drive_mix(k.drive) * (1024 + (s.dirt.loud * 3 >> 2)) >> 12 : 0;  // Q12

    // Morph's notch on harmonic m of any layer: |1 - blend e^(i 2 pi m width)|, Q14.
    i32 notch[wall::kLines + 1];
    notch[0] = 0;
    for (u32 m = 1, turn = width; m <= last; ++m, turn += width)
        notch[m] = blend ? clamp(magnitude(16384 - (blend * cos14(turn) >> 15), blend * sin14(turn) >> 15), 2914, 32768) : 16384;
    u32 frequency = 0, thirds = 0, third = 0;
    for (u32 line = 1; line <= wall::kLines; ++line) {
        if (half >= 0x80000000u - frequency) break;  // this line and those above are past Nyquist
        frequency += half;
        if (++third == 3) {
            third = 0;
            ++thirds;
        }
        if (line<=first) continue;
        if (line>last) break;
        // The layers on this line: amplitude Q12, and which layer.
        i32 amplitude[4];
        u32 n = 0;
        for (u32 l = 0; l < 4; ++l) {
            const u32 every = kEvery[l];
            if (!gain[l] || (every == 2 ? line & 1 : every == 4 ? line & 3 : every == 3 ? third : 0)) continue;
            const u32 m = every == 1 ? line : every == 2 ? line >> 1 : every == 4 ? line >> 2 : thirds;
            amplitude[n] = ((static_cast<u32>(gain[l]) * wall::kInverse[m]) >> 16) * notch[m] >> 14;
            ++n;
        }
        if (!n && !hiss) continue;
        i32 power = 0, noise_power = 0;
        for (u32 a = 0; a < n; ++a) power += amplitude[a] * amplitude[a];
        if (hiss && frequency > low) {
            const i32 share = frequency >= high ? 4096 : static_cast<i32>((frequency - low) >> 13) * 784 >> 10;
            noise_power = ((hiss * hiss >> 6) * share) >> 6;
            power += noise_power;
        }
        if (power <= 0) continue;
        i32 db = ((log2q8(static_cast<u32>(power)) - kReference) * 771 >> 8) + offset_db;  // dB Q8
        const i32 above = (wall::kLog[line] - wall::kLog[2]) >> 4;  // octaves Q8, from the fundamental
        db += kSlope * above >> 8;
        if (tilt && line > 2) {
            const i32 lift = (tilt * above >> 8) * tilt_share >> 12;
            db += lift;
        }
        row.h[line - 1] = clamp((db + kRange) * 15 >> 6, 0, 2400);


    }
}

// Resample the half-harmonic grid into the sixteen fixed screen columns.
void cells(opxy::u8* out, const Spectrum& spectrum, const DisplayState& s, const Knobs& k) {
    const i32 tri = static_cast<i32>((s.chorus & 0x80000000u ? ~s.chorus : s.chorus) >> 16);
    const i32 wave = 2*tri-32767;
    const i32 smear = along(wall::kSmear,k.ensemble) * (3277 + ((wave<0?-wave:wave)*819 >> 15)) >> 12;
    const i32 threshold = (log2q8(dirt::squash_threshold(k.squash))-3584)*1541 >> 8;
    // The voice-wide gain (and its pumping) is already in the sample's offset;
    // the lid only flattens what stands above the threshold.
    const i32 lid = clamp((threshold+kRange)*15 >> 6,0,2400);
    const i32 slope = dirt::along(dirt::kSquashSlope,k.squash);
    i32 h[32], x[32];
    for (u32 j=0;j<32;++j) {
        h[j]=spectrum.h[j]+((spectrum.h[j?j-1:j]+spectrum.h[j<31?j+1:j]-2*spectrum.h[j])*(smear*1229 >> 12) >> 12);
        if (k.squash && h[j]>lid) h[j]=lid+((h[j]-lid)*slope >> 12);
        h[j]=clamp(h[j],0,2400);
        x[j]=axis(wall::kLog[j+1]+octaves(s.dive)) >> 10;
    }
    u32 j=1;
    for (u32 c=0;c<16;++c) {
        const i32 px=30+28*c;
        while (j<31 && px>x[j]) ++j;
        i32 v=h[j-1];
        if (px>=x[31]) v=h[31];
        else if (px>x[0] && x[j]>x[j-1]) v+=(h[j]-v)*(px-x[j-1])/(x[j]-x[j-1]);
        // Approximate the study's energy^1.3 with a generated transfer table.
        v=wall::kEnergy[clamp(v >> 5,0,75)];
        // Noise is grain in the field, coherent in time, strongest at the high end.
        if (c>5 && k.noise) {
            const i32 grain=16384+sin14(s.dirt.flow*2u+c*0x6e025babu);
            v += (static_cast<i32>(along(kGrain,k.noise))*(c-5)*grain) >> 22;
        }
        out[c]=static_cast<opxy::u8>(clamp(v,0,255));
    }
}

// Note-off fallback when the host reports no note activity: a note "sounds"
// for this long after it starts, Q10 seconds.
const i32 kAssumedHold = 307;
}

inline void display_reset(DisplayState& state) {
    for (auto& row : state.history) for (auto& cell : row) cell=0;
    for (auto& cell : state.current) cell=0;
    state.age=state.newest=state.half=0;
    state.spectrum={};
    state.pwm = 0x40000000u;
    state.chorus = 0x40000000u;
    state.dive = state.land = state.blocks = 0;
    state.since = 8 << 10;
    state.serial = state.track = state.initialized = 0;
    state.note = 48;
    dirtview::reset(state.dirt);
}

void display(DisplayState& state, const Input& input, Frame& frame) {
    const bool reduced = input.reduced_motion != 0;
    const i32 elapsed = reduced ? 0 : clamp(input.elapsed, 0, 205);  // at most 0.2 s per frame
    Knobs knobs;
    knobs.morph = position(input.slots[0]);
    knobs.stack = position(input.slots[1]);
    knobs.ensemble = position(input.slots[3]);
    knobs.noise = position(input.slots[4]);
    knobs.squash = 0;  // slot 5 is Haas since #2757: no squash to draw
    knobs.drive = position(input.slots[6]);

    // Headers: percent, Dive in semitones, Haas as its leading side and offset;
    // other alternates show their own percent.
    for (u32 c = 0; c < 4; ++c) {
        if (c == 2 && input.shown[2] == 2) semitones(frame.header[2], input.parameters[2]);
        else if (c == 2 && input.shown[2] == 5) opxy::haas::header(frame.header[2], input.parameters[2]);  // Haas
        else percent(frame.header[c], input.parameters[c]);
    }

    // Notes: a new start restarts the swoop from Dive's depth, as the voice does.
    const bool fresh = !state.initialized || state.track != input.track;
    const bool note = !fresh && input.note_serial != state.serial;
    const Swoop dive = swoop(input.slots[2]);
    const i32 start = dive.direction * static_cast<i32>(along(kDiveDepth, dive.amount));
    if (fresh) state.note = 48;
    if (input.highest_note <= 127) state.note = input.highest_note;
    if (fresh || reduced) {
        state.dive = 0;
    } else if (note) {
        state.dive = start;
        state.land = (start < 0 ? -start : start) / 20;
        state.blocks = 0;
        state.since = 0;
    }
    state.track = input.track;
    state.serial = input.note_serial;
    state.since = clamp(state.since + elapsed, 0, 8 << 10);
    const bool held = input.held_notes <= 128 ? input.held_notes != 0 : state.since < kAssumedHold;

    // The swoop falls block by block (64 samples, 1451 us) exactly as the voice's.
    if (state.dive) {
        state.blocks += elapsed * 15625 >> 4;  // microseconds
        const i32 coefficient = static_cast<i32>(along(kDiveCoefficient, dive.amount));
        i32 magnitude = state.dive < 0 ? -state.dive : state.dive;
        while (state.blocks >= 1451 && magnitude) {
            state.blocks -= 1451;
            magnitude = swoop_fall(magnitude, state.land, coefficient);
        }
        state.dive = state.dive < 0 ? -magnitude : magnitude;
    }

    // Sweeps at the voice's own rates (reduced motion: their centres).
    state.pwm += per_unit(along(kPwmRate, knobs.morph)) * static_cast<u32>(elapsed);
    state.chorus += per_unit(along(kChorusRate, knobs.ensemble)) * static_cast<u32>(elapsed);
    if (reduced) state.pwm = state.chorus = 0x40000000u;
    dirtview::update(state.dirt, knobs.squash, held, elapsed, reduced);

    if (fresh) {
        state.age=0; state.newest=0; state.half=0; state.spectrum={};
    }
    // Bounded work: low and high halves alternate, at most 33 ms to refresh all bins.
    sample(state.spectrum,state,knobs,input.held_notes<=128?input.held_notes:(held?1:0),state.half*16,(state.half+1)*16);
    state.half^=1;
    // Columns resample only once both halves are fresh (30 Hz): a column fed by both
    // halves would otherwise step twice per refresh and flicker at the front edge.
    if (!state.half || fresh || state.initialized==1) cells(state.current,state.spectrum,state,knobs);
    // Eight retained samples, 230 ms apart. Current energy is always immediate.
    // History time is independent of note retriggers and dropped GUI frames.
    if (fresh || reduced || state.initialized==1) {
        for (auto& row : state.history) for (u32 c=0;c<16;++c) row[c]=state.current[c];
        state.age=0;
    } else {
        state.age+=elapsed;
        if (state.age>=236) {
            state.age%=236;
            state.newest=(state.newest+7)&7;
            for (u32 c=0;c<16;++c) state.history[state.newest][c]=state.current[c];
        }
    }
    const i32 blend=state.age*1111 >> 8; // 0..1023 over one history period
    // Drive draws the carpet closer: up to 20% larger around its front centre.
    // Inset each filled cell by up to 4% around its own centre so the dark grid
    // seams thicken gently. No strokes or mutable path points are needed.
    const i32 zoom=unit+static_cast<i32>((knobs.drive*205u+32768u) >> 16);
    const i32 inset=static_cast<i32>((knobs.drive*41u+32768u) >> 16);
    const i32 cell_scale=zoom*(unit-inset) >> 10;
    for (u32 r=0;r<8;++r) {
        const i32 cy=50*unit+static_cast<i32>(2*r+1)*158*unit/16;
        const i32 width=290*unit+static_cast<i32>(2*r+1)*158*unit/16;
        const i32 y=(cy*(zoom-cell_scale) >> 10)-208*(zoom-unit);
        const u32 age=7-r;
        const auto* a=age?state.history[(state.newest+age-1)&7]:state.current;
        const auto* b=state.history[(state.newest+age)&7];
        for (u32 c=0;c<16;++c) {
            i32 energy=age ? b[c]+((static_cast<i32>(a[c])-b[c])*blend >> 10) : state.current[c];
            // Depth dims older rows (.75 at the back, 1.19 at the front) and spreads
            // energy over all seven shades: a loud held voice reaches the top two.
            u32 grey=static_cast<u32>((energy*static_cast<i32>(24+2*r)*6+4096) >> 13);
            if (grey>6) grey=6;
            const i32 cx=240*unit+(static_cast<i32>(2*c)-15)*width/32;
            const i32 x=(cx*(zoom-cell_scale) >> 10)-240*(zoom-unit);
            place(frame,r*16+c,x,y,cell_scale,grey,fill_and_stroke);
        }
    }
    state.initialized=fresh?1:2;
    const i32 home=240*unit+((axis(wall::kLog[2]+octaves(state.dive))-240*unit)*zoom >> 10);
    if(home>=18*unit && home<=462*unit) place(frame,kNote,home,216*unit,unit,7,fill_and_stroke);
    else hide(frame,kNote);
    const i32 next=240*unit+((axis(wall::kLog[2]+octaves(start))-240*unit)*zoom >> 10);
    // A start beyond the screen sits on the nearest edge rather than vanishing,
    // so a deep scoop (Rising) still shows where it comes from.
    if(dive.direction) place(frame,kStart,clamp(next,18*unit,462*unit),216*unit,unit,8,fill_and_stroke);
    else hide(frame,kStart);
}
}
