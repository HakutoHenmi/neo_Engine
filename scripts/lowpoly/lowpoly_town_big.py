# lowpoly_town_big.py
# ステージ 2「坂の町」の大物 (5m〜) と地形の部品のローポリのモデル。lowpoly_town.py から読み込まれる。
# 単位は cm の実寸で、y が上、底は y=0、正面は +z。
import math

from lowpoly_core import Shape, circle, model, prism, rot, rounded_rect, set_group, wheel  # noqa: F401
from lowpoly_town_parts import *  # noqa: F401,F403

set_group("town", eps=.6)


# ==== 大物 (5m〜) ===================================================================================
@model()
def house_kawara():
    # 2 階建ての瓦屋根の家 (8.4 x 6.6m)。1 階は板張り、玄関は格子戸、1 階の前後にひさし
    s = Shape()
    W, D, h1, h = 420, 330, 290, 560
    bx(s, (-W - 10, 0, -D - 10), (W + 10, 40, D + 10), "stone")
    # (壁は太らせず、1 階の板張りと 2 階のしっくいに分ける。重ねると遠くでちらつく)
    bx(s, (-W, 40, -D), (W, h1, D), "wood_old", thick=False)
    bx(s, (-W, h1, -D), (W, h, D), "plaster", thick=False)
    for z in (-1, 1):
        plate(s, [(-W - 40, h1 + 60, z * D), (W + 40, h1 + 60, z * D), (W + 40, h1 + 20, z * (D + 80)), (-W - 40, h1 + 20, z * (D + 80))], 8, "kawara")
    gable(s, W, D, h, h + 230, 70, "kawara", "plaster", t=10)
    window(s, ("z", D, 1), -200, 60, 260, 190, bars=3)
    for x in (-230, 0, 230):
        window(s, ("z", D, 1), x, 340, 150, 120, bars=1)
        window(s, ("z", -D, -1), x, 340, 150, 120, bars=1)
    window(s, ("z", -D, -1), 0, 90, 220, 140, bars=2)
    for z in (-160, 160):
        window(s, ("x", W, 1), z, 340, 120, 110)
        window(s, ("x", -W, -1), z, 120, 120, 110)
    bx(s, (140, 40, D), (300, 260, D + 3), "charcoal", thick=False)
    for k in range(9):
        x = 150 + k * 17.5
        bx(s, (x - 2, 50, D + 3), (x + 2, 250, D + 6), "wood_light", thick=False)
    bx(s, (120, 0, D + 10), (320, 30, D + 80), "stone")
    return s


@model()
def house_hiraya():
    # 縁側のある平屋 (10.4 x 7.6m)。寄棟の瓦屋根
    s = Shape()
    W, D, h = 520, 380, 330
    bx(s, (-W - 10, 0, -D - 10), (W + 10, 50, D + 10), "stone")
    bx(s, (-W, 50, -D), (W, 120, D), "wood_old", thick=False)
    bx(s, (-W, 120, -D), (W, h, D), "plaster", thick=False)
    xs = [-W + i * (2 * W) / 6 for i in range(7)]
    for x in xs:
        bx(s, (x - 7, 82, D - 1), (x + 7, h, D + 4), "wood_old")
    for a, b in zip(xs, xs[1:]):
        window(s, ("z", D, 1), (a + b) / 2, 90, b - a - 22, 200, glass="glass", frame="wood_light", bars=1)
    bx(s, (-W, 70, D), (W, 82, D + 90), "wood_light")
    for x in (-W + 10, W - 10):
        bx(s, (x - 6, 0, D + 80), (x + 6, 70, D + 90), "wood_old")
    bx(s, (-70, 0, D + 92), (70, 40, D + 150), "stone")
    for z in (-200, 0, 200):
        window(s, ("x", W, 1), z, 130, 110, 110, bars=1)
        window(s, ("x", -W, -1), z, 130, 110, 110, bars=1)
    for x in (-300, 0, 300):
        window(s, ("z", -D, -1), x, 130, 140, 110, bars=1)
    hip(s, W, D, h, 250, 110, "kawara", t=10)
    return s


@model()
def house_tin():
    # トタン張りの細い 2 階建て (5.6 x 6.8m)。正面が妻、2 階に物干しのベランダ
    s = Shape()
    W, D, h = 280, 340, 600
    bx(s, (-W - 6, 0, -D - 6), (W + 6, 30, D + 6), "concrete")
    bx(s, (-W, 30, -D), (W, h, D), "tin_teal", thick=False)
    for x in range(-W + 15, W, 30):
        for z in (-1, 1):
            bx(s, (x - 3, 30, z * D), (x + 3, h, z * (D + 2)), "tin_teal", thick=False)
    g = Shape()
    gable(g, D, W, h, h + 220, 50, "tin_rust", "tin_teal", t=6)
    merge(s, g, swap=True)
    bx(s, (-W + 40, 30, D), (-W + 160, 240, D + 4), "wood_old", thick=False)
    window(s, ("z", D, 1), 120, 110, 160, 110, bars=1)
    window(s, ("z", D, 1), 0, 340, 180, 150, bars=2)
    bx(s, (-W + 30, 300, D), (W - 30, 312, D + 90), "steel")
    bx(s, (-W + 30, 312, D + 84), (W - 30, 400, D + 90), "steel", thick=False)
    s.tube((-W + 40, 470, D + 60), (W - 40, 470, D + 60), 2, 2, "sky", sides=4)
    for x, c in ((-150, "white"), (-70, "pink"), (10, "yellow"), (90, "white")):
        bx(s, (x, 400, D + 59), (x + 60, 468, D + 61), c, thick=False)
    for z in (-200, 0, 200):
        window(s, ("x", W, 1), z, 340, 100, 100)
        window(s, ("x", -W, -1), z, 110, 100, 100)
    bx(s, (W, 40, 60), (W + 30, 100, 140), "white")
    return s


