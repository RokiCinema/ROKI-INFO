/*
 * ROKI INFO - actual clip resolution and frame rate for Lumix DC-S5
 * S5 Unlocker Plugin SDK API v1.1
 *
 * Displays recording format, numeric QID and CMOS/BODY temperatures.
 * The complete INFO overlay is hidden while recording and restored after REC.
 *
 * Optional config: S5PLUG/INFO.TXT
 *
 *   lcd_x=5    LCD horizontal position; -1 centers the overlay
 *   lcd_y=80   LCD vertical position
 *   evf_x=5    EVF horizontal position; -1 centers the overlay
 *   evf_y=72   EVF vertical position
 */
#include "s5p_abi.h"

#define CLUT_TRANS 0u
#define CLUT_DARK 1u
#define CLUT_WHITE 2u
#define FONT_W 5u
#define FONT_H 7u
#define FONT_SCALE 1u       /* compact 5x7 glyph with a one-pixel dark outline */
#define CELL_W ((FONT_W + 1u) * FONT_SCALE) /* 6 px per character cell */
#define DISPLAY_CELLS 32u
#define DEFAULT_X 5
#define DEFAULT_Y 80
#define DEFAULT_EVF_Y 72
#define VIEWPORT_W 360u

/* The v3 host marks the active display and ping-pong surface in reserved.
 * Keep fallbacks so this source also builds with older SDK header copies. */
#ifndef S5P_OSD_EVF
#define S5P_OSD_EVF 1u
#endif
#ifndef S5P_OSD_SECOND
#define S5P_OSD_SECOND 2u
#endif

static const s5p_host_api_t *g_api;
static int16_t g_lcd_x = DEFAULT_X;
static uint16_t g_lcd_y = DEFAULT_Y;
static int16_t g_evf_x = DEFAULT_X;
static uint16_t g_evf_y = DEFAULT_EVF_Y;
static volatile uint16_t g_width;
static volatile uint16_t g_height;
static volatile uint16_t g_qid;
static volatile uint32_t g_fps_num;
static volatile uint32_t g_fps_den;
static volatile uint8_t g_info_valid;
static volatile uint8_t g_look_active;
static volatile uint8_t g_is_recording;
static volatile int16_t g_cmos_temp_c10;
static volatile int16_t g_body1_temp_c10;
static volatile int16_t g_body2_temp_c10;
static volatile uint8_t g_health_valid;
static volatile uint8_t g_health_lock;
static uint16_t g_health_ticks;
#define HEALTH_SAMPLE_INTERVAL 25u

/* ARIA uses CineLook slot 0 in the S5 Unlocker v3 camera host.
 * This is the host's reserved slot address; no Unlocker source changes are needed. */
#define ARIA_CINELOOK_SLOT0_ADDR 0x07EEDF00u
#define ARIA_PHOTO_STYLE_MY1 30u

// Recognize ARIA through its active CineLook slot. ARIA uses My Photo Style 1 with a V-Log base.
static uint8_t aria_look_active(void) {
    const volatile s5p_cinelook_t *cl;
    if (g_api == 0 || g_api->api_minor < S5P_API_MINOR_V12 ||
        g_api->get_photo_style == 0 ||
        g_api->get_photo_style() != ARIA_PHOTO_STYLE_MY1)
        return 0u;

    cl = (const volatile s5p_cinelook_t *)(uintptr_t)ARIA_CINELOOK_SLOT0_ADDR;
    if (cl->enable != 1u || cl->slot_idx != 0u ||
        cl->target_style != ARIA_PHOTO_STYLE_MY1)
        return 0u;

    return 1u;
}

static const uint8_t FONT[59][7] = {
    {0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0},
    {4,8,8,8,8,8,4},
    {8,4,4,4,4,4,8},
    {0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0},
    {0,0,0,31,0,0,0},
    {0,0,0,0,0,12,12},
    {1,2,2,4,8,8,16},
    {14,17,19,21,25,17,14},
    {4,12,4,4,4,4,14},
    {14,17,1,6,8,16,31},
    {30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2},
    {31,16,30,1,1,17,14},
    {14,16,30,17,17,17,14},
    {31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14},
    {14,17,17,15,1,2,12},
    {0,4,4,0,4,4,0},
    {0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0},
    {14,17,1,2,4,0,4},
    {0,0,0,0,0,0,0},
    {14,17,17,31,17,17,17},
    {30,17,17,30,17,17,30},
    {14,17,16,16,16,17,14},
    {30,17,17,17,17,17,30},
    {31,16,16,30,16,16,31},
    {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15},
    {17,17,17,31,17,17,17},
    {14,4,4,4,4,4,14},
    {8,4,4,4,4,20,8},
    {17,18,20,24,20,18,17},
    {16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},
    {17,25,25,21,19,19,17},
    {14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},
    {14,17,17,17,21,18,13},
    {30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30},
    {31,4,4,4,4,4,4},
    {17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4},
    {17,17,17,21,21,21,10},
    {17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},
    {31,1,2,4,8,16,31},
};

