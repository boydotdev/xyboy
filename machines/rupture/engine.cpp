#include "core.h"
#include "shape.h"
#include <opxy/dsp.hpp>
#include <opxy/q31.hpp>

// Rupture: a metallic transformation cannon. A phase-warped saw (and a
// burst of high-passed noise on every strike) runs through an asymmetric
// saturator into a short comb with saturated, damped feedback, then a moving
// notch, a key-tracked cut of the dirty lows and a two-band squash, over a
// clean sine sub. Each strike sweeps the exciter's pitch down while the
// comb's teeth rise to the note: "ka-yong". Controls: Metal, Tear, Strike,
// Heat; alternates Hollow, Body, Pattern, Sub. The OP-XY's filter,
// envelopes, LFO, glide, width and sends finish the sound on the track.
namespace rupture {
namespace {
using opxy::i32;
using opxy::u32;

constexpr i32 kTanh[257] = {-32745, -32744, -32742, -32740, -32739, -32737, -32735, -32733, -32731, -32728, -32726, -32723, -32720, -32717, -32714, -32711,
    -32707, -32703, -32699, -32695, -32690, -32685, -32680, -32675, -32669, -32662, -32656, -32648, -32641, -32633, -32624, -32615,
    -32605, -32595, -32583, -32572, -32559, -32546, -32531, -32516, -32500, -32483, -32465, -32446, -32425, -32403, -32380, -32355,
    -32328, -32300, -32270, -32239, -32205, -32169, -32131, -32090, -32047, -32001, -31952, -31900, -31845, -31787, -31725, -31658,
    -31588, -31514, -31435, -31350, -31261, -31166, -31066, -30959, -30846, -30726, -30599, -30464, -30321, -30169, -30009, -29839,
    -29659, -29469, -29267, -29054, -28829, -28592, -28340, -28075, -27796, -27501, -27190, -26863, -26518, -26156, -25775, -25375,
    -24955, -24515, -24053, -23570, -23065, -22537, -21986, -21411, -20812, -20189, -19541, -18869, -18173, -17451, -16706, -15936,
    -15142, -14325, -13486, -12625, -11742, -10840, -9919, -8980, -8025, -7056, -6073, -5079, -4075, -3063, -2045, -1024,
    0, 1024, 2045, 3063, 4075, 5079, 6073, 7056, 8025, 8980, 9919, 10840, 11742, 12625, 13486, 14325,
    15142, 15936, 16706, 17451, 18173, 18869, 19541, 20189, 20812, 21411, 21986, 22537, 23065, 23570, 24053, 24515,
    24955, 25375, 25775, 26156, 26518, 26863, 27190, 27501, 27796, 28075, 28340, 28592, 28829, 29054, 29267, 29469,
    29659, 29839, 30009, 30169, 30321, 30464, 30599, 30726, 30846, 30959, 31066, 31166, 31261, 31350, 31435, 31514,
    31588, 31658, 31725, 31787, 31845, 31900, 31952, 32001, 32047, 32090, 32131, 32169, 32205, 32239, 32270, 32300,
    32328, 32355, 32380, 32403, 32425, 32446, 32465, 32483, 32500, 32516, 32531, 32546, 32559, 32572, 32583, 32595,
    32605, 32615, 32624, 32633, 32641, 32648, 32656, 32662, 32669, 32675, 32680, 32685, 32690, 32695, 32699, 32703,
    32707, 32711, 32714, 32717, 32720, 32723, 32726, 32728, 32731, 32733, 32735, 32737, 32739, 32740, 32742, 32744,
    32745};
// Pack each Q15 value and its next difference into one load.
constexpr u32 tanh_segment(unsigned i) {
    return (static_cast<u32>(kTanh[i + 1] - kTanh[i]) << 16)
         | static_cast<opxy::u16>(kTanh[i]);
}
const u32 kTanhSegments[256] = {
    tanh_segment(0), tanh_segment(1), tanh_segment(2), tanh_segment(3), tanh_segment(4), tanh_segment(5), tanh_segment(6), tanh_segment(7),
    tanh_segment(8), tanh_segment(9), tanh_segment(10), tanh_segment(11), tanh_segment(12), tanh_segment(13), tanh_segment(14), tanh_segment(15),
    tanh_segment(16), tanh_segment(17), tanh_segment(18), tanh_segment(19), tanh_segment(20), tanh_segment(21), tanh_segment(22), tanh_segment(23),
    tanh_segment(24), tanh_segment(25), tanh_segment(26), tanh_segment(27), tanh_segment(28), tanh_segment(29), tanh_segment(30), tanh_segment(31),
    tanh_segment(32), tanh_segment(33), tanh_segment(34), tanh_segment(35), tanh_segment(36), tanh_segment(37), tanh_segment(38), tanh_segment(39),
    tanh_segment(40), tanh_segment(41), tanh_segment(42), tanh_segment(43), tanh_segment(44), tanh_segment(45), tanh_segment(46), tanh_segment(47),
    tanh_segment(48), tanh_segment(49), tanh_segment(50), tanh_segment(51), tanh_segment(52), tanh_segment(53), tanh_segment(54), tanh_segment(55),
    tanh_segment(56), tanh_segment(57), tanh_segment(58), tanh_segment(59), tanh_segment(60), tanh_segment(61), tanh_segment(62), tanh_segment(63),
    tanh_segment(64), tanh_segment(65), tanh_segment(66), tanh_segment(67), tanh_segment(68), tanh_segment(69), tanh_segment(70), tanh_segment(71),
    tanh_segment(72), tanh_segment(73), tanh_segment(74), tanh_segment(75), tanh_segment(76), tanh_segment(77), tanh_segment(78), tanh_segment(79),
    tanh_segment(80), tanh_segment(81), tanh_segment(82), tanh_segment(83), tanh_segment(84), tanh_segment(85), tanh_segment(86), tanh_segment(87),
    tanh_segment(88), tanh_segment(89), tanh_segment(90), tanh_segment(91), tanh_segment(92), tanh_segment(93), tanh_segment(94), tanh_segment(95),
    tanh_segment(96), tanh_segment(97), tanh_segment(98), tanh_segment(99), tanh_segment(100), tanh_segment(101), tanh_segment(102), tanh_segment(103),
    tanh_segment(104), tanh_segment(105), tanh_segment(106), tanh_segment(107), tanh_segment(108), tanh_segment(109), tanh_segment(110), tanh_segment(111),
    tanh_segment(112), tanh_segment(113), tanh_segment(114), tanh_segment(115), tanh_segment(116), tanh_segment(117), tanh_segment(118), tanh_segment(119),
    tanh_segment(120), tanh_segment(121), tanh_segment(122), tanh_segment(123), tanh_segment(124), tanh_segment(125), tanh_segment(126), tanh_segment(127),
    tanh_segment(128), tanh_segment(129), tanh_segment(130), tanh_segment(131), tanh_segment(132), tanh_segment(133), tanh_segment(134), tanh_segment(135),
    tanh_segment(136), tanh_segment(137), tanh_segment(138), tanh_segment(139), tanh_segment(140), tanh_segment(141), tanh_segment(142), tanh_segment(143),
    tanh_segment(144), tanh_segment(145), tanh_segment(146), tanh_segment(147), tanh_segment(148), tanh_segment(149), tanh_segment(150), tanh_segment(151),
    tanh_segment(152), tanh_segment(153), tanh_segment(154), tanh_segment(155), tanh_segment(156), tanh_segment(157), tanh_segment(158), tanh_segment(159),
    tanh_segment(160), tanh_segment(161), tanh_segment(162), tanh_segment(163), tanh_segment(164), tanh_segment(165), tanh_segment(166), tanh_segment(167),
    tanh_segment(168), tanh_segment(169), tanh_segment(170), tanh_segment(171), tanh_segment(172), tanh_segment(173), tanh_segment(174), tanh_segment(175),
    tanh_segment(176), tanh_segment(177), tanh_segment(178), tanh_segment(179), tanh_segment(180), tanh_segment(181), tanh_segment(182), tanh_segment(183),
    tanh_segment(184), tanh_segment(185), tanh_segment(186), tanh_segment(187), tanh_segment(188), tanh_segment(189), tanh_segment(190), tanh_segment(191),
    tanh_segment(192), tanh_segment(193), tanh_segment(194), tanh_segment(195), tanh_segment(196), tanh_segment(197), tanh_segment(198), tanh_segment(199),
    tanh_segment(200), tanh_segment(201), tanh_segment(202), tanh_segment(203), tanh_segment(204), tanh_segment(205), tanh_segment(206), tanh_segment(207),
    tanh_segment(208), tanh_segment(209), tanh_segment(210), tanh_segment(211), tanh_segment(212), tanh_segment(213), tanh_segment(214), tanh_segment(215),
    tanh_segment(216), tanh_segment(217), tanh_segment(218), tanh_segment(219), tanh_segment(220), tanh_segment(221), tanh_segment(222), tanh_segment(223),
    tanh_segment(224), tanh_segment(225), tanh_segment(226), tanh_segment(227), tanh_segment(228), tanh_segment(229), tanh_segment(230), tanh_segment(231),
    tanh_segment(232), tanh_segment(233), tanh_segment(234), tanh_segment(235), tanh_segment(236), tanh_segment(237), tanh_segment(238), tanh_segment(239),
    tanh_segment(240), tanh_segment(241), tanh_segment(242), tanh_segment(243), tanh_segment(244), tanh_segment(245), tanh_segment(246), tanh_segment(247),
    tanh_segment(248), tanh_segment(249), tanh_segment(250), tanh_segment(251), tanh_segment(252), tanh_segment(253), tanh_segment(254), tanh_segment(255)};
const u32 kSvf[25] = {38245066, 45481056, 54085977, 64318724, 76487100, 90957012,
    108163376, 128623023, 152949941, 181873226, 216258142, 257130665,
    305705852, 363420178, 431967661, 513338904, 609860952, 724233682,
    859554694, 1019318243, 1207363038, 1427726011, 1684330454, 1980391516,
    2317352797u};

// Exact division by each Body multiple (period / body) without a divide call.
const opxy::dsp::Reciprocal kBodyDivide[kBodies] = {
    {0xffffffffu / 1, 1}, {0xffffffffu / 2, 2}, {0xffffffffu / 3, 3},
    {0xffffffffu / 4, 4}, {0xffffffffu / 6, 6}, {0xffffffffu / 8, 8}};
const u32 kMinDelay = 24 * 256, kMaxDelay = 480 * 256;  // samples Q8
const i32 kNotchBase = 6873;      // the notch at rest: 400 Hz, octaves above 125 Hz Q12
const i32 kNotchDamp = 1431655765; // its damping, Q 1.5 (Q31)
const i32 kSplit = 337485664;     // the squash crossover, about 1.2 kHz (one-pole, Q31)
const i32 kBias = 9830;           // the saturator's lean, Q15 (0.3)

// Band-limited saw (PolyBLEP), Q15, rising from -1 to 1 over each cycle;
// ramp is the (phase-warped) ramp, and recip turns a phase within one
// increment of the wrap into 0..1.
inline i32 saw(u32 phase, u32 ramp, u32 increment, u32 recip) {
    i32 value = static_cast<i32>(ramp >> 16) - 32768;
    // Corrections are rare (one sample either side of a wrap): tell the
    // compiler so the common path falls straight through.
    if (__builtin_expect(phase < increment, 0)) {
        const i32 x = static_cast<i32>((phase >> 12) * recip >> 15);
        const i32 y = 32768 - (x > 32768 ? 32768 : x);
        const i32 scaled = y * 256;
        value += opxy::q31::multiply(scaled, scaled);
    } else if (__builtin_expect(phase > ~increment, 0)) {
        const i32 x = static_cast<i32>(((0u - phase) >> 12) * recip >> 15);
        const i32 y = 32768 - (x > 32768 ? 32768 : x);
        const i32 scaled = y * 256;
        value -= opxy::q31::multiply(scaled, scaled);
    }
    return value;
}
// One sine cycle, Q15, 2048 steps (plus the wrap).
const opxy::i16 kSine[2049] = {0, 101, 201, 302, 402, 503, 603, 704, 804, 905, 1005, 1106, 1206, 1307, 1407, 1507,
    1608, 1708, 1809, 1909, 2009, 2110, 2210, 2310, 2410, 2511, 2611, 2711, 2811, 2911, 3012, 3112,
    3212, 3312, 3412, 3512, 3612, 3712, 3811, 3911, 4011, 4111, 4210, 4310, 4410, 4509, 4609, 4708,
    4808, 4907, 5007, 5106, 5205, 5305, 5404, 5503, 5602, 5701, 5800, 5899, 5998, 6096, 6195, 6294,
    6393, 6491, 6590, 6688, 6786, 6885, 6983, 7081, 7179, 7277, 7375, 7473, 7571, 7669, 7767, 7864,
    7962, 8059, 8157, 8254, 8351, 8448, 8545, 8642, 8739, 8836, 8933, 9030, 9126, 9223, 9319, 9416,
    9512, 9608, 9704, 9800, 9896, 9992, 10087, 10183, 10278, 10374, 10469, 10564, 10659, 10754, 10849, 10944,
    11039, 11133, 11228, 11322, 11417, 11511, 11605, 11699, 11793, 11886, 11980, 12074, 12167, 12260, 12353, 12446,
    12539, 12632, 12725, 12817, 12910, 13002, 13094, 13187, 13279, 13370, 13462, 13554, 13645, 13736, 13828, 13919,
    14010, 14101, 14191, 14282, 14372, 14462, 14553, 14643, 14732, 14822, 14912, 15001, 15090, 15180, 15269, 15358,
    15446, 15535, 15623, 15712, 15800, 15888, 15976, 16063, 16151, 16238, 16325, 16413, 16499, 16586, 16673, 16759,
    16846, 16932, 17018, 17104, 17189, 17275, 17360, 17445, 17530, 17615, 17700, 17784, 17869, 17953, 18037, 18121,
    18204, 18288, 18371, 18454, 18537, 18620, 18703, 18785, 18868, 18950, 19032, 19113, 19195, 19276, 19357, 19438,
    19519, 19600, 19680, 19761, 19841, 19921, 20000, 20080, 20159, 20238, 20317, 20396, 20475, 20553, 20631, 20709,
    20787, 20865, 20942, 21019, 21096, 21173, 21250, 21326, 21403, 21479, 21554, 21630, 21705, 21781, 21856, 21930,
    22005, 22079, 22154, 22227, 22301, 22375, 22448, 22521, 22594, 22667, 22739, 22812, 22884, 22956, 23027, 23099,
    23170, 23241, 23311, 23382, 23452, 23522, 23592, 23662, 23731, 23801, 23870, 23938, 24007, 24075, 24143, 24211,
    24279, 24346, 24413, 24480, 24547, 24613, 24680, 24746, 24811, 24877, 24942, 25007, 25072, 25137, 25201, 25265,
    25329, 25393, 25456, 25519, 25582, 25645, 25708, 25770, 25832, 25893, 25955, 26016, 26077, 26138, 26198, 26259,
    26319, 26378, 26438, 26497, 26556, 26615, 26674, 26732, 26790, 26848, 26905, 26962, 27019, 27076, 27133, 27189,
    27245, 27300, 27356, 27411, 27466, 27521, 27575, 27629, 27683, 27737, 27790, 27843, 27896, 27949, 28001, 28053,
    28105, 28157, 28208, 28259, 28310, 28360, 28411, 28460, 28510, 28560, 28609, 28658, 28706, 28755, 28803, 28850,
    28898, 28945, 28992, 29039, 29085, 29131, 29177, 29223, 29268, 29313, 29358, 29403, 29447, 29491, 29534, 29578,
    29621, 29664, 29706, 29749, 29791, 29832, 29874, 29915, 29956, 29997, 30037, 30077, 30117, 30156, 30195, 30234,
    30273, 30311, 30349, 30387, 30424, 30462, 30498, 30535, 30571, 30607, 30643, 30679, 30714, 30749, 30783, 30818,
    30852, 30885, 30919, 30952, 30985, 31017, 31050, 31082, 31113, 31145, 31176, 31206, 31237, 31267, 31297, 31327,
    31356, 31385, 31414, 31442, 31470, 31498, 31526, 31553, 31580, 31607, 31633, 31659, 31685, 31710, 31736, 31760,
    31785, 31809, 31833, 31857, 31880, 31903, 31926, 31949, 31971, 31993, 32014, 32036, 32057, 32077, 32098, 32118,
    32137, 32157, 32176, 32195, 32213, 32232, 32250, 32267, 32285, 32302, 32318, 32335, 32351, 32367, 32382, 32397,
    32412, 32427, 32441, 32455, 32469, 32482, 32495, 32508, 32521, 32533, 32545, 32556, 32567, 32578, 32589, 32599,
    32609, 32619, 32628, 32637, 32646, 32655, 32663, 32671, 32678, 32685, 32692, 32699, 32705, 32711, 32717, 32722,
    32728, 32732, 32737, 32741, 32745, 32748, 32752, 32755, 32757, 32759, 32761, 32763, 32765, 32766, 32766, 32767,
    32767, 32767, 32766, 32766, 32765, 32763, 32761, 32759, 32757, 32755, 32752, 32748, 32745, 32741, 32737, 32732,
    32728, 32722, 32717, 32711, 32705, 32699, 32692, 32685, 32678, 32671, 32663, 32655, 32646, 32637, 32628, 32619,
    32609, 32599, 32589, 32578, 32567, 32556, 32545, 32533, 32521, 32508, 32495, 32482, 32469, 32455, 32441, 32427,
    32412, 32397, 32382, 32367, 32351, 32335, 32318, 32302, 32285, 32267, 32250, 32232, 32213, 32195, 32176, 32157,
    32137, 32118, 32098, 32077, 32057, 32036, 32014, 31993, 31971, 31949, 31926, 31903, 31880, 31857, 31833, 31809,
    31785, 31760, 31736, 31710, 31685, 31659, 31633, 31607, 31580, 31553, 31526, 31498, 31470, 31442, 31414, 31385,
    31356, 31327, 31297, 31267, 31237, 31206, 31176, 31145, 31113, 31082, 31050, 31017, 30985, 30952, 30919, 30885,
    30852, 30818, 30783, 30749, 30714, 30679, 30643, 30607, 30571, 30535, 30498, 30462, 30424, 30387, 30349, 30311,
    30273, 30234, 30195, 30156, 30117, 30077, 30037, 29997, 29956, 29915, 29874, 29832, 29791, 29749, 29706, 29664,
    29621, 29578, 29534, 29491, 29447, 29403, 29358, 29313, 29268, 29223, 29177, 29131, 29085, 29039, 28992, 28945,
    28898, 28850, 28803, 28755, 28706, 28658, 28609, 28560, 28510, 28460, 28411, 28360, 28310, 28259, 28208, 28157,
    28105, 28053, 28001, 27949, 27896, 27843, 27790, 27737, 27683, 27629, 27575, 27521, 27466, 27411, 27356, 27300,
    27245, 27189, 27133, 27076, 27019, 26962, 26905, 26848, 26790, 26732, 26674, 26615, 26556, 26497, 26438, 26378,
    26319, 26259, 26198, 26138, 26077, 26016, 25955, 25893, 25832, 25770, 25708, 25645, 25582, 25519, 25456, 25393,
    25329, 25265, 25201, 25137, 25072, 25007, 24942, 24877, 24811, 24746, 24680, 24613, 24547, 24480, 24413, 24346,
    24279, 24211, 24143, 24075, 24007, 23938, 23870, 23801, 23731, 23662, 23592, 23522, 23452, 23382, 23311, 23241,
    23170, 23099, 23027, 22956, 22884, 22812, 22739, 22667, 22594, 22521, 22448, 22375, 22301, 22227, 22154, 22079,
    22005, 21930, 21856, 21781, 21705, 21630, 21554, 21479, 21403, 21326, 21250, 21173, 21096, 21019, 20942, 20865,
    20787, 20709, 20631, 20553, 20475, 20396, 20317, 20238, 20159, 20080, 20000, 19921, 19841, 19761, 19680, 19600,
    19519, 19438, 19357, 19276, 19195, 19113, 19032, 18950, 18868, 18785, 18703, 18620, 18537, 18454, 18371, 18288,
    18204, 18121, 18037, 17953, 17869, 17784, 17700, 17615, 17530, 17445, 17360, 17275, 17189, 17104, 17018, 16932,
    16846, 16759, 16673, 16586, 16499, 16413, 16325, 16238, 16151, 16063, 15976, 15888, 15800, 15712, 15623, 15535,
    15446, 15358, 15269, 15180, 15090, 15001, 14912, 14822, 14732, 14643, 14553, 14462, 14372, 14282, 14191, 14101,
    14010, 13919, 13828, 13736, 13645, 13554, 13462, 13370, 13279, 13187, 13094, 13002, 12910, 12817, 12725, 12632,
    12539, 12446, 12353, 12260, 12167, 12074, 11980, 11886, 11793, 11699, 11605, 11511, 11417, 11322, 11228, 11133,
    11039, 10944, 10849, 10754, 10659, 10564, 10469, 10374, 10278, 10183, 10087, 9992, 9896, 9800, 9704, 9608,
    9512, 9416, 9319, 9223, 9126, 9030, 8933, 8836, 8739, 8642, 8545, 8448, 8351, 8254, 8157, 8059,
    7962, 7864, 7767, 7669, 7571, 7473, 7375, 7277, 7179, 7081, 6983, 6885, 6786, 6688, 6590, 6491,
    6393, 6294, 6195, 6096, 5998, 5899, 5800, 5701, 5602, 5503, 5404, 5305, 5205, 5106, 5007, 4907,
    4808, 4708, 4609, 4509, 4410, 4310, 4210, 4111, 4011, 3911, 3811, 3712, 3612, 3512, 3412, 3312,
    3212, 3112, 3012, 2911, 2811, 2711, 2611, 2511, 2410, 2310, 2210, 2110, 2009, 1909, 1809, 1708,
    1608, 1507, 1407, 1307, 1206, 1106, 1005, 905, 804, 704, 603, 503, 402, 302, 201, 101,
    0, -101, -201, -302, -402, -503, -603, -704, -804, -905, -1005, -1106, -1206, -1307, -1407, -1507,
    -1608, -1708, -1809, -1909, -2009, -2110, -2210, -2310, -2410, -2511, -2611, -2711, -2811, -2911, -3012, -3112,
    -3212, -3312, -3412, -3512, -3612, -3712, -3811, -3911, -4011, -4111, -4210, -4310, -4410, -4509, -4609, -4708,
    -4808, -4907, -5007, -5106, -5205, -5305, -5404, -5503, -5602, -5701, -5800, -5899, -5998, -6096, -6195, -6294,
    -6393, -6491, -6590, -6688, -6786, -6885, -6983, -7081, -7179, -7277, -7375, -7473, -7571, -7669, -7767, -7864,
    -7962, -8059, -8157, -8254, -8351, -8448, -8545, -8642, -8739, -8836, -8933, -9030, -9126, -9223, -9319, -9416,
    -9512, -9608, -9704, -9800, -9896, -9992, -10087, -10183, -10278, -10374, -10469, -10564, -10659, -10754, -10849, -10944,
    -11039, -11133, -11228, -11322, -11417, -11511, -11605, -11699, -11793, -11886, -11980, -12074, -12167, -12260, -12353, -12446,
    -12539, -12632, -12725, -12817, -12910, -13002, -13094, -13187, -13279, -13370, -13462, -13554, -13645, -13736, -13828, -13919,
    -14010, -14101, -14191, -14282, -14372, -14462, -14553, -14643, -14732, -14822, -14912, -15001, -15090, -15180, -15269, -15358,
    -15446, -15535, -15623, -15712, -15800, -15888, -15976, -16063, -16151, -16238, -16325, -16413, -16499, -16586, -16673, -16759,
    -16846, -16932, -17018, -17104, -17189, -17275, -17360, -17445, -17530, -17615, -17700, -17784, -17869, -17953, -18037, -18121,
    -18204, -18288, -18371, -18454, -18537, -18620, -18703, -18785, -18868, -18950, -19032, -19113, -19195, -19276, -19357, -19438,
    -19519, -19600, -19680, -19761, -19841, -19921, -20000, -20080, -20159, -20238, -20317, -20396, -20475, -20553, -20631, -20709,
    -20787, -20865, -20942, -21019, -21096, -21173, -21250, -21326, -21403, -21479, -21554, -21630, -21705, -21781, -21856, -21930,
    -22005, -22079, -22154, -22227, -22301, -22375, -22448, -22521, -22594, -22667, -22739, -22812, -22884, -22956, -23027, -23099,
    -23170, -23241, -23311, -23382, -23452, -23522, -23592, -23662, -23731, -23801, -23870, -23938, -24007, -24075, -24143, -24211,
    -24279, -24346, -24413, -24480, -24547, -24613, -24680, -24746, -24811, -24877, -24942, -25007, -25072, -25137, -25201, -25265,
    -25329, -25393, -25456, -25519, -25582, -25645, -25708, -25770, -25832, -25893, -25955, -26016, -26077, -26138, -26198, -26259,
    -26319, -26378, -26438, -26497, -26556, -26615, -26674, -26732, -26790, -26848, -26905, -26962, -27019, -27076, -27133, -27189,
    -27245, -27300, -27356, -27411, -27466, -27521, -27575, -27629, -27683, -27737, -27790, -27843, -27896, -27949, -28001, -28053,
    -28105, -28157, -28208, -28259, -28310, -28360, -28411, -28460, -28510, -28560, -28609, -28658, -28706, -28755, -28803, -28850,
    -28898, -28945, -28992, -29039, -29085, -29131, -29177, -29223, -29268, -29313, -29358, -29403, -29447, -29491, -29534, -29578,
    -29621, -29664, -29706, -29749, -29791, -29832, -29874, -29915, -29956, -29997, -30037, -30077, -30117, -30156, -30195, -30234,
    -30273, -30311, -30349, -30387, -30424, -30462, -30498, -30535, -30571, -30607, -30643, -30679, -30714, -30749, -30783, -30818,
    -30852, -30885, -30919, -30952, -30985, -31017, -31050, -31082, -31113, -31145, -31176, -31206, -31237, -31267, -31297, -31327,
    -31356, -31385, -31414, -31442, -31470, -31498, -31526, -31553, -31580, -31607, -31633, -31659, -31685, -31710, -31736, -31760,
    -31785, -31809, -31833, -31857, -31880, -31903, -31926, -31949, -31971, -31993, -32014, -32036, -32057, -32077, -32098, -32118,
    -32137, -32157, -32176, -32195, -32213, -32232, -32250, -32267, -32285, -32302, -32318, -32335, -32351, -32367, -32382, -32397,
    -32412, -32427, -32441, -32455, -32469, -32482, -32495, -32508, -32521, -32533, -32545, -32556, -32567, -32578, -32589, -32599,
    -32609, -32619, -32628, -32637, -32646, -32655, -32663, -32671, -32678, -32685, -32692, -32699, -32705, -32711, -32717, -32722,
    -32728, -32732, -32737, -32741, -32745, -32748, -32752, -32755, -32757, -32759, -32761, -32763, -32765, -32766, -32766, -32767,
    -32767, -32767, -32766, -32766, -32765, -32763, -32761, -32759, -32757, -32755, -32752, -32748, -32745, -32741, -32737, -32732,
    -32728, -32722, -32717, -32711, -32705, -32699, -32692, -32685, -32678, -32671, -32663, -32655, -32646, -32637, -32628, -32619,
    -32609, -32599, -32589, -32578, -32567, -32556, -32545, -32533, -32521, -32508, -32495, -32482, -32469, -32455, -32441, -32427,
    -32412, -32397, -32382, -32367, -32351, -32335, -32318, -32302, -32285, -32267, -32250, -32232, -32213, -32195, -32176, -32157,
    -32137, -32118, -32098, -32077, -32057, -32036, -32014, -31993, -31971, -31949, -31926, -31903, -31880, -31857, -31833, -31809,
    -31785, -31760, -31736, -31710, -31685, -31659, -31633, -31607, -31580, -31553, -31526, -31498, -31470, -31442, -31414, -31385,
    -31356, -31327, -31297, -31267, -31237, -31206, -31176, -31145, -31113, -31082, -31050, -31017, -30985, -30952, -30919, -30885,
    -30852, -30818, -30783, -30749, -30714, -30679, -30643, -30607, -30571, -30535, -30498, -30462, -30424, -30387, -30349, -30311,
    -30273, -30234, -30195, -30156, -30117, -30077, -30037, -29997, -29956, -29915, -29874, -29832, -29791, -29749, -29706, -29664,
    -29621, -29578, -29534, -29491, -29447, -29403, -29358, -29313, -29268, -29223, -29177, -29131, -29085, -29039, -28992, -28945,
    -28898, -28850, -28803, -28755, -28706, -28658, -28609, -28560, -28510, -28460, -28411, -28360, -28310, -28259, -28208, -28157,
    -28105, -28053, -28001, -27949, -27896, -27843, -27790, -27737, -27683, -27629, -27575, -27521, -27466, -27411, -27356, -27300,
    -27245, -27189, -27133, -27076, -27019, -26962, -26905, -26848, -26790, -26732, -26674, -26615, -26556, -26497, -26438, -26378,
    -26319, -26259, -26198, -26138, -26077, -26016, -25955, -25893, -25832, -25770, -25708, -25645, -25582, -25519, -25456, -25393,
    -25329, -25265, -25201, -25137, -25072, -25007, -24942, -24877, -24811, -24746, -24680, -24613, -24547, -24480, -24413, -24346,
    -24279, -24211, -24143, -24075, -24007, -23938, -23870, -23801, -23731, -23662, -23592, -23522, -23452, -23382, -23311, -23241,
    -23170, -23099, -23027, -22956, -22884, -22812, -22739, -22667, -22594, -22521, -22448, -22375, -22301, -22227, -22154, -22079,
    -22005, -21930, -21856, -21781, -21705, -21630, -21554, -21479, -21403, -21326, -21250, -21173, -21096, -21019, -20942, -20865,
    -20787, -20709, -20631, -20553, -20475, -20396, -20317, -20238, -20159, -20080, -20000, -19921, -19841, -19761, -19680, -19600,
    -19519, -19438, -19357, -19276, -19195, -19113, -19032, -18950, -18868, -18785, -18703, -18620, -18537, -18454, -18371, -18288,
    -18204, -18121, -18037, -17953, -17869, -17784, -17700, -17615, -17530, -17445, -17360, -17275, -17189, -17104, -17018, -16932,
    -16846, -16759, -16673, -16586, -16499, -16413, -16325, -16238, -16151, -16063, -15976, -15888, -15800, -15712, -15623, -15535,
    -15446, -15358, -15269, -15180, -15090, -15001, -14912, -14822, -14732, -14643, -14553, -14462, -14372, -14282, -14191, -14101,
    -14010, -13919, -13828, -13736, -13645, -13554, -13462, -13370, -13279, -13187, -13094, -13002, -12910, -12817, -12725, -12632,
    -12539, -12446, -12353, -12260, -12167, -12074, -11980, -11886, -11793, -11699, -11605, -11511, -11417, -11322, -11228, -11133,
    -11039, -10944, -10849, -10754, -10659, -10564, -10469, -10374, -10278, -10183, -10087, -9992, -9896, -9800, -9704, -9608,
    -9512, -9416, -9319, -9223, -9126, -9030, -8933, -8836, -8739, -8642, -8545, -8448, -8351, -8254, -8157, -8059,
    -7962, -7864, -7767, -7669, -7571, -7473, -7375, -7277, -7179, -7081, -6983, -6885, -6786, -6688, -6590, -6491,
    -6393, -6294, -6195, -6096, -5998, -5899, -5800, -5701, -5602, -5503, -5404, -5305, -5205, -5106, -5007, -4907,
    -4808, -4708, -4609, -4509, -4410, -4310, -4210, -4111, -4011, -3911, -3811, -3712, -3612, -3512, -3412, -3312,
    -3212, -3112, -3012, -2911, -2811, -2711, -2611, -2511, -2410, -2310, -2210, -2110, -2009, -1909, -1809, -1708,
    -1608, -1507, -1407, -1307, -1206, -1106, -1005, -905, -804, -704, -603, -503, -402, -302, -201, -101,
    0};

// A sine from a phase, Q15, interpolated: the clean sub.
inline i32 sine(u32 phase) {
    const u32 i = phase >> 21;
    const i32 a = kSine[i];
    // Adjacent sine entries differ by at most 101: both factors fit i16.
    return a + (static_cast<opxy::i16>(kSine[i + 1] - a) * static_cast<opxy::i16>((phase >> 6) & 32767) >> 15);
}
// tanh, Q15 in (clamped to +/-4) and out.
inline i32 saturate(i32 x, i32 bias = 0) {
    // The saturating shift clamps x + bias to +/-2^17 in the word's top 18
    // bits; flipping the sign bit offsets it by 2^17, so the top 8 bits are
    // the segment and the next 10 the position within it.
    const u32 at = static_cast<u32>(opxy::dsp::shift_sat(x + bias, 14)) ^ 0x80000000u;
    // Adjacent tanh entries differ by at most 1024.
    const u32 segment = kTanhSegments[at >> 24];
    return static_cast<opxy::i16>(segment)
         + (static_cast<opxy::i16>(segment >> 16) * static_cast<opxy::i16>((at >> 14) & 1023) >> 10);
}
i32 clamp(i32 value, i32 low, i32 high) { return value < low ? low : value > high ? high : value; }
// The feedback's soft clip, Q27: x - 4x^3/27 up to +/-1.5, flat (at +/-1) beyond.
inline i32 soften(i32 x) {
    const i32 c = x < -201326592 ? -201326592 : x > 201326592 ? 201326592 : x;
    const i32 q = c >> 13;  // Q14, +/-24576
    // Seventeen scaling bits across each Q31 product preserve the Q14 shifts.
    const i32 q9 = q * 512;
    const i32 square = opxy::q31::multiply(q * 256, q9);
    const i32 cube = opxy::q31::multiply(square * 256, q9);
    return c - (opxy::q31::multiply(cube, 4855 * 65536) << 13);
}
u32 coefficient(i32 at) {
    if (at < 0) at = 0;
    const u32 i = static_cast<u32>(at) >> 10, part = static_cast<u32>(at) & 1023;
    if (i >= 24) return kSvf[24];
    return kSvf[i] + (((kSvf[i + 1] - kSvf[i]) >> 10) * part);
}
i32 loudness(u32 x) {
    if (x < 256) return -19 * 256;
    // Normalise in one step (SIGNBITS) rather than a bit at a time.
    const i32 zeros = opxy::dsp::leading_zeros(x);
    x <<= zeros;
    return (4 - zeros) * 256 + static_cast<i32>((x >> 23) & 255);
}
i32 linear(i32 g) {
    g = clamp(g, -12 * 256, 3 * 256 - 1);
    const i32 whole = g >> 8;
    const u32 mantissa = kExp2[(g & 255) >> 3];
    return whole >= 3 ? static_cast<i32>(mantissa << (whole - 3)) : static_cast<i32>(mantissa >> (3 - whole));
}
i32 squash(i32 peak, i32 depth, i32 lift) {
    const i32 target = -512;
    i32 g;
    if (peak > target) g = -((peak - target) * 3 >> 2);
    else if (peak < -10 * 256) g = 0;
    else { g = (target - peak) * 3 >> 2; if (g > lift) g = lift; }
    return g * depth >> 15;
}

// Each exciter pass keeps its own coefficients and hardware-loop counter.
__attribute__((noinline))
void burst(Voice& voice, i32* hot, i32 noiseLevel) {
    u32 seed = voice.seed;
    i32 last = voice.last;
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        seed = static_cast<u32>(opxy::dsp::mul32(static_cast<i32>(seed), 1664525)) + 1013904223u;
        const i32 n = static_cast<i32>(seed) >> 17;
        // Both the noise difference and its level fit signed 16 bits.
        hot[i] += static_cast<opxy::i16>(n - last) * static_cast<opxy::i16>(noiseLevel) >> 15;
        last = n;
    }
    voice.seed = seed;
    voice.last = last;
}

__attribute__((noinline))
void drive_exciter(i32* hot, i32 drive31) {
    using opxy::q31::multiply;
    // The lean comes back out with the dirty lows: tanh(0.3) removed.
    for (unsigned i = 0; i < opxy::block_frames; ++i)
        hot[i] = (saturate(multiply(hot[i] * 256, drive31), kBias) - 9545) << 12;  // Q27

}

// The comb's state and coefficients stay local to this pass.
enum CombMode { kMovingComb, kWholeComb, kFractionalComb };
template <CombMode mode>
__attribute__((noinline))
void comb_pass(Voice& voice, i32* hot, i32 d, i32 dd, i32 fb, i32 dampA, i32 dry31, i32 blend31) {
    using opxy::q31::multiply;
    u32 w = voice.write;
    i32 damp = voice.damp;
    opxy::i16* ring = voice.ring + 2;
    // Every block starts on a 64-sample boundary; writes cannot wrap mid-block.
    opxy::i16* write = ring + (w & (kRing - 1));
    // A tap phase includes the write advance and rounds the read up to the
    // upper interpolation sample. Its low byte complements the delay fraction.
    u32 readPhase = (w << 8) - static_cast<u32>(d) + 255;
    const u32 readStep = 256u - static_cast<u32>(dd);
    const u32 fixed = static_cast<u32>(d) >> 8;
    const i32 fraction = (d & 255) * 8388608;
    i32 previous = 0;
    if (mode == kFractionalComb) previous = ring[(w - fixed - 1) & (kRing - 1)];
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        i32 delayed;
        if (mode == kMovingComb) {
            // The original loop advances delay before reading, write after.
            readPhase += readStep;
            const opxy::i16* tap = ring + (((readPhase - 256) >> 8) & (kRing - 1));
            const i32 a = tap[0], b = tap[-1];
            delayed = (a + multiply(b - a, static_cast<i32>((~readPhase) & 255) * 8388608)) << 13;
        } else if (mode == kFractionalComb) {
            const i32 a = ring[(w - fixed) & (kRing - 1)];
            delayed = (a + multiply(previous - a, fraction)) << 13;
            previous = a;
        } else delayed = static_cast<i32>(ring[(w - fixed) & (kRing - 1)]) << 13;
        damp += multiply(delayed - damp, dampA);
        const i32 x = hot[i];
        // y clamped to [-2^28, 2^28) is this saturating shift's >> 3: its >> 16
        // is the ring's Q15 and its >> 15 the wet's y >> 12.
        const i32 y = opxy::dsp::shift_sat(x + soften(multiply(damp, fb)), 3);
        *write++ = static_cast<opxy::i16>(y >> 16);
        if (mode != kMovingComb) ++w;
        hot[i] = (multiply(x >> 12, dry31) + multiply(y >> 15, blend31)) << 12;
    }
    // The last ring slot is written only at a block's end. Its prefix copy
    // supplies tap[-1] at the wrap until the next block ends there.
    ring[-1] = ring[kRing - 1];
    voice.write = mode == kMovingComb ? w + opxy::block_frames : w;
    voice.damp = damp;
}