@model()
def apartment():
    # 木造の 2 階建てアパート (14 x 6.6m)。2 階の外廊下と鉄の外階段
    s = Shape()
    W, D, f = 700, 330, 290
    h = 2 * f + 20
    bx(s, (-W - 6, 0, -D - 6), (W + 6, 30, D + 6), "concrete")
    bx(s, (-W, 30, -D), (W, h, D), "plaster", thick=False)
    bx(s, (-W, f + 20, D), (W, f + 36, D + 120), "concrete_dark")
    bx(s, (-W, f + 36, D + 112), (W, f + 120, D + 120), "tin_teal", thick=False)
    for x in range(-W + 10, W, 200):
        bx(s, (x - 5, 30, D + 108), (x + 5, f + 20, D + 118), "steel")
    for i, x in enumerate((-525, -175, 175, 525)):
        for fl, y in enumerate((30, f + 36)):
            bx(s, (x - 40, y, D), (x + 40, y + 200, D + 3), ("wood_red", "navy")[(i + fl) % 2], thick=False)
            bx(s, (x + 26, y + 90, D + 3), (x + 32, y + 110, D + 6), "gold", thick=False)
            window(s, ("z", D, 1), x + 110, y + 100, 80, 70, bars=1)
            window(s, ("z", -D, -1), x, y + 80, 160, 120, bars=1)
            bx(s, (x - 40, y + 160, -D - 2), (x + 40, y + 170, -D - 60), "steel")
    top = f + 20
    for k in range(1, 16):
        y = top - k * (top - 30) / 15
        z0, z1 = D + 120 - (k - 1) * 30, D + 120 - k * 30
        bx(s, (W, y - 10, z1), (W + 100, y, z0), "steel")
    bx(s, (W, top - 10, D), (W + 100, top + 6, D + 120), "steel")
    gable(s, W, D, h, h + 120, 40, "kawara_light", "plaster", t=8)
    for x in (-500, 0, 500):
        s.tube((x, h + 60, 0), (x, h + 140, 0), 2, 2, "steel", sides=4)
        s.tube((x - 40, h + 130, 0), (x + 40, h + 130, 0), 1.5, 1.5, "steel", sides=4)
    return s


@model()
def danchi():
    # 4 階建ての団地 (30 x 10m)。正面にベランダ、裏に階段室
    s = Shape()
    W, D, f, floors = 1500, 500, 280, 4
    h = floors * f + 40
    bx(s, (-W, 0, -D), (W, h, D), "concrete", thick=False)
    bx(s, (-W - 8, h, -D - 8), (W + 8, h + 30, D + 8), "concrete_dark")
    units = 8
    uw = 2 * W / units
    futon = ("sky", "pink", "white", "yellow", "orange")
    for fl in range(floors):
        y0 = fl * f + 40
        for u in range(units):
            x0, x1 = -W + u * uw + 15, -W + (u + 1) * uw - 15
            bx(s, (x0, y0, D), (x1, y0 + 12, D + 120), "concrete")
            bx(s, (x0, y0 + 12, D + 110), (x1, y0 + 110, D + 120), "concrete_dark")
            bx(s, (x1, y0, D), (x1 + 30, y0 + f, D + 120), "concrete")
            bx(s, (x0 + 20, y0 + 12, D), (x1 - 20, y0 + f - 40, D + 3), "glass", thick=False)
            k = fl * units + u
            if k % 3 == 0:
                s.tube((x0 + 20, y0 + 200, D + 80), (x1 - 20, y0 + 200, D + 80), 2, 2, "steel", sides=4)
            if k % 4 == 1:
                bx(s, (x0 + 60, y0 + 40, D + 120), (x0 + 220, y0 + 112, D + 125), futon[k % len(futon)], thick=False)
        for u in range(units):
            x = -W + (u + .5) * uw
            if u % 2 == 0:
                window(s, ("z", -D, -1), x, y0 + 100, 160, 110, bars=1)
    for u in range(1, units, 2):
        x = -W + u * uw
        bx(s, (x - 90, 0, -D - 160), (x + 90, h + 40, -D), "concrete")
        for fl in range(floors):
            bx(s, (x - 30, fl * f + 160, -D - 163), (x + 30, fl * f + 260, -D - 160), "glass", thick=False)
        bx(s, (x - 50, 0, -D - 163), (x + 50, 220, -D - 160), "charcoal", thick=False)
    for z in (-1, 1):
        bx(s, (-W - 3, h - 120, z * 200 - 80), (-W, h - 40, z * 200 + 80), "concrete_dark", thick=False)
    return s


