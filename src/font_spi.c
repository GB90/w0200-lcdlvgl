/* 从 SPI Flash 读字形的 LVGL 字体 (映像格式见 tools/gen_font.py), 带一个直接映射的字形缓存 */
#include "font_spi.h"
#include "hw.h"
#include <string.h>

#define CACHE_N 48
#define GLYPH_MAX 80                 /* 24 号汉字 72 字节 */

typedef struct {
    uint32_t base;
    uint16_t n, ab, cb;
    uint8_t  size, asc_n, ascent;
    uint16_t *codes;
    uint32_t bits_off;
    uint16_t tag[CACHE_N];
    uint8_t  data[CACHE_N][GLYPH_MAX];
} sf_t;

static uint16_t codes16[8000], codes24[8000];
static sf_t sf16, sf24;
uint32_t g_font_reads, g_font_hits;
lv_font_t font_cn16, font_cn24;

static int find(const sf_t *f, uint32_t code)
{
    int lo = 0, hi = f->n - 1;

    while (lo <= hi) {
        int m = (lo + hi) >> 1;

        if (f->codes[m] == code) return m;
        if (f->codes[m] < code) lo = m + 1; else hi = m - 1;
    }
    return -1;
}

static bool get_dsc(const lv_font_t *font, lv_font_glyph_dsc_t *d, uint32_t letter, uint32_t next)
{
    const sf_t *f = font->dsc;
    int i;

    (void)next;
    if (letter == 0x20 || (i = find(f, letter)) < 0) {
        if (letter != 0x20 && (i = find(f, 0x3F)) < 0) return false;     /* 缺字显示 ? */
        if (letter == 0x20) i = 0;
    }
    d->adv_w = f->codes[i] < 0x80 ? f->size / 2 : f->size;
    d->box_w = d->adv_w;
    d->box_h = f->size;
    d->ofs_x = 0;
    d->ofs_y = -(int)(f->size - f->ascent);          /* 底边相对基线, 基线 = 顶 + ascent */
    d->bpp = 1;
    d->is_placeholder = 0;
    d->resolved_font = font;
    return true;
}

static const uint8_t *get_bmp(const lv_font_t *font, uint32_t letter)
{
    sf_t *f = (sf_t *)font->dsc;
    int i = find(f, letter);
    uint32_t off, len, slot;

    if (i < 0) i = find(f, 0x3F);
    if (i < 0) return NULL;
    if (f->codes[i] < 0x80) {
        off = (uint32_t)i * f->ab; len = f->ab;
    } else {
        off = (uint32_t)f->asc_n * f->ab + (uint32_t)(i - f->asc_n) * f->cb; len = f->cb;
    }
    slot = f->codes[i] % CACHE_N;
    g_font_reads++;
    if (f->tag[slot] == f->codes[i]) {
        g_font_hits++;
        return f->data[slot];
    }
    flash_read(f->base + f->bits_off + off, f->data[slot], len);
    f->tag[slot] = f->codes[i];
    return f->data[slot];
}

static int load(sf_t *f, lv_font_t *lf, uint32_t base, uint16_t *buf, int cap)
{
    uint8_t h[16];

    flash_read(base, h, 16);
    if (memcmp(h, "SFNT", 4) != 0) return -1;
    f->base = base;
    f->n = h[4] | (h[5] << 8);
    f->size = h[6]; f->asc_n = h[7];
    f->ab = h[8] | (h[9] << 8); f->cb = h[10] | (h[11] << 8);
    f->ascent = h[12];
    if (f->n > cap || f->cb > GLYPH_MAX) return -2;
    f->codes = buf;
    flash_read(base + 16, buf, f->n * 2);
    f->bits_off = 16 + f->n * 2;
    memset(f->tag, 0, sizeof(f->tag));
    lf->get_glyph_dsc = get_dsc;
    lf->get_glyph_bitmap = get_bmp;
    lf->line_height = f->size;
    lf->base_line = f->size - f->ascent;
    lf->subpx = LV_FONT_SUBPX_NONE;
    lf->underline_position = -1;
    lf->underline_thickness = 1;
    lf->dsc = f;
    lf->fallback = NULL;
    return 0;
}

int font_spi_init(void)
{
    int a = load(&sf16, &font_cn16, FONT16_ADDR, codes16, 8000);
    int b = load(&sf24, &font_cn24, FONT24_ADDR, codes24, 8000);

    return a ? a : b;
}