// Carry the notch's damped band-pass output into the next sample.
__attribute__((noinline))
void move_notch(Voice& voice, i32* hot, i32 kn, i32 dn) {
    using opxy::q31::multiply;
    i32 nlp = voice.nlp, nbp = voice.nbp;
    i32 damping = multiply(kNotchDamp, nbp);
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        const i32 m = hot[i];
        kn += dn;
        nlp += multiply(kn, nbp);
        nbp += multiply(kn, m - nlp - damping);
        damping = multiply(kNotchDamp, nbp);
        hot[i] = m - damping;
    }
    voice.nlp = nlp;
    voice.nbp = nbp;
}

// Keep the high-pass and crossover's states and running pointers together.
__attribute__((noinline))
void split_bands(Voice& voice, const i32* hot, opxy::i16* tops, i32 track, i32* peaks) {
    using opxy::q31::multiply;
    i32 low1 = voice.low1, low2 = voice.low2, split = voice.split;
    i32 peakLow = 0, peakHigh = 0;
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        const i32 m = hot[i];
        low1 += multiply(m - low1, track);
        low2 += multiply(m - low1 - low2, track);
        const i32 v = m - low1 - low2;
        split += multiply(v - split, kSplit);
        const i32 l = split, h = v - split;
        // Finish needs only each band's top 16 bits, as one pair a sample.
        tops[0] = static_cast<opxy::i16>(l >> 15);
        tops[1] = static_cast<opxy::i16>(h >> 15);
        tops += 2;
        const i32 al = l < 0 ? -l : l, ah = h < 0 ? -h : h;
        peakLow = al > peakLow ? al : peakLow;
        peakHigh = ah > peakHigh ? ah : peakHigh;
    }
    voice.low1 = low1;
    voice.low2 = low2;
    voice.split = split;

    peaks[0] = peakLow;
    peaks[1] = peakHigh;
}