@model()
def dagashiya():
    # 駄菓子屋 (8.4 x 7.6m)。店先に紅白のひさしと駄菓子の台、2 階が住まい
    s = Shape()
    W, D, f, h = 420, 380, 300, 580
    bx(s, (-W - 6, 0, -D - 6), (W + 6, 20, D + 6), "concrete")
    bx(s, (-W, 20, -D), (W, f + 20, D), "wood_old", thick=False)
    bx(s, (-W, f + 20, -D), (W, h, D), "plaster", thick=False)
    bx(s, (-W + 20, 20, D), (W - 170, f - 10, D + 3), "charcoal", thick=False)
    for k in range(3):
        bx(s, (-W + 40, 20, D - 150 + k * 40), (W - 190, 60 + k * 50, D - 110 + k * 40), "wood")
    colors = ["red", "yellow", "pink", "sky", "green_leaf", "orange", "purple", "white"]
    for k in range(3):
        for i in range(10):
            x = -W + 60 + i * 55
            y = 60 + k * 50
            c = colors[(i * 3 + k * 5) % len(colors)]
            bx(s, (x - 18, y, D - 145 + k * 40), (x + 18, y + 14 + (i % 3) * 5, D - 115 + k * 40), c)
    bx(s, (-W + 40, 20, D + 10), (W - 190, 80, D + 90), "wood")
    for i in range(8):
        x = -W + 70 + i * 60
        bx(s, (x - 22, 80, D + 20), (x + 22, 92 + (i % 2) * 8, D + 80), colors[(i * 5) % len(colors)])
    bx(s, (W - 160, 20, D), (W - 20, f - 10, D + 3), "glass", thick=False)
    for x in (W - 160, W - 90, W - 20):
        bx(s, (x - 3, 20, D), (x + 3, f - 10, D + 6), "wood_light", thick=False)
    n = 10
    for i in range(n):
        x0, x1 = -W - 10 + i * (2 * W + 20) / n, -W - 10 + (i + 1) * (2 * W + 20) / n
        plate(s, [(x0, f + 10, D), (x1, f + 10, D), (x1, f - 40, D + 150), (x0, f - 40, D + 150)], 4, "red" if i % 2 else "white")
    bx(s, (-W + 40, f + 20, D + 2), (W - 40, f + 100, D + 14), "red_dark")
    bx(s, (-W + 50, f + 28, D + 14), (W - 50, f + 92, D + 17), "cream", thick=False)
    for i in range(4):
        x = -240 + i * 160
        bx(s, (x - 34, f + 36, D + 17), (x + 34, f + 84, D + 20), "red", thick=False)
    for x in (-200, 200):
        window(s, ("z", D, 1), x, f + 120, 160, 110, bars=1)
    gable(s, W, D, h, h + 200, 60, "kawara", "wood_old", t=10)
    s.tube((-W - 40, 0, D + 140), (-W - 40, 230, D + 140), 2, 2, "wood", sides=4)
    bx(s, (-W - 38, 150, D + 139), (-W + 40, 225, D + 142), "white", thick=False)
    bx(s, (-W - 38, 150, D + 142), (-W + 40, 166, D + 145), "blue", thick=False)
    bx(s, (-W - 14, 172, D + 142), (-W + 18, 218, D + 145), "red", thick=False)
    bx(s, (40, 40, D + 170), (240, 46, D + 210), "red")
    for x in (50, 230):
        bx(s, (x - 3, 0, D + 172), (x + 3, 40, D + 208), "wood")
    return s


@model()
def sento():
    # 銭湯 (14 x 18m)。正面の入口に妻の屋根とのれん、裏に高い煙突
    s = Shape()
    W, D, h = 700, 900, 600
    bx(s, (-W - 10, 0, -D - 10), (W + 10, 40, D + 10), "stone")
    bx(s, (-W, 40, -D), (W, 160, D), "wood_old", thick=False)
    bx(s, (-W, 160, -D), (W, h, D), "plaster", thick=False)
    gable(s, W, D, h, h + 320, 80, "kawara", "plaster", t=12)
    bx(s, (-200, 40, D), (200, 360, D + 200), "wood_old", thick=False)
    g = Shape()
    gable(g, 100, 220, 360, 520, 40, "kawara", "wood_old", t=8)
    merge(s, g, swap=True, at=(0, 0, D + 100))
    for i in range(3):
        x = -150 + i * 102
        bx(s, (x, 210, D + 203), (x + 96, 330, D + 206), "navy", thick=False)
    bx(s, (-150, 40, D + 200), (150, 210, D + 203), "charcoal", thick=False)
    for z in (-600, -200, 200, 600):
        window(s, ("x", W, 1), z, 380, 180, 140, bars=2)
        window(s, ("x", -W, -1), z, 380, 180, 140, bars=2)
    # 煙突は町のどこからでも見える目印 (高さ 21m)
    prof = [(100, 0), (92, 400), (84, 800), (76, 1200), (70, 1600), (66, 1900), (67, 1980), (66, 2060), (68, 2100)]
    s.lathe(prof, lambda band, i: "red" if band in (5, 7) else ("white" if band == 6 else "concrete_dark"), sides=10, at=(W - 180, -D + 180))
    return s