static uint8_t glyph_index(char c) {
    /* The compact bitmap contains uppercase letters only. Convert lowercase
     * QID labels to uppercase instead of rendering those characters blank. */
    if (c >= 'a' && c <= 'z') c = (char)(c - ('a' - 'A'));
    if (c >= ' ' && c <= 'Z') return (uint8_t)(c - ' ');
    return (uint8_t)('?' - ' ');
}

typedef struct { uint16_t qid; char label[23]; } quality_entry_t;
static const quality_entry_t QUALITY_MAP[] = {
    {18u, "1080P 60P"},
    {19u, "1080P 50P"},
    {20u, "1080P 30P"},
    {21u, "1080P 25P"},
    {28u, "4K MP4 8-Bit 23.97P"},
    {29u, "4K MP4 8-Bit 25P"},
    {31u, "4K MP4 8-Bit 23.98P"},
    {33u, "1080P MP4 8-Bit 59.94P"},
    {34u, "1080P MP4 8-Bit 50P"},
    {35u, "1080P MP4 8-Bit 29.97P"},
    {36u, "1080P MP4 8-Bit 25P"},
    {38u, "1080P MP4 8-Bit 23.98P"},
    {61u, "4K 420 8B 30P"},
    {63u, "4K 420 8B 24P"},
    {65u, "1080P 420 8B 60P"},
    {68u, "1080P 420 8B 30P"},
    {74u, "1080P 420 8B 24P"},
    {139u, "3K OG 59.94P"},
    {140u, "3K OG 50P"},
    {141u, "3K OG 10-Bit 24P"},
    {142u, "4K CS 10-Bit 48P"},
    {144u, "C4K 29.97P ALL-I"},
    {146u, "C4K 8-Bit 59.94P"},
    {147u, "C4K 8-Bit 50P"},
    {148u, "C4K 10-Bit 29.97P"},
    {149u, "C4K 8-Bit 29.97P"},
    {150u, "C4K 10-Bit 23.98P"},
    {151u, "C4K 8-Bit 23.98P"},
    {152u, "C4K 23.98P ALL-I"},
    {153u, "C4K 10-Bit True 24P"},
    {154u, "C4K 24.00P ALL-I"},
    {155u, "4K 10-Bit 59.94P"},
    {156u, "4K 10-Bit 50P"},
    {157u, "3K OG 10-Bit 48P"},
    {158u, "S35 4K 10-Bit 48P"},
    {159u, "4K 8-Bit 59.94P"},
    {160u, "4K 8-Bit 50P"},
    {161u, "4K 10-Bit 29.97P"},
    {162u, "4k 10-Bit 25P"},
    {163u, "4K 10-Bit 29.97P ALL-I"},
    {165u, "4K 8-Bit 29.97P"},
    {166u, "4k 8-Bit 25P"},
    {167u, "4K 8-Bit 23.98P"},
    {168u, "4K 10-Bit 23.98P"},
    {169u, "4K 23.98P ALL-I"},
    {171u, "4K 10-Bit True 24P"},
    {172u, "4K 24.00P ALL-I"},
    {177u, "4K 30P"},
    {178u, "4K 25P"},
    {179u, "4K 24P"},
    {180u, "1080P 24P"},
    {181u, "4K-A 29.97P ALL-I"},
    {184u, "4K-A 23.98P ALL-I"},
    {186u, "4K-A 10-Bit 24P"},
    {187u, "4K-A 24.00P ALL-I"},
    {188u, "1080P 59.94P ALL-I"},
    {190u, "1080P 10-Bit 59.94P"},
    {191u, "1080P 10-Bit 50P"},
    {192u, "1080P 8-Bit 59.94P"},
    {193u, "1080P 8-Bit 50P"},
    {202u, "1080P 29.97P ALL-I"},
    {204u, "1080P 10-Bit 29.97P"},
    {205u, "1080P 10-Bit 25P"},
    {206u, "1080P 8-Bit 29.97P"},
    {207u, "1080P 8-Bit 25P"},
    {208u, "1080P 23.98P ALL-I"},
    {209u, "1080P 10-Bit 23.98P"},
    {210u, "1080P 8-Bit 23.98P"},
    {211u, "1080P 24.00P ALL-I"},
    {222u, "C4K 422 10B 24P"},
    {223u, "C4K 420 8B 24P"},
    {224u, "C4K 422 10B 23.98P AI"},
    {226u, "C4K 422 10B T24P AI"},
    {227u, "4K 420 8B 60P"},
    {228u, "4K 422 10B 30P"},
    {229u, "4K 422 10B 30P AI"},
    {230u, "4K 422 10B 24P"},
    {231u, "4K 422 10B 23.98P AI"},
    {233u, "4K 422 10B T24P AI"},
    {237u, "6K OG 10-BIT 24P"},
    {238u, "4K-A 10-Bit 30P"},
//    {241u, "5.9K 23.98P 10-Bit"},
    {241u, "4K CS 10-Bit 24P"},
    {243u, "5.9K 10-Bit 25P"},
    {244u, "5.9K 10-Bit 29.97P"},
    {245u, "1080P 422 10B 60P AI"},
    {246u, "1080P 10-Bit 60P"},
    {247u, "1080P 10-Bit 30P"},
    {248u, "1080P 10-Bit 30P"},
    {249u, "4K MP4 10-Bit 59.94P"},
    {250u, "4K MP4 10-Bit 50P"},
    {251u, "4K MP4 10-Bit 29.97P"},
    {252u, "4K MP4 10-Bit 25P"},
    {253u, "4K MP4 10-Bit 23.98P"},
    {254u, "C4K 10-Bit 25P"},
    {255u, "C4K 8-Bit 25P"},
    {323u, "C4K 10-Bit 24P"},
    {324u, "C4K 420 8B 24P"},
    {328u, "4K 420 8B 60P"},
    {329u, "4K 422 10B 30P"},
    {331u, "4K 422 10B 24P"},
    {347u, "1080P 422 10B 60P"},
    {349u, "1080P 422 10B 30P"},
    {351u, "1080P 422 10B 24P"},
    {378u, "C4K 422 10B 30P AI"},
    {379u, "C4K 420 8B 60P"},
    {380u, "C4K 420 8B 30P"},
    {381u, "C4K 422 10B 30P"},
    {383u, "C4K 420 8B 60P"},
    {384u, "C4K 420 8B 30P"},
    {385u, "C4K 422 10B 30P"},
    {394u, "4K 420 8B 50P"},
    {395u, "4K 422 10B 25P"},
    {396u, "1080P 422 10B 50P"},
    {397u, "1080P 422 10B 25P"},
    {398u, "4K 420 8B 50P"},
    {399u, "4K 422 10B 25P"},
    {400u, "1080P 422 10B 50P"},
    {401u, "1080P 422 10B 25P"},
    {402u, "3K OG 10-Bit 60P"},
    {405u, "C4K 10B 48P"},
    {406u, "4K 420 10B 60P"},
    {407u, "4K 420 10B 50P"},
    {408u, "3K OG 10-Bit 48P"},
    {422u, "6K OG 10-Bit 24P"},
    {426u, "5.9K 10B 24P"},
    {428u, "5.9K 10B 25P"},
    {429u, "5.9K 10B 30P"},
    {436u, "4K 420 10B 60P"},
    {437u, "4K 420 10B 50P"},
    {462u, "4K 420 8B 25P"},
    {463u, "1080P 420 8B 50P"},
    {464u, "1080P 420 8B 25P"},
    {465u, "4K 420 8B 25P"},
    {466u, "1080P 420 8B 50P"},
    {467u, "1080P 420 8B 25P"},
    {471u, "C4K 422 10B 25P"},
    {472u, "C4K 420 8B 25P"},
    {473u, "C4K 420 8B 50P"},
    {656u, "C4K 422 10B 25P"},
    {657u, "C4K 420 8B 25P"},
    {658u, "C4K 420 8B 50P"},
};

