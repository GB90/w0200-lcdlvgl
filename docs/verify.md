# 可行性验证结果

- 内部 Flash: 137 KB / 256 KB (含 LVGL 核心、arc/bar/btn/checkbox/switch/label/slider/chart/spinner 等控件)
- RAM: 113 KB / 224 KB (LVGL 堆 40 KB, 局部缓冲 12.8 KB, 两个字库编码表 32 KB 等); 测试页实际用堆 6.5 KB
- 整屏重绘 (含中文) 一次 67 ms, 其中写 LCD 约 29 ms (并口 GPIO 软件驱动, 约 2.6 Mpx/s)
- 中文字库在 SPI Flash, 16 号 7445 字 (255 KB), 24 号一级汉字 4437 字 (332 KB), 48 项字形直接映射缓存, 测试页命中率约 67%
- 1bpp 字体, 无抗锯齿