@model()
def sanmon():
    # お寺の山門 (幅 10m)
    s = Shape()
    W, D = 500, 250
    bx(s, (-W - 40, 0, -D - 40), (W + 40, 30, D + 40), "stone")
    for x in (-450, -150, 150, 450):
        for z in (-180, 180):
            s.lathe([(36, 30), (36, 50), (0, 50)], "stone_dark", sides=8, at=(x, z))
            s.lathe([(26, 50), (24, 520)], "wood_red", sides=8, at=(x, z))
    for z in (-180, 180):
        bx(s, (-W + 20, 440, z - 20), (W - 20, 480, z + 20), "wood_red")
    bx(s, (-W, 480, -D + 40), (W, 540, D - 40), "wood_red")
    for x in range(-450, 451, 150):
        bx(s, (x - 40, 540, -D), (x + 40, 600, D), "wood_old")
    for x0, x1 in ((-450, -150), (150, 450)):
        bx(s, (x0 + 20, 30, -10), (x1 - 20, 440, 10), "wood_old")
        for k in range(8):
            x = x0 + 30 + k * (x1 - x0 - 60) / 7
            bx(s, (x - 3, 30, 10), (x + 3, 440, 14), "wood_red", thick=False)
    bx(s, (-150, 30, -180), (-140, 440, -60), "wood_old")
    bx(s, (140, 30, -180), (150, 440, -60), "wood_old")
    hip(s, W, D, 600, 280, 180, "kawara", t=20)
    return s


@model()
def honden():
    # 神社の本殿 (8 x 9m)。高床と赤い手すり、銅板の屋根に千木と鰹木、鈴と鈴の緒
    s = Shape()
    W, D, fl = 400, 450, 150
    h = fl + 380
    for x in (-380, -130, 130, 380):
        for z in (-420, -140, 140, 420):
            bx(s, (x - 14, 0, z - 14), (x + 14, fl, z + 14), "wood_old")
    bx(s, (-W - 60, fl - 20, -D - 60), (W + 60, fl, D + 60), "wood")
    for x0, x1 in ((-W - 60, -110), (110, W + 60)):
        bx(s, (x0, fl, D + 50), (x1, fl + 70, D + 60), "shrine_red", thick=False)
    for x in (-W - 60, W + 50):
        bx(s, (x, fl, -D - 60), (x + 10, fl + 70, D + 60), "shrine_red", thick=False)
    bx(s, (-W, fl, -D), (W, h, D), "wood_light")
    for x in (-W, W - 20):
        bx(s, (x, fl, D - 1), (x + 20, h, D + 6), "shrine_red")
    bx(s, (-200, fl, D), (200, fl + 280, D + 3), "wood_old", thick=False)
    for k in range(11):
        x = -190 + k * 38
        bx(s, (x - 2.5, fl, D + 3), (x + 2.5, fl + 280, D + 5), "wood", thick=False)
    for k in range(4):
        y = fl + 40 + k * 70
        bx(s, (-200, y - 2.5, D + 3), (200, y + 2.5, D + 5), "wood", thick=False)
    for k in range(8):
        z0 = D + 60 + (7 - k) * 28
        bx(s, (-110, 0, z0), (110, (k + 1) * 19, z0 + 28), "wood")
    ridge = h + 330
    gable(s, W, D, h, ridge, 160, "tin_teal", "wood_light", t=16)
    for x in (-W - 160, W + 160):
        s.tube((x, ridge - 30, -70), (x, ridge + 130, 70), 7, 7, "tin_teal", sides=4)
        s.tube((x, ridge - 30, 70), (x, ridge + 130, -70), 7, 7, "tin_teal", sides=4)
    for x in range(-300, 301, 150):
        s.tube((x, ridge + 22, -28), (x, ridge + 22, 28), 13, 13, "gold", sides=6)
    by, bz = h - 40, D + 70
    s.lathe([(0, by + 30), (22, by + 18), (26, by), (20, by - 10)], "gold", sides=10, at=(0, bz))
    for k in range(10):
        y0 = by - 10 - k * 30
        s.tube((0, y0, bz), (0, y0 - 30, bz), 7, 7, "red" if k % 2 else "white", sides=6)
    return s


@model()
def torii():
    # 赤い鳥居 (高さ 6.4m)
    s = Shape()
    H, span = 600, 480
    for x in (-1, 1):
        s.lathe([(36, 0), (36, 40), (0, 40)], "black", sides=10, at=(x * span / 2, 0))
        s.lathe([(32, 40), (30, 80), (26, H - 40)], "shrine_red", sides=10, at=(x * span / 2, 0))
    bx(s, (-span / 2 - 80, H - 160, -14), (span / 2 + 80, H - 120, 14), "shrine_red")
    bx(s, (-16, H - 120, -12), (16, H - 60, 12), "shrine_red")
    bx(s, (-36, H - 116, 12), (36, H - 64, 18), "black")
    bx(s, (-28, H - 108, 18), (28, H - 72, 19), "gold", thick=False)
    bx(s, (-span / 2 - 110, H - 60, -18), (span / 2 + 110, H - 30, 18), "shrine_red")
    L = span / 2 + 170
    xs = [-L + 2 * L * i / 10 for i in range(11)]
    top = [(x, H + 10 + 40 * (x / L) ** 2) for x in xs]
    bot = [(x, H - 30 + 40 * (x / L) ** 2) for x in reversed(xs)]
    prism(s, top + bot, -24, 24, "black")
    return s


