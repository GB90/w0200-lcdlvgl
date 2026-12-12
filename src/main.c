/* LVGL 可行性验证: ST7789 局部刷新 + SPI Flash 中文字体 + 测速 */
#include "lvgl.h"
#include "hw.h"
#include "font_spi.h"

#define BUF_LINES 20
static lv_color_t buf1[LCD_W * BUF_LINES];
static lv_disp_draw_buf_t draw_buf;
static lv_disp_drv_t disp_drv;

/* ---- 可从 J-Link 读取的统计 ---- */
volatile uint32_t g_flush_n, g_flush_px, g_flush_ms;     /* 刷新回调次数 / 像素 / 累计耗时 */
volatile uint32_t g_bench_full_ms, g_bench_cn_ms;        /* 整屏重绘一次的耗时 */
volatile uint32_t g_fps_x10, g_font_err, g_lv_mem_used, g_lv_mem_max, g_stage;

/* ---- Flash 写入信箱: 经 J-Link 把字库写进 SPI Flash ---- */
volatile uint32_t g_ld_addr, g_ld_len, g_ld_go, g_ld_result;
uint8_t g_ld_buf[4096];

static void loader_poll(void)
{
    if (!g_ld_go) return;
    g_ld_result = 0;
    if ((g_ld_addr & 0xFFF) == 0 && flash_erase_sector(g_ld_addr)) g_ld_result = 1;
    else if (flash_write(g_ld_addr, g_ld_buf, g_ld_len)) g_ld_result = 2;
    g_ld_go = 0;
}

static void flush_cb(lv_disp_drv_t *d, const lv_area_t *a, lv_color_t *c)
{
    uint32_t t = g_ms;
    int w = a->x2 - a->x1 + 1, h = a->y2 - a->y1 + 1, n = w * h, i;
    const uint16_t *p = (const uint16_t *)c;

    lcd_window(a->x1, a->y1, w, h);
    lcd_begin_pixels();
    for (i = 0; i < n; i++) lcd_px(p[i]);
    lcd_end();
    g_flush_n++; g_flush_px += n; g_flush_ms += g_ms - t;
    lv_disp_flush_ready(d);
}

#define NPAGES 5
static lv_obj_t *pages[NPAGES];
static lv_obj_t *meter, *chart, *roller, *slider1, *lbl_sl, *led[3];
static lv_meter_indicator_t *needle;
static lv_chart_series_t *ser1, *ser2;
static uint32_t rnd_s = 12345;

static int rnd(int n) { rnd_s = rnd_s * 1103515245u + 12345u; return (int)((rnd_s >> 16) % (uint32_t)n); }

static lv_obj_t *page_new(int idx, const char *title)
{
    lv_obj_t *p = lv_obj_create(NULL), *l;

    lv_obj_set_style_bg_color(p, lv_color_hex(0x10243C), 0);
    lv_obj_set_style_pad_all(p, 0, 0);
    lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
    l = lv_label_create(p);
    lv_obj_set_style_text_font(l, &font_cn24, 0);
    lv_obj_set_style_text_color(l, lv_color_white(), 0);
    lv_label_set_text(l, title);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 6);
    l = lv_label_create(p);
    lv_obj_set_style_text_color(l, lv_color_hex(0x80A0C0), 0);
    lv_label_set_text_fmt(l, "%d/%d", idx + 1, NPAGES);
    lv_obj_align(l, LV_ALIGN_BOTTOM_RIGHT, -8, -4);
    pages[idx] = p;
    return p;
}

static lv_obj_t *txt(lv_obj_t *p, const char *t, int x, int y, uint32_t c)
{
    lv_obj_t *l = lv_label_create(p);

    lv_label_set_text(l, t);
    lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
    lv_obj_set_pos(l, x, y);
    return l;
}

static void anim_bar(void *o, int32_t v) { lv_bar_set_value(o, v, LV_ANIM_OFF); }
static void anim_arc(void *o, int32_t v) { lv_arc_set_value(o, v); }
static void anim_meter(void *o, int32_t v) { lv_meter_set_indicator_value(o, needle, v); }
static void anim_slider(void *o, int32_t v) { lv_slider_set_value(o, v, LV_ANIM_OFF); lv_label_set_text_fmt(lbl_sl, "%d ms", 100 + v * 10); }