/* Remember only pixels actually drawn by this overlay.  The LCD MF frame
 * shares the visible OSD area on some firmware revisions, so never clear a
 * full text band: erase only the glyph pixels written on the previous paint. */
/* The host exposes exactly four OSD surfaces: LCD/EVF x first/second
 * ping-pong buffer.  Select history from those explicit host flags rather than
 * maintaining an LRU table of framebuffer addresses.  The LRU approach can
 * recycle a history while the other ping-pong surface is still in use, causing
 * stale glyph erasure and intermittent doubled/flickering text. */
#define OSD_PAGES 4u
#define ROWS 7u
static uint8_t g_prev_glyph[OSD_PAGES][ROWS][DISPLAY_CELLS][FONT_H];
static uint16_t g_prev_x[OSD_PAGES];
static uint16_t g_prev_y[OSD_PAGES];

static uint8_t page_for_osd(const s5p_osd_t *osd) {
    uint8_t page = (osd->reserved & S5P_OSD_EVF) ? 2u : 0u;
    if ((osd->reserved & S5P_OSD_SECOND) != 0u) ++page;
    return page;
}

static const uint8_t *glyph_for_char(char c) {
    static const uint8_t colon_glyph[7] = {0, 4, 4, 0, 4, 4, 0};
    static const uint8_t degree_glyph[7] = {6, 9, 9, 6, 0, 0, 0};
    return (c == ':') ? colon_glyph :
           (c == '^') ? degree_glyph : FONT[glyph_index(c)];
}

