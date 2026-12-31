/* The colors of the live picture in the CIE 1931 diagram, for the waveform's window on the display (cine_drawn.c): x to the right, y up. No
 * camera of Canon's has it. Each pair of points: Y, Cb, Cr -> red, green, blue -> light by the inverse curve of the picture -> X, Y, Z of its
 * primaries -> x = X / (X + Y + Z), y = Y / (X + Y + Z).
 *
 * Only calculation, no word of Canon's. The numbers are from ITU-R BT.709, BT.2020 and BT.2100, from Canon's published curves of Canon Log
 * and Canon Log 3, and from the CIE 1931 table for 2 degrees. */
#include "cine_waveform.h"

#define LENGTH(a) (sizeof(a) / sizeof((a)[0]))
#define SIDE CINE_CIE_SIDE
#define TOP_CODE 1023
enum { MATRIX_709, MATRIX_601, MATRIX_2020, MATRIX_CINEMA, MATRICES };      /* Canon's numbers in its record of the live picture */
enum { RANGE_0_255, RANGE_16_254, RANGE_16_235, RANGE_0_1023, RANGE_64_1019, RANGE_64_940, RANGES };
enum { CURVE_SRGB, CURVE_ADOBE, CURVES = 6 };

/* Light at code 8 n of 1023, full scale 2^24 at code 1023; no light below black. PQ: 10,000 nit. Canon Log and Canon Log 3: Canon's curves by code,
 * black at 128, so their range of 64 to 940 is in them */