@model()
def densha():
    # 電車 1 両 (長さ 20m)。クリーム色に橙の帯、パンタグラフ付き (2 両つなげて走らせる)
    s = Shape()
    L, W, fl, h = 1000, 145, 110, 390
    bx(s, (-L, fl, -W), (L, h - 30, W), "cream")
    g = Shape()
    prism(g, [(-W, h - 30), (W, h - 30), (W - 30, h - 5), (W - 80, h + 8), (-W + 80, h + 8), (-W + 30, h - 5)], -L, L, "gray_light")
    merge(s, g, swap=True)
    bx(s, (-L - 1, fl + 85, -W - 1), (L + 1, fl + 115, W + 1), "orange", thick=False)
    for side in (-1, 1):
        for x in (-600, 0, 600):
            bx(s, (x - 65, fl + 5, side * W), (x + 65, h - 60, side * (W + 1.5)), "gray_light", thick=False)
            bx(s, (x - 55, fl + 140, side * (W + 1.5)), (x + 55, h - 80, side * (W + 2.5)), "glass", thick=False)
        for x in (-860, -300, 300, 860):
            for dx in (-120, 0, 120):
                if abs(x + dx) < L - 60 and min(abs(x + dx - d) for d in (-600, 0, 600)) > 130:
                    bx(s, (x + dx - 52, fl + 150, side * W), (x + dx + 52, fl + 235, side * (W + 2)), "glass", thick=False)
    for e in (-1, 1):
        for z0, z1 in ((-W + 20, -12), (12, W - 20)):
            bx(s, (e * L, fl + 150, z0), (e * (L + 2), h - 60, z1), "glass", thick=False)
        bx(s, (e * L, h - 55, -50), (e * (L + 2.5), h - 35, 50), "black", thick=False)
        for z in (-1, 1):
            bx(s, (e * L, fl + 50, z * 90), (e * (L + 2.5), fl + 70, z * 120), "yellow", thick=False)
    for x in (-L + 250, L - 250):
        bx(s, (x - 130, 40, -W + 20), (x + 130, fl, W - 20), "charcoal")
        for dx in (-80, 80):
            for z in (-W + 30, W - 30):
                wheel(s, x + dx, z, 43, 43, 6, tire="steel", hub="charcoal")
    bx(s, (-300, 60, -W + 30), (300, fl, W - 30), "charcoal")
    x = L - 300
    bx(s, (x - 60, h + 8, -40), (x + 60, h + 20, 40), "charcoal")
    for a, b in (((x - 80, h + 20, 0), (x, h + 120, 0)), ((x + 80, h + 20, 0), (x, h + 120, 0))):
        s.tube(a, b, 2.5, 2.5, "charcoal", sides=4)
    s.tube((x, h + 120, -80), (x, h + 120, 80), 3, 3, "steel", sides=4)
    return s


@model()
def tekkyo():
    # 川をまたぐ鉄の橋 (長さ 30m)。線路つきのトラス
    s = Shape()
    L, W, H = 1500, 260, 700
    bx(s, (-L, 0, -W), (L, 40, W), "concrete_dark")
    for x in range(-L + 30, L, 60):
        bx(s, (x - 12, 40, -90), (x + 12, 48, 90), "wood_old")
    for z in (-54, 54):
        bx(s, (-L, 48, z - 4), (L, 62, z + 4), "steel")
    step = 300
    for z in (-W, W):
        s.tube((-L, 40, z), (L, 40, z), 14, 14, "red_dark", sides=4)
        s.tube((-L + step, H, z), (L - step, H, z), 14, 14, "red_dark", sides=4)
        s.tube((-L, 40, z), (-L + step, H, z), 14, 14, "red_dark", sides=4)
        s.tube((L, 40, z), (L - step, H, z), 14, 14, "red_dark", sides=4)
        for k in range(1, 10):
            x = -L + k * step
            s.tube((x, 40, z), (x, H, z), 9, 9, "red_dark", sides=4)
            if k < 9:
                a, b = ((x, 40, z), (x + step, H, z)) if k < 5 else ((x, H, z), (x + step, 40, z))
                s.tube(a, b, 8, 8, "red_dark", sides=4)
    for k in range(1, 10):
        x = -L + k * step
        s.tube((x, H, -W), (x, H, W), 8, 8, "red_dark", sides=4)
    return s


@model()
def kyokyaku():
    # 橋の脚 (高さ 10m)
    s = Shape()
    prism(s, [(-150, 0), (150, 0), (110, 1000), (-110, 1000)], -120, 120, "concrete")
    bx(s, (-180, 1000, -150), (180, 1060, 150), "concrete_dark")
    return s


@model()
def tunnel():
    # 線路のトンネルの入口 (幅 14m・高さ 10m)。正面が +z、穴は -z へ続く
    s = Shape()
    Wd, H, T, R, spring = 700, 1000, 150, 300, 200
    bx(s, (-Wd, 0, 0), (-R, H, T), "concrete")
    bx(s, (R, 0, 0), (Wd, H, T), "concrete")
    n = 12
    arc = [(R * math.cos(math.pi * i / n), spring + R * math.sin(math.pi * i / n)) for i in range(n + 1)]
    for (x0, y0), (x1, y1) in zip(arc, arc[1:]):
        prism(s, [(x0, y0), (x1, y1), (x1, H), (x0, H)], 0, T, "concrete")
        k = 1.16
        prism(s, [(x0, y0), (x1, y1), (x1 * k, spring + (y1 - spring) * k), (x0 * k, spring + (y0 - spring) * k)], T, T + 8, "stone")
        prism(s, [(x0 * 1.05, spring + (y0 - spring) * 1.05), (x1 * 1.05, spring + (y1 - spring) * 1.05), (x1, y1), (x0, y0)], -500, 0, "concrete_dark")
    for x in (-R - 30, R):
        bx(s, (x, 0, -500), (x + 30, spring, 0), "concrete_dark")
    bx(s, (-R, 0, -510), (R, spring + R, -500), "black")
    bx(s, (-Wd - 10, H, -10), (Wd + 10, H + 40, T + 10), "concrete_dark")
    bx(s, (-100, H - 170, T), (100, H - 90, T + 6), "stone_dark")
    return s


