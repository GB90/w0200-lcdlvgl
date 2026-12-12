# LcdLvgl: AT32F403A + ST7789 上的 LVGL 移植

硬件同 LcdScreen (AT32F403ACCT7, ST7789 320x240 8080 并口, 16 MB SPI Flash)。

计划:
1. LVGL 局部刷新缓冲 (320x20, RGB565), flush 回调用 lcd_window / lcd_px
2. 中文字体 (文泉驿) 转 LVGL 二进制字体放 SPI Flash
3. 输入: 编码器/按键, 串口作数据来源
4. 测量刷新速度、Flash/RAM 占用

硬件层 (时钟、LCD、SPI Flash) 先从 ../LcdScreen/firmware 的 hw.c/hw.h 复制, 之后各自演进。

## 构建与运行

```
git clone --depth 1 --branch release/v8.3 https://github.com/lvgl/lvgl.git lvgl
python tools/gen_conf.py                       # 生成 src/lv_conf.h
python tools/gen_font.py <ttf> 16 font16.bin   # 字库映像
python tools/gen_font.py <ttf> 24 font24.bin --l1
python build.py && flash.bat
python tools/loadfont.py 0xF00000 font16.bin   # 经 J-Link 写入 SPI Flash (固件里的信箱)
python tools/loadfont.py 0xF80000 font24.bin --go
```

SPI Flash 布局: 0xF00000 16 号字库, 0xF80000 24 号字库 (与 LcdScreen 的资源区 0xC00000~ 重叠区之外, 其资源不超过 0xF00000 时共存)。

## 验证结果 (AT32F403A 120 MHz, LVGL 8.3, 20 行局部缓冲)

见 docs/verify.md
