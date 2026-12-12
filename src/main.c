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

static lv_obj_t *bar1, *bar2, *arc, *lbl_t, *lbl_fps;

static void anim_bar(void *o, int32_t v) { lv_bar_set_value(o, v, LV_ANIM_OFF); }
static void anim_arc(void *o, int32_t v) { lv_arc_set_value(o, v); }

static void build_ui(void)
{
    lv_obj_t *scr = lv_scr_act();
    lv_anim_t a;
    lv_obj_t *l;

    lv_obj_set_style_bg_color(scr, lv_color_hex(0x10243C), 0);

    lbl_t = lv_label_create(scr);
    lv_obj_set_style_text_font(lbl_t, &font_cn24, 0);
    lv_obj_set_style_text_color(lbl_t, lv_color_white(), 0);
    lv_label_set_text(lbl_t, "LVGL 验证：燃气报警");
    lv_obj_align(lbl_t, LV_ALIGN_TOP_MID, 0, 6);

    l = lv_label_create(scr);
    lv_label_set_text(l, "水位");
    lv_obj_set_style_text_color(l, lv_color_hex(0xC0E0FF), 0);
    lv_obj_set_pos(l, 12, 50);
    bar1 = lv_bar_create(scr);
    lv_obj_set_size(bar1, 190, 18);
    lv_obj_set_pos(bar1, 60, 50);

    l = lv_label_create(scr);
    lv_label_set_text(l, "电量");
    lv_obj_set_style_text_color(l, lv_color_hex(0xC0E0FF), 0);
    lv_obj_set_pos(l, 12, 82);
    bar2 = lv_bar_create(scr);
    lv_obj_set_size(bar2, 190, 18);
    lv_obj_set_pos(bar2, 60, 82);
    lv_obj_set_style_bg_color(bar2, lv_color_hex(0xF0A000), LV_PART_INDICATOR);

    arc = lv_arc_create(scr);
    lv_obj_set_size(arc, 70, 70);
    lv_obj_set_pos(arc, 240, 44);
    lv_arc_set_rotation(arc, 270);
    lv_arc_set_bg_angles(arc, 0, 360);
    lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *sw = lv_switch_create(scr);
    lv_obj_set_pos(sw, 12, 120);
    lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_t *cb = lv_checkbox_create(scr);
    lv_checkbox_set_text(cb, "报警输出");
    lv_obj_set_pos(cb, 80, 122);
    lv_obj_set_style_text_color(cb, lv_color_white(), 0);
    lv_obj_t *btn = lv_btn_create(scr);
    lv_obj_set_pos(btn, 210, 116);
    lv_obj_set_size(btn, 100, 36);
    l = lv_label_create(btn);
    lv_label_set_text(l, "确认");
    lv_obj_center(l);

    l = lv_label_create(scr);
    lv_obj_set_style_text_color(l, lv_color_white(), 0);
    lv_label_set_text(l, "中文字库在 SPI Flash，常用字约 7400 个");
    lv_obj_set_pos(l, 12, 170);
    lbl_fps = lv_label_create(scr);
    lv_obj_set_style_text_color(lbl_fps, lv_color_hex(0xFFFF00), 0);
    lv_label_set_text(lbl_fps, "Montserrat ABC 0123456789");
    lv_obj_set_style_text_font(lbl_fps, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(lbl_fps, 12, 200);

    lv_anim_init(&a);
    lv_anim_set_var(&a, bar1); lv_anim_set_exec_cb(&a, anim_bar);
    lv_anim_set_values(&a, 0, 100); lv_anim_set_time(&a, 3000);
    lv_anim_set_playback_time(&a, 3000); lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&a);
    lv_anim_set_var(&a, bar2); lv_anim_set_time(&a, 2000); lv_anim_set_playback_time(&a, 2000);
    lv_anim_start(&a);
    lv_anim_set_var(&a, arc); lv_anim_set_exec_cb(&a, anim_arc);
    lv_anim_set_time(&a, 1500); lv_anim_set_playback_time(&a, 1500);
    lv_anim_start(&a);
}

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
    build_ui();
    g_stage = 3;

    /* 测速 1: 整屏重绘 (含中文) 10 次 */
    lv_refr_now(NULL);
    t = g_ms;
    for (i = 0; i < 10; i++) { lv_obj_invalidate(lv_scr_act()); lv_refr_now(NULL); }
    g_bench_full_ms = (g_ms - t) / 10;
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