static void draw_fixed_text(const s5p_osd_t *osd, uint16_t x, uint16_t y,
                            const char *text, uint8_t cells, uint8_t row_index,
                            uint8_t page) {
    uint8_t (*history)[DISPLAY_CELLS][FONT_H];
    if (row_index >= ROWS || page >= OSD_PAGES) return;
    history = g_prev_glyph[page];

    for (uint8_t i = 0u; i < cells && i < DISPLAY_CELLS; ++i) {
        char c = (text != 0 && text[i] != '\0') ? text[i] : ' ';
        const uint8_t *glyph = glyph_for_char(c);
        uint16_t cell_x = (uint16_t)(x + (uint16_t)i * CELL_W);

        for (uint16_t ry = 0u; ry < FONT_H; ++ry) {
            uint16_t py = (uint16_t)(y + ry * FONT_SCALE);
            if (py >= osd->h) continue;
            uint8_t *fbrow = osd->fb + (uint32_t)py * osd->pitch;
            uint8_t old_bits = history[row_index][i][ry];
            uint8_t new_bits = glyph[ry];

            for (uint16_t rx = 0u; rx < FONT_W; ++rx) {
                uint8_t bit = (uint8_t)(0x10u >> rx);
                uint16_t px = (uint16_t)(cell_x + rx * FONT_SCALE);
                if (px >= osd->w) continue;
                if ((old_bits & bit) != 0u) fbrow[px] = CLUT_TRANS;
                if ((new_bits & bit) != 0u) fbrow[px] = CLUT_WHITE;
            }
            history[row_index][i][ry] = new_bits;
        }
    }
}

/* The layout moved on this surface (LCD <-> EVF): erase the old pixels at the
 * old position before anything is drawn at the new one. */
static void move_surface_layout(const s5p_osd_t *osd, uint16_t x, uint16_t y,
                                uint16_t line_step, uint8_t page) {
    if (g_prev_x[page] == x && g_prev_y[page] == y) return;
    for (uint8_t row = 0u; row < ROWS; ++row)
        draw_fixed_text(osd, g_prev_x[page],
                        (uint16_t)(g_prev_y[page] + row * line_step),
                        0, DISPLAY_CELLS, row, page);
    g_prev_x[page] = x;
    g_prev_y[page] = y;
}

/* Small freestanding unsigned divider: the S5P linker does not provide
 * compiler runtime helpers such as __udivsi3. Keep all division in C. */
static uint32_t divmod_u32(uint32_t numerator, uint32_t denominator,
                           uint32_t *remainder_out) {
    uint32_t quotient = 0u;
    uint64_t remainder = 0u;
    if (denominator == 0u) {
        if (remainder_out != 0) *remainder_out = 0u;
        return 0u;
    }
    for (int bit = 31; bit >= 0; --bit) {
        remainder = (remainder << 1) | ((numerator >> bit) & 1u);
        if (remainder >= denominator) {
            remainder -= denominator;
            quotient |= ((uint32_t)1u << bit);
        }
    }
    if (remainder_out != 0) *remainder_out = (uint32_t)remainder;
    return quotient;
}

static uint8_t append_uint(char *out, uint8_t pos, uint32_t value) {
    char reverse[10];
    uint8_t n = 0u;
    do {
        uint32_t remainder = 0u;
        value = divmod_u32(value, 10u, &remainder);
        reverse[n++] = (char)('0' + remainder);
    } while (value != 0u && n < 10u);
    while (n != 0u) out[pos++] = reverse[--n];
    return pos;
}