@model()
def hodokyo():
    # 歩道橋 (道の上 20m、両端に階段)
    s = Shape()
    span, H, Wd = 1000, 520, 150
    bx(s, (-span, H - 30, -Wd), (span, H, Wd), "concrete")
    for z in (-Wd, Wd - 20):
        bx(s, (-span, H - 80, z), (span, H - 30, z + 20), "sky")
    for e in (-1, 1):
        for k in range(26):
            y = H - (k + 1) * 20
            bx(s, (e * (span + k * 30), y - 24, -Wd), (e * (span + (k + 1) * 30), y + 20 if k == 0 else y + 4, Wd), "concrete")
        for z in (-Wd, Wd):
            s.tube((e * span, H + 110, z), (e * (span + 780), 110, z), 4, 4, "sky", sides=4)
            s.tube((e * (span + 780), 0, z), (e * (span + 780), 110, z), 4, 4, "sky", sides=4)
    for z in (-Wd, Wd):
        s.tube((-span, H + 110, z), (span, H + 110, z), 4, 4, "sky", sides=4)
        for x in range(-span, span + 1, 125):
            s.tube((x, H, z), (x, H + 110, z), 3, 3, "sky", sides=4)
    for x in (-span + 60, span - 60):
        for z in (-Wd + 30, Wd - 30):
            s.tube((x, 0, z), (x, H - 80, z), 20, 20, "sky", sides=6)
    return s


@model()
def kyusuito():
    # 給水塔 (高さ 21m)。鉄の 4 本脚の上に丸いタンク
    s = Shape()
    H = 1500
    legs = [(x, z) for x in (-1, 1) for z in (-1, 1)]
    for x, z in legs:
        s.tube((x * 230, 0, z * 230), (x * 130, H, z * 130), 14, 12, "steel", sides=6)
    order = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    for k in range(1, 6):
        y0, y1 = (k - 1) * H / 5, k * H / 5
        r0, r1 = 230 - 100 * y0 / H, 230 - 100 * y1 / H
        for (ax, az), (bx_, bz) in zip(order, order[1:] + order[:1]):
            s.tube((ax * r1, y1, az * r1), (bx_ * r1, y1, bz * r1), 6, 6, "steel", sides=4)
            s.tube((ax * r0, y0, az * r0), (bx_ * r1, y1, bz * r1), 4, 4, "steel", sides=4)
    s.lathe([(300, H - 10), (300, H)], "steel", sides=12)
    s.lathe([(260, H), (280, H + 60), (280, H + 420), (260, H + 440), (120, H + 560), (30, H + 600)],
            lambda band, i: "concrete_dark" if band == 1 and i % 3 == 0 else "concrete", sides=12)
    for k in range(20):
        y = H - 400 + k * 20
        s.tube((-20, y, 140 + 100 * (H - y) / H * 0), (20, y, 140), 1.5, 1.5, "steel", sides=4)
    return s


@model()
def tetto():
    # 送電の鉄塔 (高さ 40m)
    s = Shape()
    H = 4000
    top = H * .85

    def half(y):
        return 500 - 420 * min(y, top) / top if y <= top else 80 - 30 * (y - top) / (H - top)
    corners = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    levels = [0, 400, 900, 1500, 2100, 2700, 3100, top]
    ys = levels + [H]
    for x, z in corners:
        for y0, y1 in zip(ys, ys[1:]):
            s.tube((x * half(y0), y0, z * half(y0)), (x * half(y1), y1, z * half(y1)), 16 - y0 / 400, 16 - y1 / 400, "steel", sides=4)
    for y0, y1 in zip(levels, levels[1:]):
        for (ax, az), (bx_, bz) in zip(corners, corners[1:] + corners[:1]):
            s.tube((ax * half(y1), y1, az * half(y1)), (bx_ * half(y1), y1, bz * half(y1)), 5, 5, "steel", sides=4)
            s.tube((ax * half(y0), y0, az * half(y0)), (bx_ * half(y1), y1, bz * half(y1)), 4, 4, "steel", sides=4)
            s.tube((bx_ * half(y0), y0, bz * half(y0)), (ax * half(y1), y1, az * half(y1)), 4, 4, "steel", sides=4)
    for y, reach in ((2500, 700), (3000, 620), (3450, 540)):
        w = half(y)
        for e in (-1, 1):
            tip = (e * reach, y, 0)
            for z in (-1, 1):
                s.tube((e * w, y, z * w), tip, 5, 5, "steel", sides=4)
            s.tube((e * w, y - 160, 0), tip, 5, 5, "steel", sides=4)
            s.tube(tip, (e * reach, y - 180, 0), 6, 6, "white", sides=6)
            s.ball((e * reach, y - 190, 0), 10, "white", level=1)
    s.tube((-200, H, 0), (200, H, 0), 5, 5, "steel", sides=4)
    return s


