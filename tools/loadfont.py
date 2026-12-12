"""经 J-Link 把字库映像写进 SPI Flash (固件里的信箱 g_ld_*), 写完读回校验。
  python loadfont.py <地址> <映像.bin> [--map out\\lvgl.map]"""
import os, re, sys, time, pylink
H = os.path.dirname(os.path.abspath(__file__))
addr, path = int(sys.argv[1], 0), sys.argv[2]
mp = os.path.join(H, "..", "out", "lvgl.map")
text = open(mp, encoding="latin-1").read()
sym = lambda n: int(re.search(r"^\s+%s\s+(0x[0-9a-f]+)\s" % n, text, re.M).group(1), 16)
a_addr, a_len, a_go, a_res, a_buf = sym("g_ld_addr"), sym("g_ld_len"), sym("g_ld_go"), sym("g_ld_result"), sym("g_ld_buf")
j = pylink.JLink(lib=pylink.library.Library(r"C:\Program Files\SEGGER\JLink_V794h\JLink_x64.dll"))
j.open(serial_no=69403959); j.set_tif(pylink.enums.JLinkInterfaces.SWD); j.connect("Cortex-M4", speed=4000)
data = open(path, "rb").read()
t0 = time.time()
for off in range(0, len(data), 4096):
    part = data[off:off + 4096]
    j.memory_write8(a_buf, list(part))
    j.memory_write32(a_len, [len(part)]); j.memory_write32(a_addr, [addr + off]); j.memory_write32(a_go, [1])
    for _ in range(2000):
        if j.memory_read32(a_go, 1)[0] == 0:
            break
        time.sleep(0.002)
    r = j.memory_read32(a_res, 1)[0]
    if r:
        sys.exit("写入失败 偏移 0x%X 代码 %d" % (off, r))
    if off % 65536 == 0:
        print("\r%d / %d KB" % (off >> 10, len(data) >> 10), end="", flush=True)
print("\n写入完成 %.0f 秒" % (time.time() - t0))
if "--go" in sys.argv:
    j.memory_write32(sym("g_stage"), [2])        # 通知固件重新读字库并启动界面
j.close()
