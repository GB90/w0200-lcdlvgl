"""由 lvgl/lv_conf_template.h 生成 src/lv_conf.h: 启用模板, 再覆盖本工程需要的项。"""
import os, re
H = os.path.dirname(os.path.abspath(__file__))
t = open(os.path.join(H, "..", "lvgl", "lv_conf_template.h"), encoding="utf-8").read()
t = t.replace("#if 0 /*Set it to \"1\" to enable content*/", "#if 1")
OVR = {
    "LV_COLOR_DEPTH": "16", "LV_COLOR_16_SWAP": "0",
    "LV_MEM_CUSTOM": "0", "LV_MEM_SIZE": "(40U * 1024U)",
    "LV_DISP_DEF_REFR_PERIOD": "20", "LV_INDEV_DEF_READ_PERIOD": "30",
    "LV_TICK_CUSTOM": "1",
    "LV_USE_LOG": "0", "LV_USE_ASSERT_NULL": "0", "LV_USE_ASSERT_MALLOC": "0",
    "LV_USE_PERF_MONITOR": "0", "LV_USE_MEM_MONITOR": "0",
    "LV_FONT_MONTSERRAT_14": "1", "LV_FONT_MONTSERRAT_16": "0", "LV_FONT_MONTSERRAT_12": "0",
    "LV_FONT_DEFAULT": "&font_cn16",
}
for w in ("ARC", "BAR", "BTN", "BTNMATRIX", "CANVAS", "CHECKBOX", "DROPDOWN", "IMG", "LABEL", "LINE",
          "ROLLER", "SLIDER", "SWITCH", "TEXTAREA", "TABLE"):
    OVR["LV_USE_" + w] = "1"
for k in ("CALENDAR", "CHART", "COLORWHEEL", "IMGBTN", "KEYBOARD", "LED", "LIST", "MENU", "METER", "MSGBOX",
          "SPAN", "SPINBOX", "SPINNER", "TABVIEW", "TILEVIEW", "WIN", "ANIMIMG"):
    OVR["LV_USE_" + k] = "0"
OVR["LV_USE_SPINNER"] = "1"
OVR["LV_USE_CHART"] = "1"
for k in ("METER", "LED", "LIST"):
    OVR["LV_USE_" + k] = "1"
for k, v in OVR.items():
    t, n = re.subn(r"(#define\s+%s\s+).*" % k, lambda m: m.group(1) + v, t, count=1)
    if n == 0:
        print("缺少配置项", k)
t = t.replace("#define LV_TICK_CUSTOM_SYS_TIME_EXPR (millis())", "#define LV_TICK_CUSTOM_SYS_TIME_EXPR (g_ms)")
t = re.sub(r"(#define LV_TICK_CUSTOM_INCLUDE\s+).*", r'\1"hw.h"', t)
t = t.replace("#define LV_FONT_CUSTOM_DECLARE", "#define LV_FONT_CUSTOM_DECLARE extern lv_font_t font_cn16; extern lv_font_t font_cn24;")
open(os.path.join(H, "..", "src", "lv_conf.h"), "w", encoding="utf-8", newline="\n").write(t)
print("lv_conf.h 已生成")