@model()
def goshinboku():
    # しめ縄を巻いた御神木 (高さ 16m)
    s = Shape()
    s.lathe([(260, 0), (180, 60), (140, 200), (120, 600), (100, 900), (80, 1050)], "bark", sides=9)
    for k in range(7):
        a = k * .9
        s.tube((math.cos(a) * 120, 60, math.sin(a) * 120), (math.cos(a) * 320, 0, math.sin(a) * 320), 50, 18, "bark", sides=5)
    crowns = [(0, 1300, 0, 380), (-320, 1080, 120, 280), (330, 1120, -100, 300), (100, 980, 340, 250), (-150, 1020, -320, 260)]
    for x, y, z, r in crowns:
        s.tube((0, 850, 0), (x * .8, y - r * .4, z * .8), 50, 30, "bark", sides=6)
        crown(s, x, y, z, r, leafy("grass_dark", "green_dark"))
    n, R, y = 12, 150, 320
    for i in range(n):
        a0, a1 = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
        s.tube((math.cos(a0) * R, y, math.sin(a0) * R), (math.cos(a1) * R, y, math.sin(a1) * R), 18, 18, "straw", sides=6)
    for i in range(4):
        a = 2 * math.pi * (i + .5) / 4
        cx, cz = math.cos(a) * (R + 14), math.sin(a) * (R + 14)
        for k in range(3):
            o = 10 if k % 2 else -10
            bx(s, (cx + o - 9, y - 30 - k * 30, cz - 2), (cx + o + 9, y - 6 - k * 30, cz + 2), "white", thick=False)
    return s


@model()
def bus():
    # 路線バス (長さ 10.8m)
    s = Shape()
    L, W, h = 540, 124, 310
    bx(s, (-L, 40, -W), (L, h, W), "white")
    bx(s, (-L - 1, 90, -W - 1), (L + 1, 130, W + 1), "blue", thick=False)
    bx(s, (-L + 20, h, -W + 10), (L - 20, h + 15, W - 10), "gray_light")
    for side in (-1, 1):
        for i in range(6):
            x = -L + 90 + i * 150
            if side > 0 and x > L - 170:
                continue
            bx(s, (x - 60, 160, side * W), (x + 60, 270, side * (W + 1.5)), "glass", thick=False)
    bx(s, (L - 160, 40, W), (L - 40, 280, W + 2), "glass", thick=False)
    bx(s, (L, 140, -W + 8), (L + 2, 290, W - 8), "glass", thick=False)
    bx(s, (L, 292, -W + 20), (L + 2.5, 306, W - 20), "black", thick=False)
    for z in (-1, 1):
        bx(s, (L, 70, z * (W - 30)), (L + 2, 90, z * (W - 8)), "yellow", thick=False)
    bx(s, (-L - 2, 180, -W + 20), (-L, 280, W - 20), "glass", thick=False)
    for x in (-L + 130, L - 130):
        for z in (-W + 14, W - 14):
            wheel(s, x, z, 48, 48, 12)
    return s


@model()
def gomi_truck():
    # ごみ収集車 (長さ 7m)
    s = Shape()
    bx(s, (-300, 30, -100), (330, 50, 100), "charcoal")
    bx(s, (150, 50, -110), (330, 250, 110), "white")
    bx(s, (330, 140, -100), (332, 235, 100), "glass", thick=False)
    for z in (-1, 1):
        bx(s, (220, 140, z * 110), (310, 230, z * 111.5), "glass", thick=False)
    prism(s, [(-260, 50), (140, 50), (140, 280), (-200, 280), (-330, 200), (-330, 90)], -115, 115, "blue")
    bx(s, (-320, 150, -116), (140, 170, 116), "green_leaf", thick=False)
    bx(s, (-360, 50, -112), (-330, 200, 112), "gray")
    for x in (-200, -80, 230):
        for z in (-95, 95):
            wheel(s, x, z, 45, 45, 12)
    return s


# ==== 地形の部品 =====================================================================================
@model()
def yoheki():
    # 石垣の擁壁 (長さ 10m・高さ 3m)。正面 (+z) が上へ少し下がる
    s = Shape()
    L, H, T, lean = 500, 300, 100, 60
    g = Shape()
    prism(g, [(0, 0), (T, 0), (T - lean, H), (0, H)], -L, L, "stone_dark")
    merge(s, g, swap=True)
    stones = ("stone", "stone_dark", "stone", "moss", "stone")
    for k in range(6):
        y0 = k * 50
        zf = T - lean * (y0 + 25) / H
        for j in range(11):
            x0 = -L + (j - .5 * (k % 2)) * 100
            a, b = max(x0 + 4, -L), min(x0 + 96, L)
            if b - a < 20:
                continue
            bx(s, (a, y0 + 4, zf - 10), (b, y0 + 46, zf + 5), stones[(j * 3 + k * 7) % len(stones)], thick=False)
    bx(s, (-L, H, -10), (L, H + 20, T - lean + 10), "concrete")
    return s