// Isolate the output stage from the comb/notch state to keep its pointers live.
__attribute__((noinline))
void finish(Voice& voice, opxy::Output output, const opxy::i16* tops, opxy::Pitch pitch,
            const i32* gains, const i32* step, i32 post, i32 share31, i32 sub) {
    using opxy::q31::multiply;
    // multiply(band & -32768, gain << 16) is exactly (band >> 15) * gain: both
    // bands' tops and both gains (-63..16033) are 16-bit lanes (|band| < 2^30:
    // the comb leaves the notch at most 2^28, and 2.8M random and corner blocks
    // peaked at 0.22 x 2^30, task 2743), so one dual
    // multiply-accumulate forms the sum. The ramps add lane-wise and never
    // leave the gains' range (each ends at its target).
    namespace dsp = opxy::dsp;
    dsp::Pair g = dsp::pack(gains[0], gains[1]);
    const dsp::Pair dg = dsp::pack(step[0], step[1]);
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        g = dsp::add2_sat(g, dg);
        dsp::Pair band;
        __builtin_memcpy(&band, __builtin_assume_aligned(tops + 2 * i, alignof(i32)), sizeof(band));
        const i32 z = dsp::dot2(band, g) >> 8;  // Q15
        // z is signed 24-bit. The scaled product retains floor(z * post / 256).
        // The former +/-1048575 clamp was beyond tanh's limits even at x1.5.
        const i32 glued = saturate(multiply(z * 4, post * 2097152));
        output[i] = multiply(glued, share31);
    }
    // The squash and saturators lean, so the dirty branch carries DC: a one-pole
    // high-pass (pole 1 - 2^-10, about 6.9 Hz) takes it out before the clean
    // sub joins. Q29 state keeps its dead band under 1/16 LSB; reset per note.
    // The sub's product is sine * sub >> 15, both 16-bit (sub <= 0.6).
    u32 under = voice.sub;
    i32 dcIn = voice.dcIn, dcOut = voice.dcOut;
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        under += pitch[i];
        const i32 dirty = output[i] * 16384;
        dcOut += dirty - dcIn - (dcOut >> 10);
        dcIn = dirty;
        output[i] = opxy::dsp::clamp((dcOut >> 14) + (opxy::dsp::mul16(sine(under), sub) >> 15), -32768, 32768) * 32768;
    }
    voice.sub = under;
    voice.dcIn = dcIn;
    voice.dcOut = dcOut;
}