/* Format the API's rational frame rate without floating point.
 * Integer rates are shown as 24p; fractional rates as 23.976p. */
static void format_info(char out[DISPLAY_CELLS + 1u], uint16_t width,
                        uint16_t height, uint32_t fps_num, uint32_t fps_den) {
    uint8_t n = 0u;
    uint32_t milli;
    uint32_t remainder;
    uint32_t whole;
    for (uint8_t i = 0u; i < DISPLAY_CELLS + 1u; ++i) out[i] = '\0';
    if (width == 0u || height == 0u || fps_num == 0u || fps_den == 0u) return;

    n = append_uint(out, n, width);
    out[n++] = 'X';
    n = append_uint(out, n, height);
    out[n++] = ' ';

    whole = divmod_u32(fps_num, fps_den, &remainder);
    if (remainder == 0u) {
        n = append_uint(out, n, whole);
    } else {
        uint32_t fraction;
        /* Rounded to nearest 0.001 fps; enough to distinguish 23.976 from 24. */
        milli = divmod_u32(fps_num * 1000u + (fps_den / 2u), fps_den, 0);
        whole = divmod_u32(milli, 1000u, &fraction);
        n = append_uint(out, n, whole);
        out[n++] = '.';
        {
            uint32_t hundreds, tens, units;
            hundreds = divmod_u32(fraction, 100u, &remainder);
            tens = divmod_u32(remainder, 10u, &units);
            out[n++] = (char)('0' + hundreds);
            out[n++] = (char)('0' + tens);
            out[n++] = (char)('0' + units);
        }
    }
    out[n++] = 'P';
    out[n] = '\0';
}

/* Sample SDK health data at about 2 Hz, matching the former ROKITEMP plugin. */
static void refresh_health(void) {
    s5p_health_t health;
    if (g_api == 0 || g_api->get_system_health == 0) return;
    if (++g_health_ticks < HEALTH_SAMPLE_INTERVAL) return;
    g_health_ticks = 0u;
    if (g_api->get_system_health(&health) != 0) return;
    if (__sync_lock_test_and_set(&g_health_lock, 1u) != 0u) return;
    g_cmos_temp_c10 = health.cmos_temp_c10;
    g_body1_temp_c10 = health.body1_temp_c10;
    g_body2_temp_c10 = health.body2_temp_c10;
    g_health_valid = 1u;
    __sync_lock_release(&g_health_lock);
}

static void format_temp(char out[10], int16_t temp_c10) {
    uint16_t value = (temp_c10 < 0) ? (uint16_t)(-(int32_t)temp_c10) : (uint16_t)temp_c10;
    uint16_t whole = (uint16_t)(value / 10u);
    uint8_t pos = 0u;
    char reverse[5];
    uint8_t count = 0u;
    if (temp_c10 < 0) out[pos++] = '-';
    do {
        reverse[count++] = (char)('0' + (whole % 10u));
        whole = (uint16_t)(whole / 10u);
    } while (whole != 0u && count < 5u);
    while (count != 0u) out[pos++] = reverse[--count];
    out[pos++] = '.';
    out[pos++] = (char)('0' + (value % 10u));
    out[pos++] = '^'; /* rendered as a degree symbol */
    out[pos++] = 'C';
    out[pos] = '\0';
}

static void format_qid_line(char out[DISPLAY_CELLS + 1u]) {
    uint8_t pos = 0u;
    for (uint8_t i = 0u; i < DISPLAY_CELLS + 1u; ++i) out[i] = '\0';
    out[pos++] = 'Q'; out[pos++] = 'I'; out[pos++] = 'D'; out[pos++] = ':'; out[pos++] = ' ';
    if (g_info_valid != 0u && g_qid != 0u) pos = append_uint(out, pos, g_qid);
    else { out[pos++] = '-'; out[pos++] = '-'; }
    out[pos] = '\0';
}

/* Show LOOK ACTIVE only after the core confirms that the live-view LUT
 * stage actually replaced its stock table with the selected ROKI LOOK. */
static void format_look_line(char out[DISPLAY_CELLS + 1u]) {
    static const char active[] = "LOOK ACTIVE";
    for (uint8_t i = 0u; i < DISPLAY_CELLS + 1u; ++i) out[i] = ' ';
    if (g_look_active != 0u) {
        for (uint8_t i = 0u; active[i] != '\0' && i < DISPLAY_CELLS; ++i)
            out[i] = active[i];
    }
    out[DISPLAY_CELLS] = '\0';
}