#define LIGHTS 129u
static const uint32_t light_of[5][LIGHTS] = {
    { /* SRGB */
      0, 10155, 20310, 30464, 40619, 50774, 61482, 73417, 86606, 101082, 116879, 134029, 152564, 172514, 193909, 216776, 241143, 267038, 294486,
      323513, 354144, 386403, 420314, 455900, 493185, 532190, 572938, 615450, 659747, 705851, 753781, 803558, 855201, 908731, 964165, 1021524,
      1080825, 1142087, 1205329, 1270567, 1337820, 1407105, 1478439, 1551839, 1627323, 1704905, 1784604, 1866434, 1950412, 2036555, 2124876,
      2215393, 2308120, 2403072, 2500264, 2599712, 2701430, 2805432, 2911733, 3020347, 3131289, 3244572, 3360211, 3478218, 3598609, 3721396,
      3846592, 3974212, 4104268, 4236774, 4371742, 4509185, 4649116, 4791549, 4936494, 5083966, 5233976, 5386537, 5541661, 5699360, 5859647,
      6022532, 6188029, 6356148, 6526902, 6700303, 6876362, 7055089, 7236498, 7420599, 7607404, 7796924, 7989169, 8184151, 8381882, 8582371,
      8785630, 8991671, 9200502, 9412136, 9626582, 9843852, 10063956, 10286905, 10512708, 10741376, 10972920, 11207349, 11444674, 11684906,
      11928053, 12174127, 12423136, 12675092, 12930003, 13187880, 13448733, 13712571, 13979404, 14249241, 14522092, 14797968, 15076876, 15358827,
      15643830, 15931894, 16223029, 16517244, 16814548,
    },
    { /* ADOBE */
      0, 390, 1793, 4373, 8232, 13447, 20080, 28183, 37803, 48981, 61753, 76153, 92213, 109962, 129427, 150633, 173604, 198364, 224935, 253336,
      283587, 315709, 349718, 385634, 423471, 463248, 504979, 548680, 594367, 642052, 691752, 743478, 797244, 853064, 910950, 970914, 1032968,
      1097125, 1163395, 1231790, 1302320, 1374997, 1449832, 1526834, 1606014, 1687382, 1770947, 1856720, 1944709, 2034925, 2127375, 2222070,
      2319018, 2418228, 2519708, 2623467, 2729514, 2837856, 2948501, 3061458, 3176735, 3294339, 3414277, 3536559, 3661190, 3788179, 3917532,
      4049257, 4183361, 4319851, 4458734, 4600017, 4743707, 4889810, 5038333, 5189282, 5342665, 5498487, 5656754, 5817474, 5980653, 6146296,
      6314409, 6484999, 6658072, 6833633, 7011689, 7192246, 7375308, 7560882, 7748973, 7939588, 8132731, 8328408, 8526625, 8727387, 8930699,
      9136567, 9344996, 9555991, 9769558, 9985701, 10204425, 10425737, 10649640, 10876140, 11105242, 11336951, 11571271, 11808207, 12047764,
      12289948, 12534762, 12782212, 13032301, 13285036, 13540419, 13798457, 14059153, 14322512, 14588538, 14857237, 15128611, 15402666, 15679407,
      15958836, 16240960, 16525781, 16813304,
    },
    { /* CLOG */
      0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8070, 16467, 25204, 34296, 43756, 53600, 63843, 74502, 85592, 97132, 109140, 121634,
      134635, 148163, 162240, 176887, 192128, 207987, 224489, 241660, 259527, 278119, 297464, 317593, 338539, 360333, 383012, 406609, 431163,
      456713, 483299, 510962, 539747, 569698, 600864, 633294, 667038, 702150, 738686, 776703, 816261, 857423, 900253, 944820, 991194, 1039448,
      1089658, 1141904, 1196267, 1252835, 1311696, 1372943, 1436673, 1502987, 1571989, 1643789, 1718499, 1796239, 1877130, 1961300, 2048883,
      2140016, 2234844, 2333516, 2436189, 2543024, 2654190, 2769863, 2890225, 3015467, 3145787, 3281390, 3422490, 3569310, 3722083, 3881049,
      4046460, 4218577, 4397671, 4584026, 4777936, 4979708, 5189659, 5408122, 5635442, 5871977, 6118102, 6374204, 6640690, 6917979, 7206509,
      7506737, 7819136, 8144200, 8482442, 8834397, 9200621, 9581691, 9978211, 10390806, 10820127, 11266854, 11731691, 12215373, 12718664, 13242359,
      13787285, 14354303, 14944308, 15558232, 16197045, 16861757,
    },
    { /* PQ */
      0, 2, 9, 20, 36, 58, 87, 124, 169, 224, 291, 369, 461, 569, 693, 836, 999, 1185, 1396, 1633, 1901, 2201, 2536, 2910, 3326, 3788, 4299, 4865,
      5489, 6177, 6934, 7765, 8677, 9676, 10770, 11965, 13270, 14694, 16245, 17935, 19773, 21771, 23941, 26297, 28852, 31622, 34623, 37872, 41388,
      45190, 49301, 53742, 58539, 63717, 69305, 75333, 81832, 88838, 96387, 104520, 113277, 122706, 132854, 143774, 155522, 168158, 181745, 196354,
      212057, 228934, 247070, 266556, 287489, 309974, 334124, 360058, 387907, 417809, 449913, 484378, 521377, 561094, 603727, 649489, 698608,
      751329, 807918, 868657, 933852, 1003831, 1078947, 1159580, 1246140, 1339066, 1438833, 1545950, 1660969, 1784481, 1917126, 2059592, 2212623,
      2377019, 2553646, 2743436, 2947399, 3166622, 3402281, 3655649, 3928098, 4221115, 4536308, 4875417, 5240327, 5633076, 6055876, 6511122,
      7001412, 7529564, 8098634, 8711941, 9373090, 10085997, 10854918, 11684481, 12579722, 13546121, 14589647, 15716800, 16934668,
    },
    { /* CLOG3 */
      0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4075, 8150, 12225, 16321, 20594, 25081, 29794, 34743, 39941, 45401, 51135, 57156, 63481,
      70123, 77099, 84426, 92120, 100202, 108689, 117603, 126965, 136798, 147124, 157969, 169360, 181322, 193886, 207081, 220939, 235494, 250780,
      266834, 283695, 301403, 320000, 339533, 360047, 381591, 404219, 427983, 452941, 479154, 506684, 535597, 565963, 597855, 631350, 666527,
      703473, 742275, 783026, 825826, 870776, 917985, 967566, 1019638, 1074327, 1131765, 1192088, 1255443, 1321981, 1391863, 1465257, 1542338,
      1623293, 1708316, 1797611, 1891394, 1989889, 2093333, 2201975, 2316077, 2435912, 2561769, 2693950, 2832774, 2978573, 3131699, 3292519,
      3461420, 3638809, 3825112, 4020776, 4226273, 4442095, 4668763, 4906821, 5156841, 5419425, 5695203, 5984839, 6289030, 6608506, 6944036,
      7296427, 7666525, 8055220, 8463447, 8892188, 9342473, 9815385, 10312060, 10833694, 11381540, 11956915, 12561202, 13195855, 13862400, 14562438,
      15297653, 16069813, 16880774,
    },
};
static const uint8_t light_index[CURVES] = { 0, 1, [CINE_CURVE_LOG] = 2, [CINE_CURVE_PQ] = 3, [CINE_CURVE_HLG] = 0xFF, [CINE_CURVE_LOG_3] = 4 };
/* One hundredth of a white area (Log, standard), 1 cd/m2 in PQ: below it the noise decides the color */
static const uint32_t dark_of[5] = { 167772, 167772, 20223, 1678, 10294 };