static void anim_go(void *var, lv_anim_exec_xcb_t cb, int a, int b, int t)
{
    lv_anim_t an;

    lv_anim_init(&an);
    lv_anim_set_var(&an, var); lv_anim_set_exec_cb(&an, cb);
    lv_anim_set_values(&an, a, b); lv_anim_set_time(&an, t); lv_anim_set_playback_time(&an, t);
    lv_anim_set_repeat_count(&an, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&an);
}

static void page_overview(void)
{
    lv_obj_t *p = page_new(0, "远程测控 · 总览"), *bar, *arc, *l;

    txt(p, "水位", 12, 54, 0xC0E0FF);
    bar = lv_bar_create(p); lv_obj_set_size(bar, 190, 18); lv_obj_set_pos(bar, 60, 54);
    anim_go(bar, anim_bar, 0, 100, 3000);
    txt(p, "电量", 12, 86, 0xC0E0FF);
    bar = lv_bar_create(p); lv_obj_set_size(bar, 190, 18); lv_obj_set_pos(bar, 60, 86);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0xF0A000), LV_PART_INDICATOR);
    anim_go(bar, anim_bar, 0, 100, 2000);

    arc = lv_arc_create(p); lv_obj_set_size(arc, 70, 70); lv_obj_set_pos(arc, 240, 44);
    lv_arc_set_rotation(arc, 270); lv_arc_set_bg_angles(arc, 0, 360);
    lv_obj_remove_style(arc, NULL, LV_PART_KNOB); lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    anim_go(arc, anim_arc, 0, 100, 1500);

    l = lv_switch_create(p); lv_obj_set_pos(l, 12, 128); lv_obj_add_state(l, LV_STATE_CHECKED);
    l = lv_checkbox_create(p); lv_checkbox_set_text(l, "远程输出");
    lv_obj_set_pos(l, 80, 130); lv_obj_set_style_text_color(l, lv_color_white(), 0);
    l = lv_btn_create(p); lv_obj_set_pos(l, 210, 124); lv_obj_set_size(l, 100, 36);
    l = lv_label_create(l); lv_label_set_text(l, "确认"); lv_obj_center(l);

    txt(p, "站点：远程测控终端 01", 12, 176, 0xFFFFFF);
    l = txt(p, "Montserrat ABC 0123456789", 12, 204, 0xFFFF00);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
}

static void page_chart(void)
{
    lv_obj_t *p = page_new(1, "实时曲线"), *l;
    int i;

    chart = lv_chart_create(p);
    lv_obj_set_size(chart, 296, 150); lv_obj_set_pos(chart, 12, 44);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(chart, 40);
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, 100);
    lv_chart_set_div_line_count(chart, 5, 7);
    lv_obj_set_style_size(chart, 0, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(chart, lv_color_hex(0x0A1828), 0);
    lv_obj_set_style_text_color(chart, lv_color_white(), 0);
    ser1 = lv_chart_add_series(chart, lv_color_hex(0x40E060), LV_CHART_AXIS_PRIMARY_Y);
    ser2 = lv_chart_add_series(chart, lv_color_hex(0xFF9020), LV_CHART_AXIS_PRIMARY_Y);
    for (i = 0; i < 40; i++) { lv_chart_set_next_value(chart, ser1, 50); lv_chart_set_next_value(chart, ser2, 30); }
    l = txt(p, "● 压力", 20, 202, 0x40E060); (void)l;
    txt(p, "● 流量", 100, 202, 0xFF9020);
}