static void format_temp_line(char out[DISPLAY_CELLS + 1u], const char *label,
                              int16_t value, uint8_t valid) {
    uint8_t pos = 0u;
    uint8_t label_len = 0u;
    char temp[10];

    /* Reserve a fixed six-character label column so all temperatures
       start at the same horizontal position (CMOS: vs. BODY1/BODY2:). */
    while (*label != '\0' && pos < DISPLAY_CELLS) {
        out[pos++] = *label++;
        ++label_len;
    }
    while (label_len < 6u && pos < DISPLAY_CELLS) {
        out[pos++] = ' ';
        ++label_len;
    }
    if (pos < DISPLAY_CELLS) out[pos++] = ' ';

    if (valid != 0u) {
        format_temp(temp, value);
        for (uint8_t i = 0u; temp[i] != '\0' && pos < DISPLAY_CELLS; ++i)
            out[pos++] = temp[i];
    } else if (pos < DISPLAY_CELLS) {
        out[pos++] = '-';
    }
    while (pos < DISPLAY_CELLS) out[pos++] = ' ';
    out[DISPLAY_CELLS] = '\0';
}

/* Resolve the active decimal QID against the complete RokiCineMon mode map.
 * Unknown IDs remain explicit (QID n); never infer a format from a nearby code. */
static void format_quality(char out[DISPLAY_CELLS + 1u], uint16_t qid) {
    uint16_t lo = 0u;
    uint16_t hi = (uint16_t)(sizeof(QUALITY_MAP) / sizeof(QUALITY_MAP[0]));
    uint16_t i;
    for (i = 0u; i < DISPLAY_CELLS + 1u; ++i) out[i] = '\0';
    while (lo < hi) {
        uint16_t mid = (uint16_t)(lo + (uint16_t)((hi - lo) / 2u));
        if (QUALITY_MAP[mid].qid < qid) lo = (uint16_t)(mid + 1u);
        else hi = mid;
    }
    if (lo < (uint16_t)(sizeof(QUALITY_MAP) / sizeof(QUALITY_MAP[0])) &&
        QUALITY_MAP[lo].qid == qid) {
        for (i = 0u; i < DISPLAY_CELLS && QUALITY_MAP[lo].label[i] != '\0'; ++i)
            out[i] = QUALITY_MAP[lo].label[i];
        return;
    }
    {
        uint8_t pos = 0u;
        out[pos++] = 'Q'; out[pos++] = 'I'; out[pos++] = 'D'; out[pos++] = ' ';
        pos = append_uint(out, pos, qid);
        out[pos] = '\0';
    }
}

static volatile uint8_t g_look_candidate;
static volatile uint8_t g_look_candidate_count;

/* The SDK's own synchro example obtains the live values through the host
 * get_clip_info() service. Do that explicitly instead of assuming the
 * callback's info argument is populated in every callback context. */
static void refresh_clip_info(const s5p_clip_info_t *callback_info) {
    s5p_clip_info_t current;
    if (g_api != 0 && g_api->get_clip_info != 0) {
        g_api->get_clip_info(&current);
        callback_info = &current;
    }
    if (callback_info == 0) return;
    g_width = callback_info->width;
    g_qid = callback_info->qid;
    g_height = callback_info->height;
    g_fps_num = callback_info->fps_num;
    g_fps_den = callback_info->fps_den;
    /* Use the single clip-info snapshot supplied to this callback for LOOK.
     * Do not issue a second get_clip_info() read here: separate reads can
     * disagree while the host rebuilds the live-view LUT state. */
    {
        uint8_t sample = ((callback_info->reserved & S5P_CLIP_FLAG_LOOK_ACTIVE) != 0u) ? 1u : 0u;
        if (sample == g_look_candidate) {
            if (g_look_candidate_count < 3u) ++g_look_candidate_count;
        } else {
            g_look_candidate = sample;
            g_look_candidate_count = 1u;
        }
        if (g_look_candidate_count >= 3u) g_look_active = sample;
    }
    /* Recording state is latched by the REC lifecycle hooks, not polled here.
     * get_clip_info() may briefly report stale/inconsistent values during REC. */
    g_info_valid = (callback_info->qid != 0u ||
                    (callback_info->width != 0u && callback_info->height != 0u &&
                     callback_info->fps_num != 0u && callback_info->fps_den != 0u)) ? 1u : 0u;
}