enum { GAMUT_709, GAMUT_2020, GAMUT_CINEMA, GAMUT_ADOBE };
static const int16_t xyz_of[4][9] =     /* X, Y and X + Y + Z of red, green and blue, 1/4096. The white of all is D65 */
{
    { 1689, 1465, 739, 871, 2929, 296, 2639, 4882, 4928 },      /* BT.709, sRGB */
    { 2609, 592, 692, 1076, 2777, 243, 3685, 3484, 5280 },      /* BT.2020 */
    { 2933, 531, 429, 1070, 3562, -536, 3963, 3125, 5362 },     /* Cinema Gamut */
    { 2362, 760, 771, 1218, 2570, 308, 3691, 3619, 5140 },      /* Adobe RGB */
};
/* Cr of red, Cb and Cr of green, Cb of blue, 1/4096; for BT.709 (also Cinema Gamut), BT.601, BT.2020 */
static const int16_t ycc_of[3][3][4] =
{
    { { 6450, -767, -1917, 7601 }, { 5743, -1410, -2925, 7258 }, { 6040, -674, -2340, 7706 } },     /* 0 to 1023 */
    { { 6306, -750, -1875, 7431 }, { 5614, -1378, -2860, 7096 }, { 5905, -659, -2288, 7534 } },     /* Log: 896 codes for Cb and Cr, 876 for Y */
    { { 7365, -876, -2189, 8678 }, { 6557, -1609, -3340, 8287 }, { 6896, -770, -2672, 8799 } },     /* 64 to 940, made to 0 to 1023 */
};

static struct
{
    const uint32_t *light;
    const int16_t *xyz, *ycc;
    int32_t black, white;       /* first code; factor of Y, 1/4096 */
    uint32_t dark, factor;      /* factor: brightness of one pair of points, 1/256 */
} C;

/* As bright as the unit makes a vectorscope: 1 for 16 of the 2048 x 1080 points of its picture */
#define UNIT_POINTS (2048u * 1080u / 16u)

/* Prepares the CIE diagram for the colors of this picture: which curve, which primaries, which factors for Cb and Cr. Call it before the first
 * cine_counted_cie_line_count() of a picture.
 * points: how many points of the picture will be counted. With it a cell gets as bright as the camera's own unit would make it.
 * Returns 0: the matrix, the range or the curve is not known, or there are no points, so no CIE diagram is possible. 1: ready. */
uint32_t cine_counted_cie_begin(const struct cine_picture *picture, uint32_t points)
{
    static const uint8_t gamut_of[MATRICES] = { GAMUT_709, GAMUT_709, GAMUT_2020, GAMUT_CINEMA };
    const uint32_t matrix = picture->matrix, range = picture->range, curve = picture->curve;
    if (!points || !picture->known || matrix >= MATRICES || range >= RANGES || curve >= CURVES || light_index[curve] == 0xFFu)
        return 0;
    const uint32_t log = curve == CINE_CURVE_LOG || curve == CINE_CURVE_LOG_3, narrow = !log && range != RANGE_0_1023 && range != RANGE_0_255;
    C.light = light_of[light_index[curve]];
    C.dark = dark_of[light_index[curve]];
    C.xyz = xyz_of[curve == CURVE_ADOBE ? GAMUT_ADOBE : gamut_of[matrix]];
    C.ycc = ycc_of[log ? 1u : 2u * narrow][matrix == MATRIX_CINEMA ? MATRIX_709 : matrix];
    C.black = narrow ? 64 : 0;
    C.white = narrow ? 4783 : 4096;
    C.factor = 2u * 256u * UNIT_POINTS / points;
    return 1;
}

/* Light of a code (1/4096 of a level) after the curve, straight between two entries of the table */
static uint32_t linear_light(int32_t code)
{
    code = code < 0 ? 0 : code > TOP_CODE << 12 ? TOP_CODE << 12 : code;
    const uint32_t at = (uint32_t)code >> 15, part = (uint32_t)code >> 8 & 127u;
    return C.light[at] + ((C.light[at + 1u] - C.light[at]) * part >> 7);
}

/* The cell in one direction: "first" is the cell of 0, "part" of "all" lies "way" further, rounded. 512 more keep the number positive */
static int32_t cell_on_axis(int32_t first, int32_t way, int32_t part, int32_t all)
{
    const uint32_t up = (uint32_t)((1025 + 2 * first) * (all >> 1) + way * part);
    return (int32_t)(up / (uint32_t)all) - 512;
}

/* Where in the CIE diagram does this color lie?
 * y, cb, cr: the color in codes of 10 bits. place: gets the column and the line of its cell. Both can lie outside of the diagram.
 * Returns 0: too dark for a color, place is not written. 1: found. */
