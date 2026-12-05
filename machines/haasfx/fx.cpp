#include "core.h"
// Haas (#2757): the track FX twin of the Haas knob on 808lab, Reese and Hoover.
// One channel of the send a hair late: at most 0.68 ms, where left and right
// still fuse into one image that leans toward the earlier side. Haas follows
// 30 sin(2 pi Haas) samples: 0 and 100 % centred, 25 % the right leads, 75 %
// the left leads, so a sweep or an LFO ramp turns through the image without a
// jump; fractional and ramped per sample, so it glides. Dry is the source's
// own level beside the return (machine.json dryParameter): a track sent fully
// with Dry 0 is moved as a whole, as by an insert.
namespace haasfx {
void initialize(State& s) { s = State(); }
void process(State& s, opxy::Channel left, opxy::Channel right, opxy::Parameters p) {
    opxy::haas::process(s.send, opxy::haas::offset(p[0]), left, right);
}
}
