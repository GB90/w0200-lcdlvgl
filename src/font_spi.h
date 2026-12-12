#ifndef FONT_SPI_H
#define FONT_SPI_H
#include "lvgl.h"

#define FONT16_ADDR 0x00F00000u
#define FONT24_ADDR 0x00F80000u

extern lv_font_t font_cn16, font_cn24;
extern uint32_t g_font_reads, g_font_hits;
int font_spi_init(void);        /* 读头和编码表, 返回 0 成功 */
#endif