/* Kept as a small wrapper to make the lifecycle callbacks explicit. */
static void cache_clip_info(const s5p_clip_info_t *info) {
    refresh_clip_info(info);
}

static void info_on_standby_tick(const s5p_clip_info_t *info) {
    cache_clip_info(info);
    refresh_health();
}

static void info_on_rec_frame(uint32_t frame_idx) {
    (void)frame_idx;
    /* Once the first REC frame arrives, keep the overlay hidden until STOP. */
    g_is_recording = 1u;
    refresh_health();
}

static void info_on_rec_stop(const s5p_clip_info_t *info) {
    cache_clip_info(info);
    /* Do not let clip-info polling control this flag; STOP is authoritative. */
    g_is_recording = 0u;
}

static void info_on_osd_paint(const s5p_osd_t *osd, const s5p_clip_info_t *info) {
    char aria_line[DISPLAY_CELLS + 1u];
    char mode_line[DISPLAY_CELLS + 1u];
    char qid_line[DISPLAY_CELLS + 1u];
    char cmos_line[DISPLAY_CELLS + 1u];
    char body1_line[DISPLAY_CELLS + 1u];
    char body2_line[DISPLAY_CELLS + 1u];
    char look_line[DISPLAY_CELLS + 1u];
    uint16_t x;
    uint16_t y;
    uint8_t page;
    uint16_t width_px = DISPLAY_CELLS * CELL_W;
    uint16_t line_step = (uint16_t)(FONT_H * FONT_SCALE + 2u);

    if (osd == 0 || osd->fb == 0 || !osd->live_view_clean ||
        osd->w == 0u || osd->h == 0u || osd->pitch < osd->w) return;

    page = page_for_osd(osd);
    if ((osd->reserved & S5P_OSD_EVF) != 0u) {
        x = (g_evf_x < 0) ? (uint16_t)((VIEWPORT_W - width_px) / 2u) : (uint16_t)g_evf_x;
        y = g_evf_y;
    } else {
        x = (g_lcd_x < 0) ? (uint16_t)((VIEWPORT_W - width_px) / 2u) : (uint16_t)g_lcd_x;
        y = g_lcd_y;
    }
    move_surface_layout(osd, x, y, line_step, page);
    refresh_clip_info(info);

    /* Hide all five rows while REC is active. They are redrawn after STOP. */
    if (g_is_recording != 0u) {
        char blank[DISPLAY_CELLS + 1u];
        for (uint8_t i = 0u; i < DISPLAY_CELLS; ++i) blank[i] = ' ';
        blank[DISPLAY_CELLS] = '\0';
        for (uint8_t row = 0u; row < ROWS; ++row)
            draw_fixed_text(osd, x, (uint16_t)(y + row * line_step), blank, DISPLAY_CELLS, row, page);
        return;
    }

    /* Health values are refreshed by on_standby_tick (and REC frames), not
     * from OSD paint.  The host can paint LCD/EVF ping-pong surfaces in
     * separate callbacks; sampling here could let the two LCD surfaces draw
     * different temperature values during the same display cycle. */

    // First row: show ARIA when CineLook slot 0 is enabled for My Photo Style 1.
    for (uint8_t i = 0u; i < DISPLAY_CELLS + 1u; ++i) aria_line[i] = '\0';
    if (aria_look_active() != 0u) {
        static const char aria_text[] = "CINE: ARRI LOGC3 (ARIA)";
        for (uint8_t i = 0u; i < sizeof(aria_text) - 1u; ++i) aria_line[i] = aria_text[i];
    }
    draw_fixed_text(osd, x, y, aria_line, DISPLAY_CELLS, 0u, page);

    /* Second row: selected recording format. */
    for (uint8_t i = 0u; i < DISPLAY_CELLS + 1u; ++i) mode_line[i] = '\0';
    mode_line[0] = 'R'; mode_line[1] = 'E'; mode_line[2] = 'C';
    mode_line[3] = ':'; mode_line[4] = ' ';
    if (g_info_valid != 0u && g_qid != 0u) {
        char quality[DISPLAY_CELLS + 1u];
        format_quality(quality, g_qid);
        for (uint8_t i = 0u, pos = 5u; pos < DISPLAY_CELLS && quality[i] != '\0'; ++i)
            mode_line[pos++] = quality[i];
    } else {
        char fallback[DISPLAY_CELLS + 1u];
        format_info(fallback, g_width, g_height, g_fps_num, g_fps_den);
        for (uint8_t i = 0u, pos = 5u; pos < DISPLAY_CELLS && fallback[i] != '\0'; ++i)
            mode_line[pos++] = fallback[i];
    }
    /* Keep REC text left-aligned at the same X as all other rows.
       Do not center it: changing format-name length must not move its position. */
    draw_fixed_text(osd, x, (uint16_t)(y + line_step), mode_line, DISPLAY_CELLS, 1u, page);

    format_qid_line(qid_line);
    draw_fixed_text(osd, x, (uint16_t)(y + 2u * line_step), qid_line, DISPLAY_CELLS, 2u, page);

    format_temp_line(cmos_line, "CMOS:", g_cmos_temp_c10, g_health_valid);
    draw_fixed_text(osd, x, (uint16_t)(y + 3u * line_step), cmos_line, DISPLAY_CELLS, 3u, page);
    format_temp_line(body1_line, "BODY1:", g_body1_temp_c10, g_health_valid);
    draw_fixed_text(osd, x, (uint16_t)(y + 4u * line_step), body1_line, DISPLAY_CELLS, 4u, page);
    format_temp_line(body2_line, "BODY2:", g_body2_temp_c10, g_health_valid);
    draw_fixed_text(osd, x, (uint16_t)(y + 5u * line_step), body2_line, DISPLAY_CELLS, 5u, page);

    /* Last row: selected custom LOOK slot, when one is selected. */
    format_look_line(look_line);
    draw_fixed_text(osd, x, (uint16_t)(y + 6u * line_step), look_line, DISPLAY_CELLS, 6u, page);
}

