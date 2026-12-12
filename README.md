# LcdLvgl: AT32F403A + ST7789 上的 LVGL 移植

硬件同 LcdScreen (AT32F403ACCT7, ST7789 320x240 8080 并口, 16 MB SPI Flash)。

计划:
1. LVGL 局部刷新缓冲 (320x20, RGB565), flush 回调用 lcd_window / lcd_px
2. 中文字体 (文泉驿) 转 LVGL 二进制字体放 SPI Flash
3. 输入: 编码器/按键, 串口作数据来源
4. 测量刷新速度、Flash/RAM 占用

硬件层 (时钟、LCD、SPI Flash) 先从 ../LcdScreen/firmware 的 hw.c/hw.h 复制, 之后各自演进。