static void page_meter(void)
{
    lv_obj_t *p = page_new(2, "仪表盘");
    lv_meter_scale_t *sc;
    lv_meter_indicator_t *ind;
    static const char *names[3] = { "通信", "运行", "报警" };
    static const uint32_t cols[3] = { 0x00FF40, 0x40A0FF, 0xFF3030 };
    int i;

    meter = lv_meter_create(p);
    lv_obj_set_size(meter, 176, 176); lv_obj_set_pos(meter, 8, 40);
    sc = lv_meter_add_scale(meter);
    lv_meter_set_scale_ticks(meter, sc, 31, 2, 8, lv_palette_main(LV_PALETTE_GREY));
    lv_meter_set_scale_major_ticks(meter, sc, 5, 3, 12, lv_color_black(), 8);
    lv_meter_set_scale_range(meter, sc, 0, 100, 270, 135);
    ind = lv_meter_add_arc(meter, sc, 3, lv_palette_main(LV_PALETTE_GREEN), 0);
    lv_meter_set_indicator_start_value(meter, ind, 0); lv_meter_set_indicator_end_value(meter, ind, 70);
    ind = lv_meter_add_arc(meter, sc, 3, lv_palette_main(LV_PALETTE_RED), 0);
    lv_meter_set_indicator_start_value(meter, ind, 80); lv_meter_set_indicator_end_value(meter, ind, 100);
    needle = lv_meter_add_needle_line(meter, sc, 4, lv_palette_main(LV_PALETTE_BLUE), -8);
    anim_go(meter, anim_meter, 0, 100, 2500);

    for (i = 0; i < 3; i++) {
        led[i] = lv_led_create(p);
        lv_obj_set_size(led[i], 20, 20); lv_obj_set_pos(led[i], 214, 70 + i * 44);
        lv_led_set_color(led[i], lv_color_hex(cols[i]));
        lv_led_on(led[i]);
        txt(p, names[i], 250, 70 + i * 44, 0xFFFFFF);
    }
    lv_led_off(led[2]);
}

static void page_device(void)
{
    lv_obj_t *p = page_new(3, "设备控制"), *list, *l;
    static const char *devs[6] = { "1号水泵  运行", "2号水泵  待机", "风机  运行", "阀门A  开", "阀门B  关", "加热器  故障" };
    int i;

    list = lv_list_create(p);
    lv_obj_set_size(list, 170, 170); lv_obj_set_pos(list, 8, 40);
    lv_list_add_text(list, "设备列表");
    for (i = 0; i < 6; i++) lv_list_add_btn(list, NULL, devs[i]);

    txt(p, "模式", 196, 44, 0xC0E0FF);
    roller = lv_roller_create(p);
    lv_roller_set_options(roller, "自动\n手动\n停止\n检修", LV_ROLLER_MODE_NORMAL);
    lv_roller_set_visible_row_count(roller, 3);
    lv_obj_set_pos(roller, 196, 66); lv_obj_set_width(roller, 110);

    txt(p, "周期", 196, 148, 0xC0E0FF);
    lbl_sl = txt(p, "100 ms", 244, 148, 0xFFFF00);
    slider1 = lv_slider_create(p);
    lv_obj_set_size(slider1, 110, 10); lv_obj_set_pos(slider1, 196, 184);
    anim_go(slider1, anim_slider, 0, 100, 2000);
    l = txt(p, "点按操作需要按键或编码器", 8, 208, 0x80A0C0); (void)l;
}

static void page_setup(void)
{
    lv_obj_t *p = page_new(4, "参数设置"), *t, *ta, *dd, *sw;
    static const char *rows[4][3] = { { "参数", "值", "单位" }, { "上限", "85.0", "kPa" },
                                      { "下限", "10.0", "kPa" }, { "回差", "2.5", "kPa" } };
    int r, c;

    t = lv_table_create(p);
    lv_table_set_col_cnt(t, 3); lv_table_set_row_cnt(t, 4);
    lv_table_set_col_width(t, 0, 70); lv_table_set_col_width(t, 1, 80); lv_table_set_col_width(t, 2, 60);
    for (r = 0; r < 4; r++) for (c = 0; c < 3; c++) lv_table_set_cell_value(t, r, c, rows[r][c]);
    lv_obj_set_pos(t, 8, 44);

    txt(p, "地址", 12, 176, 0xC0E0FF);
    ta = lv_textarea_create(p);
    lv_textarea_set_one_line(ta, true); lv_textarea_set_text(ta, "192.168.1.100");
    lv_obj_set_size(ta, 150, 34); lv_obj_set_pos(ta, 56, 168);
    lv_obj_add_state(ta, LV_STATE_FOCUSED);

    txt(p, "协议", 230, 44, 0xC0E0FF);
    dd = lv_dropdown_create(p);
    lv_dropdown_set_options(dd, "TCP\nUDP\nRS485");
    lv_dropdown_set_selected(dd, 2);
    lv_obj_set_size(dd, 90, 34); lv_obj_set_pos(dd, 220, 68);

    txt(p, "自动上传", 230, 120, 0xC0E0FF);
    sw = lv_switch_create(p); lv_obj_set_pos(sw, 232, 144); lv_obj_add_state(sw, LV_STATE_CHECKED);
}