void reset(Voice& voice, bool clear) {
    voice.phase = 0x80000000u;  // the saw's zero crossing
    voice.sub = 0;
    voice.time = 0;
    voice.strike = 0;
    voice.lifted = 0;
    voice.damp = 0;
    voice.delay = 0;  // render sets it from the first block's note
    voice.dcIn = voice.dcOut = 0;
    // A reused slot must not ring with another note's tail.
    if (clear) {
        // Clear aligned pairs without aliasing the ring's sample type.
        const i32 zero = 0;
        for (unsigned i = 0; i < kRing + 2; i += 2)
            __builtin_memcpy(__builtin_assume_aligned(&voice.ring[i], alignof(i32)), &zero, sizeof(zero));
    }
}
}

void initialize(Voice& voice, Shared&, u32 owner) {
    reset(voice, true);
    voice.seed = owner * 0x9e3779b9u + 0x7f4a7c15u;
    voice.noise = voice.last = 0;
    voice.feedback = 0;
    voice.write = 0;
    voice.notchAt = coefficient(kNotchBase);
    voice.nlp = voice.nbp = voice.low1 = voice.low2 = voice.split = 0;
    voice.level[0] = voice.level[1] = 0;
    voice.linear[0] = voice.linear[1] = 2048;
}
// A zero delay marks a ring already cleared by initialize or the last reset.
void start(Voice& voice, Shared&, u32) { reset(voice, voice.delay != 0); }
void destroy(Voice&, Shared&, u32) {}