@model()
def yoheki_concrete():
    # コンクリートの擁壁 (長さ 10m・高さ 3m)。水抜きの穴と汚れ
    s = Shape()
    L, H, T, lean = 500, 300, 80, 40
    g = Shape()
    prism(g, [(0, 0), (T, 0), (T - lean, H), (0, H)], -L, L, "concrete")
    merge(s, g, swap=True)
    for x in range(-L + 80, L, 160):
        for y in (70, 200):
            z = T - lean * y / H
            s.tube((x, y, z - 6), (x, y, z + 2), 7, 7, "black", sides=6)
            bx(s, (x - 5, y - 60, z - 2), (x + 5, y - 8, z + 1.6), "concrete_dark", thick=False)
    bx(s, (-L, H, -6), (L, H + 10, T - lean + 6), "concrete_dark")
    return s


@model()
def ishidan():
    # 石段 (10 段・高さ 1.8m・幅 3m)。原点が下の段の前の端で、-z へ登る
    s = Shape()
    steps, rise, run, Wd = 10, 18, 32, 150
    for k in range(steps):
        bx(s, (-Wd, 0, -(k + 1) * run), (Wd, (k + 1) * rise, -k * run), "stone")
        bx(s, (-Wd, (k + 1) * rise - 3, -k * run - 4), (Wd, (k + 1) * rise + .5, -k * run + .5), "stone_dark", thick=False)
    for x in (-Wd - 24, Wd):
        g = Shape()
        prism(g, [(0, 0), (0, 40), (-steps * run, steps * rise + 40), (-steps * run, 0)], x, x + 24, "stone_dark")
        merge(s, g, swap=True)
    s.tube((0, rise + 90, -run * .5), (0, steps * rise + 90, -(steps - .5) * run), 3, 3, "steel", sides=5)
    for k in (0, steps // 2, steps - 1):
        s.tube((0, (k + 1) * rise, -(k + .5) * run), (0, (k + 1) * rise + 90, -(k + .5) * run), 2.5, 2.5, "steel", sides=4)
    return s


@model()
def senro():
    # 線路 (長さ 10m)。砂利の土手・枕木・レール
    s = Shape()
    L = 500
    g = Shape()
    prism(g, [(-160, 0), (160, 0), (110, 30), (-110, 30)], -L, L, "stone_dark")
    merge(s, g, swap=True)
    for x in range(-L + 30, L, 60):
        bx(s, (x - 12, 30, -120), (x + 12, 40, 120), "concrete")
    for z in (-54, 54):
        bx(s, (-L, 40, z - 4), (L, 56, z + 4), "steel")
    return s


# ==== 結果の景色 (積み木の山のまわり) ================================================================
def cloud(puffs, seed):
    """もこもこの雲: 玉 (x, y, z, 半径) を寄せて、底を平らに切る。上は白、底の面は少し灰色"""
    import bmesh
    s = Shape()
    for n, (x, y, z, r) in enumerate(puffs):
        mesh = bmesh.new()
        bmesh.ops.create_icosphere(mesh, subdivisions=2, radius=r)
        for i, f in enumerate(mesh.faces):
            pts = []
            low = True
            for v in f.verts:
                # (面ごとに少しだけ揺らして、手でこねたような凸凹にする)
                k = 1 + .06 * math.sin(v.co.x * .09 + seed + n) * math.cos(v.co.y * .07 + n * 1.7)
                py = y + v.co.z * k
                low = low and py <= 1
                pts.append((x + v.co.x * k, max(py, 0.0), z + v.co.y * k))
            s.face(pts, "gray_light" if low else "white")
        mesh.free()
    return s


@model()
def kumo_a():
    # 横に長い雲 (幅 12m 前後。大きさは使う側で決める)
    return cloud([(-380, 60, 0, 230), (-60, 120, 30, 320), (280, 90, -20, 270), (520, 40, 10, 170), (80, 40, -160, 220),
                  (-200, 30, 150, 200)], 1.0)


@model()
def kumo_b():
    # 背の高い入道雲
    return cloud([(0, 120, 0, 340), (-260, 60, 40, 240), (250, 70, -30, 250), (40, 380, 20, 260), (-90, 560, -10, 190),
                  (120, 300, 160, 200), (60, 50, -200, 210)], 2.0)


@model()
def kumo_c():
    # 小さなちぎれ雲
    return cloud([(-150, 40, 0, 150), (40, 80, 20, 200), (210, 40, -10, 140), (60, 30, -110, 120)], 3.0)


@model()
def ki_maru():
    # 丸い広葉樹 (高さ 6m)
    s = Shape()
    tree_on(s, [(30, 0), (22, 25), (18, 220), (14, 280)],
            [(-120, 380, 30, 140), (120, 400, -30, 145), (0, 500, 0, 160), (40, 360, 150, 120), (-40, 370, -140, 120)],
            leafy("grass", "green_dark"),
            branches=[((0, 240, 0), (-100, 360, 30), 12), ((0, 250, 0), (100, 380, -30), 12), ((0, 260, 0), (0, 460, 0), 12)])
    return s


@model()
def sugi():
    # 杉 (高さ 9m)。とがった葉の段
    s = Shape()
    s.lathe([(26, 0), (20, 30), (12, 300), (6, 820)], "bark", sides=6)
    for k, (y, r) in enumerate(((180, 190), (330, 160), (470, 125), (600, 90), (720, 55))):
        s.lathe([(0, y), (r, y + 20), (r * .55, y + 140), (0, y + 200)], "green_dark" if k % 2 else "moss", sides=8)
    return s