static void rot_cb(lv_timer_t *t)
{
    static int idx;

    (void)t;
    idx = (idx + 1) % NPAGES;
    lv_scr_load_anim(pages[idx], LV_SCR_LOAD_ANIM_MOVE_LEFT, 400, 0, false);
}

static void data_cb(lv_timer_t *t)          /* 每 300 ms: 曲线加点, LED 闪, 滚轮转 */
{
    static int v1 = 50, v2 = 30, n;

    (void)t;
    v1 += rnd(15) - 7; v2 += rnd(15) - 7;
    v1 = v1 < 5 ? 5 : (v1 > 95 ? 95 : v1); v2 = v2 < 5 ? 5 : (v2 > 95 ? 95 : v2);
    lv_chart_set_next_value(chart, ser1, v1);
    lv_chart_set_next_value(chart, ser2, v2);
    n++;
    if (n & 1) lv_led_toggle(led[0]);
    if (n % 7 == 0) lv_led_toggle(led[2]);
    if (n % 10 == 0) lv_roller_set_selected(roller, (n / 10) & 3, LV_ANIM_ON);
}

volatile uint32_t g_bench_pg[NPAGES];

void USART3_IRQHandler(void) { }

int main(void)
{
    uint32_t t, i, frames = 0, t0;
    lv_mem_monitor_t mon;

    hw_init();
    lcd_init();
    hw_backlight(100);
    g_stage = 1;
    g_font_err = font_spi_init();       /* 字库没写入时返回非 0, 此时等待 J-Link 写入 */
    while (g_font_err) {
        loader_poll();
        if (g_ld_go == 0 && g_stage == 2) g_font_err = font_spi_init();
    }

    lv_init();
    lv_disp_draw_buf_init(&draw_buf, buf1, NULL, LCD_W * BUF_LINES);
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = LCD_W; disp_drv.ver_res = LCD_H;
    disp_drv.flush_cb = flush_cb; disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);
    page_overview(); page_chart(); page_meter(); page_device(); page_setup();
    lv_scr_load(pages[0]);
    g_stage = 3;

    /* 测速 1: 整屏重绘 (含中文) 10 次 */
    lv_refr_now(NULL);
    t = g_ms;
    for (i = 0; i < 10; i++) { lv_obj_invalidate(lv_scr_act()); lv_refr_now(NULL); }
    g_bench_full_ms = (g_ms - t) / 10;
    for (i = 0; i < NPAGES; i++) {          /* 逐页测整屏重绘耗时 */
        uint32_t k;

        lv_scr_load(pages[i]); lv_refr_now(NULL);
        t = g_ms;
        for (k = 0; k < 5; k++) { lv_obj_invalidate(lv_scr_act()); lv_refr_now(NULL); }
        g_bench_pg[i] = (g_ms - t) / 5;
    }
    lv_scr_load(pages[0]); lv_refr_now(NULL);
    lv_timer_create(rot_cb, 5000, NULL);
    lv_timer_create(data_cb, 300, NULL);
    lv_mem_monitor(&mon);
    g_lv_mem_used = mon.total_size - mon.free_size; g_lv_mem_max = mon.total_size - mon.free_biggest_size;
    g_stage = 4;

    t0 = g_ms;
    for (;;) {
        loader_poll();
        lv_timer_handler();
        if (g_ms - t0 >= 5000) {            /* 动画状态下每 5 秒统计一次刷新次数 */
            g_fps_x10 = g_flush_n * 10000 / (g_ms - t0) ; (void)frames;
            g_flush_n = 0; t0 = g_ms;
        }
    }
}