uint32_t cine_counted_cie_cell_find(uint32_t y, uint32_t cb, uint32_t cr, int32_t place[2])
{
    const int32_t level = ((int32_t)y - C.black) * C.white, u = (int32_t)cb - 512, v = (int32_t)cr - 512;
    uint32_t r = linear_light(level + C.ycc[0] * v), g = linear_light(level + C.ycc[1] * u + C.ycc[2] * v), b = linear_light(level + C.ycc[3] * u);
    if (r < C.dark && g < C.dark && b < C.dark)
        return 0;
    while ((r | g | b) >> 17)
    {
        r >>= 1;
        g >>= 1;
        b >>= 1;
    }
    const int16_t *m = C.xyz;
    const int32_t red = (int32_t)r, green = (int32_t)g, blue = (int32_t)b;
    const int32_t x = (m[0] * red + m[1] * green + m[2] * blue) >> 10, up = (m[3] * red + m[4] * green + m[5] * blue) >> 10;
    const int32_t all = (m[6] * red + m[7] * green + m[8] * blue) >> 10;    /* below 2^21, never 0 */
    place[0] = cell_on_axis(CINE_CIE_X0, CINE_CIE_UNIT, x, all);
    place[1] = cell_on_axis(CINE_CIE_Y0, -CINE_CIE_UNIT, up, all);
    return 1;
}

/* Two points in each word: Cb, Y, Cr, Y from the lowest byte on; the colors are signed bytes */
void cine_counted_cie_line_count(const volatile uint32_t *from, uint32_t pairs, uint8_t *counts)
{
    while (pairs--)
    {
        const uint32_t two = *from++;
        const uint32_t y = ((two >> 8 & 0xFFu) + (two >> 24)) * 2u, cb = ((two & 0xFFu) ^ 0x80u) * 4u, cr = ((two >> 16 & 0xFFu) ^ 0x80u) * 4u;
        int32_t place[2];
        /* outside: a color of Cinema Gamut beyond the horseshoe */
        if (!cine_counted_cie_cell_find(y, cb, cr, place) || (uint32_t)place[0] >= SIDE || (uint32_t)place[1] >= SIDE)
            continue;
        uint8_t *cell = counts + (uint32_t)place[1] * SIDE + (uint32_t)place[0];
        if (*cell < 0xFFu)
            ++*cell;
    }
}

/* Column and line of the corners, each figure closed: BT.709; BT.2020; the colors of single wavelengths, 390 to 700 nm, and the straight line
 * of the purples. No wavelength between two corners is a cell off the line */
static const uint8_t outline[][2] =
{
    {187, 155}, {92, 79}, {50, 230}, {187, 155},
    {206, 165}, {56, 24}, {45, 234}, {206, 165},
    {57, 246}, {45, 235}, {32, 207}, {19, 158}, {10, 96}, {9, 58}, {13, 33}, {17, 22}, {23, 16}, {31, 13}, {47, 19}, {74, 37}, {116, 76},
    {214, 173}, {57, 246},
};
#define CORNERS 4u      /* with the first one again */
#define DIM 64u         /* light of the horseshoe, 0 to 254 */

/* A straight line of cells from one corner to the other; a cell with a color of the picture stays */
static void draw_stroke(const uint8_t from[2], const uint8_t to[2], uint8_t light_of_line, uint8_t *lights)
{
    int32_t dx = to[0] - from[0], dy = to[1] - from[1];
    const int32_t right = dx < 0 ? -1 : 1, down = dy < 0 ? -(int32_t)SIDE : (int32_t)SIDE;
    dx = dx < 0 ? -dx : dx;
    dy = dy < 0 ? -dy : dy;
    int32_t cell = from[1] * (int32_t)SIDE + from[0], off = dx - dy;
    for (int32_t left = dx > dy ? dx : dy; left >= 0; left--)
    {
        if (!lights[cell])
            lights[cell] = light_of_line;
        const int32_t twice = 2 * off;
        if (twice > -dy)
        {
            off -= dy;
            cell += right;
        }
        if (twice < dx)
        {
            off += dx;
            cell += down;
        }
    }
}

/* Makes the finished diagram out of the counts, in the same memory. Each cell with a count gets its light, at least 1. Then the outlines are drawn
 * into the free cells: BT.709 and BT.2020 in the second color, the horseshoe of all visible colors in a weak light.
 * counts: 256 x 256 cells, one byte each, line by line. Call it once, behind the last line of the picture. */
void cine_counted_cie_map_finish(uint8_t *counts)
{
    for (uint32_t i = 0; i < SIDE * SIDE; i++)
        if (counts[i])
        {
            const uint32_t bright = counts[i] * C.factor >> 8;
            counts[i] = bright > 254u ? 254u : bright ? bright : 1u;
        }
    for (uint32_t i = 1; i < LENGTH(outline); i++)
        if (i != CORNERS && i != 2u * CORNERS)
            draw_stroke(outline[i - 1u], outline[i], i < 2u * CORNERS ? CINE_SECOND : DIM, counts);
}