void render(Voice& voice, Shared&, u32, opxy::Output output, opxy::Parameters parameters,
            opxy::Pitch pitch) {
    using opxy::q31::multiply;
    const i32 metal = static_cast<i32>(position(parameters[0]) >> 1);  // Q15
    const u32 tear = position(parameters[1]), strike = position(parameters[2]);
    const u32 heat = position(parameters[3]);
    const bool hollow = choice(parameters[4], 2) == 0;
    const u32 bodyAt = choice(parameters[5], kBodies);
    const u32 pattern = choice(parameters[6], kPatterns);
    const i32 sub = static_cast<i32>(position(parameters[7]) >> 1) * 19661 >> 15;  // 0..0.6, Q15

    // The gesture: energy e falls through each strike; a new strike fires a
    // noise burst.
    u32 which;
    const i32 e = gesture(pattern, voice.time, which);
    if (voice.strike != which + 1 && e > 0) { voice.strike = which + 1; voice.noise = 32767; }
    voice.time += along(kStep, strike);
    if (voice.time > 65536) voice.time = 65536;
    const i32 tearE = tear_energy(tear, e);  // Q15

    // The exciter: a saw up to two octaves above the note at the strike,
    // falling to it, its ramp phase-warped as the strike hits (a fifth of a
    // cycle at most, so it keeps rising) and a little at rest.
    u32 lift = exciter_lift(tearE);  // 2 octaves * tear * e, Q12 multiplier
    // A lifted strike leaves the saw at an arbitrary phase against the clean
    // sub, so their fundamentals would add or cancel by luck: the sustain's
    // level jumped by up to 4 dB with Tear, Strike and the note (task 2657).
    // Once the gesture is over, ease the saw back to its unlifted phase
    // relation through the multiplier: at most 1/16 of the note's frequency
    // (about a semitone, for half a cycle off), settling in about 8 of its
    // cycles. A note that never lifts (Tear 0) is untouched; Ring never ends
    // its lift.
    if (lift > 4096) voice.lifted = 1;
    else if (voice.lifted && voice.time >= 65536)
        lift = static_cast<u32>(4096 - (static_cast<i32>(voice.phase - voice.sub - 0x80000000u) >> 23));
    i32 bend = 1638 + (e * 11469 >> 15);                    // cycles Q16: 0.025 .. 0.2
    const i32 floor = pattern == 3 ? 22938 : 14746;  // 0.7 / 0.45: excitation under the strikes
    const i32 level = floor + ((32768 - floor) * e >> 15);  // Q15

    // The comb: teeth at Body x the note, starting an octave lower on the
    // strike and rising as it falls away ("opposing" the exciter).
    const u32 middle = pitch[opxy::block_frames / 2];
    const u32 period = 0xffffffffu / ((middle >> 8) | 1);  // samples Q8
    // Above C5 the saturated, warped exciter folds over Nyquist: scale the
    // drive's boost as 1/f and the warp as 1/f^2 there. C5 and below (period
    // >= C5's) are untouched, bit for bit.
    const u32 kPeriodC5 = 21575;  // samples Q8 at 523.25 Hz, as computed above
    i32 high = 32768;              // Q15: C5 / f above C5
    if (period < kPeriodC5) {
        high = static_cast<i32>(opxy::dsp::divide(period << 15, opxy::dsp::Reciprocal{0xffffffffu / kPeriodC5, kPeriodC5}));
        bend = bend * (high * high >> 15) >> 15;
    }
    u32 delay = opxy::dsp::divide(period, kBodyDivide[bodyAt]) * comb_stretch(tearE) >> 12;
    delay = delay < kMinDelay ? kMinDelay : delay > kMaxDelay ? kMaxDelay : delay;
    if (!voice.delay) voice.delay = delay;
    i32 d = static_cast<i32>(voice.delay);
    const i32 dd = (static_cast<i32>(delay) - d) >> 6;
    voice.delay = delay;
    // Metal: feedback 0.35..0.88 (on m(2-m)) and wet 0.25..0.9, on separate curves;
    // Hollow's sign glides through zero rather than flipping.
    const i32 gain = comb_gain(metal);
    const i32 want = hollow ? -gain : gain;
    voice.feedback += (want - voice.feedback) >> 2;
    const i32 fb = voice.feedback;
    const i32 wet = comb_wet(metal);                                 // Q15
    const i32 dry = 32768 - wet;
    const i32 norm = 32768 - ((gain >> 16) * 19661 >> 15);          // 1 - 0.6 g, Q15
    const i32 dampA = 1288490189 + (metal * 21299 >> 15 << 15);      // Q31: 0.6..0.925

    // The notch rides from 3.2 kHz at the strike down to 400 Hz.
    const u32 notch = coefficient(kNotchBase + (e * 3 >> 3));
    i32 kn = static_cast<i32>(voice.notchAt);
    const i32 dn = (static_cast<i32>(notch) - kn) >> 6;
    voice.notchAt = notch;

    const u32 fast = (pitch[opxy::block_frames / 2] >> 12) * lift;  // the exciter's increment, mid-block
    const u32 coarse = fast >> 12;
    const u32 recip = coarse ? (1u << 30) / coarse : 1u << 30;
    const i32 track = middle >= 171798691u ? 1073741824 : static_cast<i32>(middle * 25 >> 2);  // the dirty-low cut, ~2x the note
    const i32 noiseLevel = voice.noise;
    voice.noise = voice.noise * 22938 >> 15;  // ~4 ms burst

    // Pass 1: the exciter (the warped saw, plus the strike's burst) through
    // the asymmetric saturator. Finish renders the clean sub in its mix pass.
    i32 hot[opxy::block_frames];
    u32 phase = voice.phase;
    i32 drive = static_cast<i32>(along(kHeat, heat));           // Q8
    if (high < 32768) drive = 256 + ((drive - 256) * high >> 15);
    const i32 strength31 = level * 32768;  // Q30, paired with twice the saw
    const i32 drive31 = drive * 32768;     // Q23, paired with the exciter scaled by 256
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        const u32 inc = pitch[i];
        // One-cycle wrapping products (the plain u32 multiply takes three).
        const u32 step = static_cast<u32>(opxy::dsp::mul32(static_cast<i32>(inc >> 12), static_cast<i32>(lift)));
        phase += step;
        // The warp bends the ramp's middle (4p(1-p) of the cycle), zero at the wrap.
        // x16 * (65536 - x16) <= 2^30: the wrapping product is exact, and its
        // >> 14 is the former Q31 product's floor(x16 * (65536 - x16) / 2) >> 13.
        const i32 x16 = static_cast<i32>(phase >> 16);
        const i32 arc = opxy::dsp::mul32(x16, 65536 - x16) >> 14;
        const u32 ramp = phase + static_cast<u32>(opxy::dsp::mul32(arc, bend));
        hot[i] = multiply(saw(phase, ramp, step, recip) * 2, strength31);
    }
    voice.phase = phase;
    if (noiseLevel) burst(voice, hot, noiseLevel);
    drive_exciter(hot, drive31);

    // Pass 2: the comb, read between samples, its feedback damped and
    // saturated; the wet blend.
    const i32 blend = wet * norm >> 15;  // Q15
    const i32 dry31 = dry * 65536, blend31 = blend * 65536;
    // A fixed fractional tap reuses the preceding sample; whole delays need
    // neither interpolation nor a ramp. Moving delays keep the general pass.
    if (__builtin_expect(dd != 0, 1)) comb_pass<kMovingComb>(voice, hot, d, dd, fb, dampA, dry31, blend31);
    else if (!(d & 255)) comb_pass<kWholeComb>(voice, hot, d, dd, fb, dampA, dry31, blend31);
    else comb_pass<kFractionalComb>(voice, hot, d, dd, fb, dampA, dry31, blend31);

    // Pass 3: the moving notch, dirty lows out, two bands for the squash.
    alignas(i32) opxy::i16 tops[2 * opxy::block_frames];
    move_notch(voice, hot, kn, dn);
    i32 peaks[2];
    split_bands(voice, hot, tops, track, peaks);
    // Heat squashes both bands harder and lifts the top band.
    const i32 depth = 8192 + static_cast<i32>(heat * 3 >> 3);
    const i32 most = 768 * depth >> 15;
    i32 target[2];
    target[0] = squash(loudness(static_cast<u32>(peaks[0])), depth, most) + 128;
    target[1] = squash(loudness(static_cast<u32>(peaks[1])), depth, most) + 192 + (e * 256 >> 15);
    i32 g[2], step[2];
    for (unsigned k = 0; k < 2; ++k) {
        const i32 t = target[k], now = voice.level[k];
        voice.level[k] = t < now ? now + ((t - now) >> 1) : now + ((t - now) >> 3);
        const i32 l = linear(voice.level[k]) >> 1;  // Q11, just under 8x at most
        g[k] = voice.linear[k];
        step[k] = (l - g[k]) >> 6;
        voice.linear[k] = g[k] + (step[k] << 6);
    }
    // Post-saturation glues the bands; the clean sub joins last.
    const i32 post = 384 + static_cast<i32>(heat * 3 >> 9);            // x1.5..x3, Q8
    const i32 share = (32768 - (sub >> 1)) * 26214 >> 15;             // the dirty branch's, Q15
    const i32 share31 = share * 65536;
    finish(voice, output, tops, pitch, g, step, post, share31, sub);
}
}