int s5p_plugin_init(const s5p_host_api_t *api, s5p_hooks_t *out_hooks) {
    int32_t value;
    if (api == 0 || out_hooks == 0 || api->abi_ver != S5P_ABI_VER ||
        api->api_minor < S5P_API_MINOR_V11) return S5P_ERR_BAD_ABI;

    g_api = api;
    g_lcd_x = g_evf_x = DEFAULT_X;
    g_lcd_y = DEFAULT_Y;
    g_evf_y = DEFAULT_EVF_Y;
    for (uint8_t p = 0u; p < OSD_PAGES; ++p) {
        g_prev_x[p] = g_prev_y[p] = 0u;
        for (uint8_t r = 0u; r < ROWS; ++r)
            for (uint8_t c = 0u; c < DISPLAY_CELLS; ++c)
                for (uint8_t yy = 0u; yy < FONT_H; ++yy)
                    g_prev_glyph[p][r][c][yy] = 0u;
    }
    g_width = g_height = g_qid = 0u;
    g_fps_num = g_fps_den = 0u;
    g_info_valid = 0u;
    g_look_active = 0u;
    g_look_candidate = 0u;
    g_look_candidate_count = 0u;
    g_is_recording = 0u;
    g_cmos_temp_c10 = 0;
    g_body1_temp_c10 = 0;
    g_body2_temp_c10 = 0;
    g_health_valid = 0u;
    g_health_lock = 0u;
    g_health_ticks = 0u;

    if (api->cfg_read_int != 0) {
        /* Legacy x/y remain the shared fallback; display-specific keys override them. */
        if (api->cfg_read_int("INFO.TXT", "x", &value) == 0 && value >= -1 && value <= 450)
            g_lcd_x = g_evf_x = (int16_t)value;
        if (api->cfg_read_int("INFO.TXT", "y", &value) == 0 && value >= 0 && value <= 350)
            g_lcd_y = g_evf_y = (uint16_t)value;
        if (api->cfg_read_int("INFO.TXT", "lcd_x", &value) == 0 && value >= -1 && value <= 450)
            g_lcd_x = (int16_t)value;
        if (api->cfg_read_int("INFO.TXT", "lcd_y", &value) == 0 && value >= 0 && value <= 350)
            g_lcd_y = (uint16_t)value;
        if (api->cfg_read_int("INFO.TXT", "evf_x", &value) == 0 && value >= -1 && value <= 450)
            g_evf_x = (int16_t)value;
        if (api->cfg_read_int("INFO.TXT", "evf_y", &value) == 0 && value >= 0 && value <= 350)
            g_evf_y = (uint16_t)value;
    }

    out_hooks->on_standby_tick = info_on_standby_tick;
    out_hooks->on_rec_stop = info_on_rec_stop;
    out_hooks->on_rec_frame = info_on_rec_frame;
    out_hooks->on_osd_paint = info_on_osd_paint;
    return S5P_OK;
}