#include "core.h"
#include "shape.h"
#include <opxy/q31.hpp>

// Maul: a talking FM jaw. A phase-modulated sine growls through a pre-drive,
// loses its dirty lows, speaks through two moving vowel resonances and is
// squashed in two bands, over a clean sine sub that never distorts. One
// note-reset contour opens the bite (PM index), the jaw (formants, lagging)
// and the top band (brightness, on its square) together, then lets them
// fall back to a dark rest. Controls: Bite, Jaw, Motion, Crush; alternates
// Ratio, Throat, Shape, Sub. The OP-XY's filter, envelopes, LFO, glide,
// width and sends finish the sound on the track.
namespace maul {
namespace {
using opxy::i32;
using opxy::u32;

// tanh over -4..4 (Q15 in, 257 points), Q15 out.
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
// Pack each segment's signed Q15 value and positive slope into one word.
// The original samples remain the single source for both halves.
constexpr u32 tanh_segment(unsigned i) {
    return static_cast<u32>(static_cast<opxy::u16>(kTanh[i])) |
           (static_cast<u32>(kTanh[i + 1] - kTanh[i]) << 16);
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
// The state-variable resonator's coefficient 2 sin(pi F / fs), Q31, every
// quarter octave from 125 Hz to 8 kHz.
const u32 kSvf[25] = {38245066, 45481056, 54085977, 64318724, 76487100, 90957012,
    108163376, 128623023, 152949941, 181873226, 216258142, 257130665,
    305705852, 363420178, 431967661, 513338904, 609860952, 724233682,
    859554694, 1019318243, 1207363038, 1427726011, 1684330454, 1980391516,
    2317352797u};
// 2^(k/32), Q15, for the squash's gains.
const u32 kExp2[33] = {32768, 33486, 34219, 34968, 35734, 36516, 37316, 38133, 38968, 39821, 40693, 41584,
    42495, 43425, 44376, 45348, 46341, 47356, 48393, 49452, 50535, 51642, 52773, 53928,
    55109, 56316, 57549, 58809, 60097, 61413, 62757, 64132, 65536};

const u32 kC3 = 12739788;            // C3's phase increment: Bite softens above it
const u32 kAboveC5 = 52452369;       // a quarter-tone above C5: Crush softens above it
const i32 kDamp1 = 613566757;        // formant 1: Q 3.5 (damping 0.29, Q31)
const i32 kDamp2 = 477218588;        // formant 2: Q 4.5
const i32 kGain1 = 1073741824;       // each formant's level after its resonance, Q31
const i32 kGain2 = 966367641;
const i32 kDry = 644245094;          // the full band under the formants, Q31 (0.3)
const i32 kSplit = 257698038;        // the squash crossover, about 900 Hz (one-pole, Q31)
const i32 kSmooth = 24000;           // the gentle low-pass, about 9 kHz (Q15)
const i32 kFeed = 13107;             // the sub fed into the drive, Q15 (0.4)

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

// A sine from a phase, Q15, to the nearest step: for the growl's operators
// and fold, whose own distortion buries the step.
inline i32 coarse(u32 phase) { return kSine[phase >> 21]; }
// A sine from a phase, Q15, interpolated: for the clean sub.
inline i32 sine(u32 phase) {
    const u32 i = phase >> 21;
    const i32 a = kSine[i];
    // Adjacent sine entries differ by at most 101: both factors fit i16.
    return a + (static_cast<opxy::i16>(kSine[i + 1] - a) * static_cast<opxy::i16>((phase >> 6) & 32767) >> 15);
}
// tanh, Q15 in (clamped to +/-4) and out.
inline i32 saturate(i32 x) {
    x = x < -131072 ? -131072 : x > 131071 ? 131071 : x;
    const u32 at = static_cast<u32>(x + 131072);
    const u32 i = at >> 10;
    const u32 segment = kTanhSegments[i];
    // Adjacent tanh entries differ by at most 1024.
    return static_cast<opxy::i16>(segment) +
           (static_cast<opxy::i16>(segment >> 16) * static_cast<opxy::i16>(at & 1023) >> 10);
}
i32 clamp(i32 value, i32 low, i32 high) { return value < low ? low : value > high ? high : value; }
// The resonator coefficient at a centre (octaves above 125 Hz, Q12).
u32 coefficient(i32 at) {
    const u32 i = static_cast<u32>(at) >> 10, part = static_cast<u32>(at) & 1023;
    if (i >= 24) return kSvf[24];
    return kSvf[i] + (((kSvf[i + 1] - kSvf[i]) >> 10) * part);
}
// log2 of a positive magnitude, Q8, relative to 2^27 (full scale here).
i32 loudness(u32 x) {
    if (x < 256) return -19 * 256;
    i32 n = 31;
    while (!(x & 0x80000000u)) { x <<= 1; --n; }
    return (n - 27) * 256 + static_cast<i32>((x >> 23) & 255);
}
// 2^(g/256), Q12, for g in -12..+3 octaves.
i32 linear(i32 g) {
    g = clamp(g, -12 * 256, 3 * 256 - 1);
    const i32 whole = g >> 8;           // floor
    const u32 mantissa = kExp2[(g & 255) >> 3];  // Q15
    return whole >= 3 ? static_cast<i32>(mantissa << (whole - 3)) : static_cast<i32>(mantissa >> (3 - whole));
}
// The squash's gain (log2 Q8) for a band's block peak: downward 4:1 above
// -12 dB, upward toward it from below (to +lift), nothing for silence.
i32 squash(i32 peak, i32 depth, i32 lift) {
    const i32 target = -512;
    i32 g;
    if (peak > target) g = -((peak - target) * 3 >> 2);
    else if (peak < -10 * 256) g = 0;
    else { g = (target - peak) * 3 >> 2; if (g > lift) g = lift; }
    return g * depth >> 15;
}

// Bound the output stage's register lifetime independently of the formants.
__attribute__((noinline))
void finish(Voice& voice, opxy::Output output, const i32* low, const i32* high, const opxy::i16* foundation,
            const i32* gains, const i32* step, i32 post, i32 level27, i32 sub31) {
    using opxy::q31::multiply;
    i32 smooth = voice.smooth;
    i32 dc = voice.dc;
    // Gains stay in -63..16033, including ramp rounding. Scaling them by
    // 2^16 makes the Q31 products exactly the old integer products of
    // (sample >> 15) and gain; neither coefficients nor products can overflow.
    i32 gain[2] = {gains[0] * 65536, gains[1] * 65536};
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        gain[0] += step[0] * 65536;
        gain[1] += step[1] * 65536;
        const i32 z = (multiply(low[i] & -32768, gain[0]) +
                       multiply(high[i] & -32768, gain[1])) >> 8;  // Q15
        // z is signed 24-bit after the shift. These Q31 operands cannot
        // overflow, and their product is exactly floor(z * post / 256).
        // The old +/-1048575 clamp was beyond tanh's input limits even at
        // the minimum post gain (384/256), so saturate still clips identically.
        const i32 glued = saturate(multiply(z * 4, post * 2097152));
        const i32 change = multiply(glued - smooth, kSmooth * 65536);
        smooth += change;
        // The DC blocker: a one-pole high-pass on the dirty branch only, pole
        // 1 - 2^-10 (about 6.9 Hz), y = x - x' + y' - (y' >> 10) with x the
        // low-pass in Q27, so the leak strands no residue (|x| <= 2^27,
        // |y| <= 2^28). x - x' is exactly the low-pass's own change. The
        // glue's tanh of an uneven wave leaves DC; the clean sub joins after.
        dc += change * 4096 - (dc >> 10);
        output[i] = clamp(multiply(dc, level27) + multiply(foundation[i], sub31), -32768, 32768) * 32768;
    }
    voice.smooth = smooth;
    voice.dc = dc;
}

// A note's start: the same phases every note, the contour from the top, and
// a pitch snap whose depth render sets from the shape (-1 = not yet).
void reset(Voice& voice) {
    voice.carrier = voice.modulator = voice.sub = 0;
    voice.time = 0;
    voice.jaw = 0;
    voice.snap = -1;
}
}

void initialize(Voice& voice, Shared&, u32) {
    reset(voice);
    voice.index = 0;
    voice.f1 = coefficient(kRest[0]);
    voice.f2 = coefficient(kRest[1]);
    voice.low1 = voice.low2 = voice.lp1 = voice.bp1 = voice.lp2 = voice.bp2 = voice.split = 0;
    voice.level[0] = voice.level[1] = 0;
    voice.linear[0] = voice.linear[1] = 2048;
    voice.smooth = 0;
    voice.dc = 0;
}
// A note: the contour, the phases and the pitch snap restart, so every note
// talks the same way. The resonators and squash run on, so a retrigger
// doesn't click.
void start(Voice& voice, Shared&, u32) { reset(voice); }
void destroy(Voice&, Shared&, u32) {}

void render(Voice& voice, Shared&, u32, opxy::Output output, opxy::Parameters parameters,
            opxy::Pitch pitch) {
    using opxy::q31::multiply;
    const u32 bite = position(parameters[0]), jaw = position(parameters[1]);
    const u32 motion = position(parameters[2]), crush = position(parameters[3]);
    const u32 ratio2 = kRatio2[choice(parameters[4], kRatios)];
    const i32 transpose = throat(parameters[5]);
    const u32 shape = choice(parameters[6], kShapes);
    const i32 sub = static_cast<i32>(position(parameters[7]) >> 1) * 19661 >> 15;  // 0..0.6, Q15

    // The dirty branch's pitch snap: Punch drops an octave into the note,
    // the other shapes about four semitones.
    if (voice.snap < 0) voice.snap = shape == 0 ? 4096 : 1229;

    // The contour: Bite opens with it, the jaw follows a little behind and
    // the top band brightens on its square.
    const i32 c = contour(shape, voice.time);
    voice.time += along(kStep, motion);
    if (voice.time > 65536) voice.time = 65536;
    voice.jaw += (c - voice.jaw) >> 2;
    const i32 bright = c * c >> 15;

    // Bite: the PM index, from half at rest to all of it at the contour's
    // peak, falling as 1/f above C3 so high notes don't fizz.
    const u32 middle = pitch[opxy::block_frames / 2];
    u32 index = along(kIndex, bite) * static_cast<u32>(16384 + (16384 * c >> 15)) >> 15;
    if (middle > kC3) index = index * (kC3 >> 8) / (middle >> 8);
    // The ramp stays in -63..62582, including rounding. Scaling it by
    // 2^15 and the signed sine by 2^16 makes their Q31 product exact.
    const i32 dIndex = ((static_cast<i32>(index) - static_cast<i32>(voice.index)) >> 6) * 32768;
    i32 pm = static_cast<i32>(voice.index) * 32768;
    voice.index = index;

    // The jaw's two formants, swept to their new centres across the block.
    i32 at[2];
    formants(jaw, voice.jaw, transpose, at);
    const u32 f1 = coefficient(at[0]), f2 = coefficient(at[1]);
    i32 k1 = static_cast<i32>(voice.f1), k2 = static_cast<i32>(voice.f2);
    const i32 d1 = (static_cast<i32>(f1) - k1) >> 6, d2 = (static_cast<i32>(f2) - k2) >> 6;
    voice.f1 = f1;
    voice.f2 = f2;

    // The key-tracked high-pass that removes the dirty lows: two one-pole
    // stages at about 1.5x the note, so the clean sub owns the fundamental.
    const i32 track = middle >= 226050910u ? 1073741824 : static_cast<i32>(middle * 19 >> 2);

    // Pre-drive input is within +/-45874; its Q8 gain is 256..4057.
    // These factors give floor(input * gain / 256) without overflow.
    // Above C5 Crush backs off so the top octaves don't fold past Nyquist: the
    // pre-drive's boost falls as 1/f and the fold's extra turns as 1/f^2
    // (Q12 share of each; 4096 up to C5, so lower notes are unchanged).
    const u32 tame = middle > kAboveC5 ? ((kAboveC5 >> 8) << 12) / (middle >> 8) : 4096;
    const i32 drive = (256 + static_cast<i32>((along(kCrushGain, crush) - 256) * tame >> 12)) * 131072;
    // Crush's fold, in quarter-turns per full-scale input (Q15, 1..7), opens
    // further with the contour.
    const u32 fold = 32768 + ((((crush * 3 >> 4) * static_cast<u32>(19661 + (13107 * c >> 15)) >> 11) * (tame * tame >> 12)) >> 12);
    const i32 snap = voice.snap;
    voice.snap = voice.snap < 8 ? 0 : voice.snap - (voice.snap >> 3);  // about 12 ms

    // Pass 1: the operators, the pre-drive and the fold; the clean sub.
    i32 dirty[opxy::block_frames], resonance[opxy::block_frames];
    opxy::i16 foundation[opxy::block_frames];
    u32 car = voice.carrier, mod = voice.modulator, under = voice.sub;
    const u32* pitchAt = pitch;
    i32* excitationAt = dirty;
    opxy::i16* foundationAt = foundation;
    // Once the snap settles, the dirty pitch needs no bend multiply.
    if (snap == 0) {
        for (unsigned i = 0; i < opxy::block_frames; ++i) {
            const u32 inc = *pitchAt++;
            car += inc;
            mod += (inc >> 1) * ratio2;
            under += inc;
            pm += dIndex;
            const i32 s = sine(under);
            *foundationAt++ = static_cast<opxy::i16>(s);
            const i32 c0 = coarse(car + (static_cast<u32>(multiply(coarse(mod) * 65536, pm)) << 1));
            // Pre-drive, the sub feeding it so the growl pumps with the bottom;
            // then Crush folds it: the saturated wave drives a sine up to seven
            // quarter-turns, so the corners fold back into a dense, bright snarl.
            const i32 t = saturate(multiply(
                (c0 + (static_cast<opxy::i16>(s) * static_cast<opxy::i16>(kFeed) >> 15)) * 64, drive));
            *excitationAt++ = coarse(static_cast<u32>(t) * fold);
        }
    } else {
        for (unsigned i = 0; i < opxy::block_frames; ++i) {
            const u32 inc = *pitchAt++;
            const u32 bent = inc + (inc >> 12) * static_cast<u32>(snap);
            car += bent;
            mod += (bent >> 1) * ratio2;
            under += inc;
            pm += dIndex;
            const i32 s = sine(under);
            *foundationAt++ = static_cast<opxy::i16>(s);
            const i32 c0 = coarse(car + (static_cast<u32>(multiply(coarse(mod) * 65536, pm)) << 1));
            // Pre-drive, the sub feeding it so the growl pumps with the bottom;
            // then Crush folds it: the saturated wave drives a sine up to seven
            // quarter-turns, so the corners fold back into a dense, bright snarl.
            const i32 t = saturate(multiply(
                (c0 + (static_cast<opxy::i16>(s) * static_cast<opxy::i16>(kFeed) >> 15)) * 64, drive));
            *excitationAt++ = coarse(static_cast<u32>(t) * fold);
        }
    }
    voice.carrier = car;
    voice.modulator = mod;
    voice.sub = under;
    // Pass 2: dirty lows out, and the first vowel resonance (Chamberlin
    // state-variable). Separate passes keep each loop in registers.
    i32 low1 = voice.low1, low2 = voice.low2, lp1 = voice.lp1, bp1 = voice.bp1;
    for (unsigned left = opxy::block_frames; left; --left) {
        const unsigned i = opxy::block_frames - left;
        const i32 y = dirty[i] << 12;  // Q27
        low1 += multiply(y - low1, track);
        low2 += multiply(y - low1 - low2, track);
        const i32 x = y - low1 - low2;
        // Store x before the resonator reuses its register for damping.
        dirty[i] = x;
        const i32 high1 = x - multiply(kDamp1, bp1);
        k1 += d1;
        lp1 += multiply(k1, bp1);
        bp1 += multiply(k1, high1 - lp1);
        resonance[i] = bp1;
    }
    voice.low1 = low1;
    voice.low2 = low2;
    voice.lp1 = lp1;
    voice.bp1 = bp1;
    // Pass 3: the second resonance, the voice beside a little dry, and the
    // squash's two bands.
    i32 low[opxy::block_frames], high[opxy::block_frames];
    i32 lp2 = voice.lp2, bp2 = voice.bp2, split = voice.split;
    i32 peakLow = 0, peakHigh = 0;
    const i32* dirtyAt = dirty;
    const i32* resonanceAt = resonance;
    i32* lowAt = low;
    i32* highAt = high;
    for (unsigned i = 0; i < opxy::block_frames; ++i) {
        const i32 x = *dirtyAt++;
        k2 += d2;
        lp2 += multiply(k2, bp2);
        bp2 += multiply(k2, x - lp2 - multiply(kDamp2, bp2));
        const i32 voiced = multiply(x, kDry) + multiply(*resonanceAt++, kGain1) + multiply(bp2, kGain2);
        split += multiply(voiced - split, kSplit);
        const i32 l = split, h = voiced - split;
        *lowAt++ = l;
        *highAt++ = h;
        const i32 al = l < 0 ? -l : l, ah = h < 0 ? -h : h;
        peakLow = al > peakLow ? al : peakLow;
        peakHigh = ah > peakHigh ? ah : peakHigh;
    }
    voice.lp2 = lp2;
    voice.bp2 = bp2;
    voice.split = split;

    // Crush squashes both bands harder (upward to +18 dB) and lifts the top
    // band more as the contour brightens; the gains settle fast down, slower up.
    const i32 depth = 8192 + static_cast<i32>(crush * 3 >> 3);  // Q15: 0.25..1
    const i32 lift = 768 * depth >> 15;
    i32 target[2];
    target[0] = squash(loudness(static_cast<u32>(peakLow)), depth, lift) + 128;
    target[1] = squash(loudness(static_cast<u32>(peakHigh)), depth, lift) + 256 + (bright * 384 >> 15) * depth / 32768;
    i32 gain[2], step[2];
    for (unsigned b = 0; b < 2; ++b) {
        const i32 t = target[b], g = voice.level[b];
        voice.level[b] = t < g ? g + ((t - g) >> 1) : g + ((t - g) >> 3);
        const i32 l = linear(voice.level[b]) >> 1;  // Q11, just under 8x at most
        gain[b] = voice.linear[b];
        step[b] = (l - gain[b]) >> 6;
        voice.linear[b] = gain[b] + (step[b] << 6);
    }

    // Post-saturation glues the bands; then the gentle low-pass, and the
    // clean sub joins last.
    const i32 post = 384 + static_cast<i32>(crush * 3 >> 9);  // x1.5..x3, Q8
    const i32 level = (32768 - (sub >> 1)) * 26214 >> 15;  // the dirty branch's share, Q15 (0.8 down to 0.56)
    // The blocker's Q27 output times level * 2^4 is the old Q15 smooth times level * 2^16.
    const i32 level27 = level * 16, sub31 = sub * 65536;
    finish(voice, output, low, high, foundation, gain, step, post, level27, sub31);
}
}
