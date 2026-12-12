"""构建 (Keil ARMCC5): python build.py  -> out/lvgl.hex, out/lvgl.map"""
import glob, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
H = os.path.dirname(os.path.abspath(__file__))
CC = r"C:\Keil_v5\ARM\ARMCC\bin"
OUT = os.path.join(H, "out"); os.makedirs(OUT, exist_ok=True)
L = os.path.join(H, "lvgl", "src")
srcs = []
for d in ("core", "draw", "draw/sw", "hal", "misc", "widgets", "extra", "extra/themes/default",
          "extra/layouts/flex", "extra/layouts/grid", "extra/widgets/chart", "extra/widgets/spinner", "extra/widgets/meter", "extra/widgets/led", "extra/widgets/list"):
    srcs += glob.glob(os.path.join(L, d, "*.c"))
srcs += [os.path.join(L, "font", f) for f in ("lv_font.c", "lv_font_fmt_txt.c", "lv_font_montserrat_14.c",
                                               "lv_font_unscii_8.c")]
srcs += glob.glob(os.path.join(H, "src", "*.c")) + glob.glob(os.path.join(H, "port", "*.c"))
inc = ["-I", os.path.join(H, "src"), "-I", os.path.join(H, "port"), "-I", os.path.join(H, "lvgl"),
       "-I", L]
objs = []

def comp(s):
    o = os.path.join(OUT, os.path.relpath(s, H).replace(os.sep, "_") + ".o")
    if os.path.exists(o) and os.path.getmtime(o) > max(os.path.getmtime(s), os.path.getmtime(os.path.join(H, "src", "lv_conf.h"))):
        return o, ""
    r = subprocess.run([CC + r"\armcc.exe", "--c99", "--cpu=Cortex-M4", "--fpu=softvfp", "-O2", "-Ospace", "--split_sections",
                        "-DLV_CONF_INCLUDE_SIMPLE", "--diag_suppress=186,111,1295,177,550,68", "-c", s, "-o", o] + inc,
                       capture_output=True, text=True)
    return o, (r.stdout + r.stderr if r.returncode else "")

fail = False
with ThreadPoolExecutor(8) as ex:
    for o, err in ex.map(comp, srcs):
        objs.append(o)
        if err:
            fail = True
            print(err[:1500])
if fail:
    sys.exit("编译失败")
sct = os.path.join(H, "port", "screen.sct")
r = subprocess.run([CC + r"\armlink.exe", "--cpu=Cortex-M4", "--fpu=softvfp", "--scatter=" + sct, "--entry=__main",
                    "--map", "--list=" + os.path.join(OUT, "lvgl.map"), "--symbols", "--info=totals",
                    "-o", os.path.join(OUT, "lvgl.axf")] + objs, capture_output=True, text=True)
print(r.stdout[-1800:], r.stderr[-1500:])
if r.returncode: sys.exit("链接失败")
subprocess.check_call([CC + r"\fromelf.exe", "--i32", "--output=" + os.path.join(OUT, "lvgl.hex"), os.path.join(OUT, "lvgl.axf")])
subprocess.check_call([CC + r"\fromelf.exe", "--bin", "--output=" + os.path.join(OUT, "lvgl.bin"), os.path.join(OUT, "lvgl.axf")])
print("OK", os.path.getsize(os.path.join(OUT, "lvgl.bin")), "bytes")
