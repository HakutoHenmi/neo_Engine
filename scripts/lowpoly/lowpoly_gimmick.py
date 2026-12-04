# lowpoly_gimmick.py
# ステージ 1 (部屋) のギミックの目印と、仕掛けの道具のローポリのモデル。build_lowpoly.py から読み込まれる。
# 単位は cm の実寸で、y が上、底は y=0。共通の部品は lowpoly_core.py。
import math

from lowpoly_core import *  # noqa: F401,F403

set_group("room")


# ---- ギミック: 共通の目印と、仕掛けの道具 ----------------------------------------------------------


# 看板の絵 (板の中心からの位置、半径 7 cm に収める)
def icon_shoot(put):
    put([(-4.5, -.6), (2.2, -.6), (2.2, 2.2), (-4.5, 2.2)], "teal")
    put([(2.2, .4), (6, .4), (6, 1.6), (2.2, 1.6)], "teal")
    put([(-3.8, -4.6), (-1.4, -4.6), (-.8, -.6), (-3.4, -.6)], "teal")
    put(circle(-1.4, 3.6, 1.9), "sky")
    for i, (x, y) in enumerate(((6.9, 1), (6.4, -1.4), (6.2, 3.2))):
        put(circle(x, y, .55 + .1 * i, 6), "sky")


def icon_domino(put):
    base = [(-.9, -4.4), (.9, -4.4), (.9, 2.6), (-.9, 2.6)]
    for i, (x, a) in enumerate(((-5.2, 0), (-2, -.3), (1.2, -.75))):
        put(rot([(px + x, py) for px, py in base], x + .9, -4.4, a), ("red", "blue", "green_leaf")[i])


def icon_bowling(put):
    put([(-3.6, -5.2), (-1.4, -5.2), (-1.2, -2), (-3.8, -2)], "orange")
    put([(-3.8, -2), (-1.2, -2), (-1.9, .4), (-3.1, .4)], "orange")
    put([(-3.1, .4), (-1.9, .4), (-1.9, 1.4), (-3.1, 1.4)], "red")
    put(circle(-2.5, 2.8, 1.5, 8), "orange")
    put(circle(2.4, -2.4, 3.2, 12), "navy")


def icon_paint(put):
    put(rot([(-1, -5.4), (1, -5.4), (1, 1.6), (-1, 1.6)], 0, 0, -.6), "wood_red")
    put(rot([(-1.4, 1.6), (1.4, 1.6), (1.4, 3), (-1.4, 3)], 0, 0, -.6), "gray_light")
    put(rot([(-1.4, 3), (1.4, 3), (0, 6)], 0, 0, -.6), "blue")
    for (x, y), c in (((-4.2, 3.6), "red"), ((-4.8, -.6), "yellow"), ((4.4, -3.2), "green_leaf")):
        put(circle(x, y, 1.4, 8), c)


def icon_liquid(put):
    put(circle(-1.8, -2.4, 3.1, 12), "honey")
    put([(-4.5, -1), (.9, -1), (-1.8, 4.2)], "honey")
    put([(3.6, -4.8), (5, -4.8), (5, 1.6), (3.6, 1.6)], "red")
    put([(2.4, 1.6), (6.2, 1.6), (4.3, 4.6)], "red")


def icon_plane(put):
    put([(-5.6, -2.6), (5.4, 2.6), (-1.6, 1.2)], "sky")
    put([(-5.6, -2.6), (5.4, 2.6), (-.8, -4.4)], "blue")


ICONS = {"shoot": icon_shoot, "domino": icon_domino, "bowling": icon_bowling, "paint": icon_paint, "liquid": icon_liquid, "plane": icon_plane}


def gimmick_sign(kind):
    # どのギミックにも同じ形で立てる目印: 黄と黒の台・紅白の柱・赤い縁の丸い看板。看板の両面に何の仕掛けかを描く
    def build():
        s = Shape()
        s.lathe([(10, 0), (10, 1.6), (8.4, 3), (0, 3)], lambda band, i: "black" if i % 2 else "yellow", sides=12)
        s.lathe([(1.4, 3), (1.4, 36)], "red", sides=8)
        for k in range(4):
            s.lathe([(1.5, 6 + k * 7.6), (1.5, 9.8 + k * 7.6)], "white", sides=8)
        cy = 46
        s.tube((0, cy, -1.6), (0, cy, 1.6), 12.4, 12.4, "red", sides=16)
        for side in (1, -1):
            s.tube((0, cy, side * 1.5), (0, cy, side * 2.1), 10, 10, "white", sides=16)

            layer = [0]

            def put(pts, color, side=side, layer=layer):
                # 重なる絵は少しずつ手前へ出して、面がちらつかないようにする
                layer[0] += 1
                pts = [(x * side * 1.3, y * 1.3) for x, y in pts]
                z0, z1 = side * (1.9 - .03 * layer[0]), side * (2.8 + .06 * layer[0])
                prism(s, pts, min(z0, z1), max(z0, z1), color, y=cy)
            ICONS[kind](put)
        s.ball((0, cy + 13.6, 0), 2.4, "yellow", level=1)
        return s
    return build


for _kind in ICONS:
    add_model("sign_" + _kind, gimmick_sign(_kind))


@model()
def gimmick_ring():
    # 仕掛けの範囲を床に描く輪 (外の半径 50 cm。ゲームで範囲の大きさに合わせて縮める)。黄と橙の破線
    s = Shape()
    n = 24
    for i in range(0, n, 2):
        a0, a1 = 6.2831853 * i / n, 6.2831853 * (i + 1.4) / n
        mid = (a0 + a1) / 2
        poly = [(50 * math.cos(a), 50 * math.sin(a)) for a in (a0, mid, a1)] + [(43 * math.cos(a), 43 * math.sin(a)) for a in (a1, mid, a0)]
        top = [(x, .3, z) for x, z in poly]
        bot = [(x, 0, z) for x, z in poly]
        s.face(top, "yellow" if i % 4 == 0 else "orange")
        s.loft([bot + [bot[0]], top + [top[0]]], "orange_dark")
    return s


@model()
def daruma_disc():
    # だるま落としの胴の輪 (白で作り、ゲームで色を付ける)
    s = Shape()
    s.lathe([(6.2, 0), (7, .6), (7, 3.4), (6.2, 4)], "white", sides=12)
    return s


@model()
def daruma_stand():
    s = Shape()
    s.lathe([(10, 0), (10, 1.4), (9, 2)], "wood_light", sides=12)
    return s


@model()
def domino():
    # おもちゃの大きなドミノ (幅 x 6, 高さ 12, 厚み z 2)。白で作り、ゲームで色を付ける
    s = Shape()
    s.box((-3, 0, -1), (3, 12, 1), "white")
    for z in (-1, 1):
        s.box((-2.4, 5.85, z * 1.02 - .05), (2.4, 6.15, z * 1.02 + .05), "black", thick=False)
        for x, y in ((-1.4, 2), (1.4, 4), (0, 3), (-1.2, 8.4), (1.2, 10), (-1.2, 10), (1.2, 8.4)):
            s.box((x - .45, y - .45, z * 1.02 - .06), (x + .45, y + .45, z * 1.02 + .06), "black", thick=False)
    return s


@model()
def toy_bucket():
    # 砂遊びのバケツ。ドミノの最後に倒れて、中のおもちゃがあふれる
    s = Shape()
    s.lathe([(8, 0), (8.6, 4), (11, 15), (12, 16), (10.8, 16), (7.4, 1.4), (0, 1.4)], lambda band, i: "yellow" if band in (2, 3) else "sky", sides=12)
    for x in (-1, 1):
        s.tube((x * 11.6, 13, 0), (x * 7, 22, 0), .5, .5, "blue", sides=4)
    s.tube((-7, 22, 0), (7, 22, 0), .5, .5, "blue", sides=4)
    return s


@model()
def bowling_pin():
    # おもちゃのボウリングのピン (高さ 12 cm)
    s = Shape()
    s.lathe([(1.4, 0), (2.2, 1), (2.6, 3.6), (2.3, 6), (1.3, 8), (1.1, 8.8), (1.15, 9.6), (1.5, 10.6), (1.3, 11.6), (0, 12)],
            lambda band, i: "red" if band in (5, 6) else "white", sides=10)
    return s


@model()
def bowling_lane():
    # 床に敷いたおもちゃのレーン (+x へ 292 cm、幅 26 cm)。手前の線・矢印・ピンを並べる印・奥の枠
    s = Shape()
    L, w = 292, 13
    s.box((0, 0, -w), (L, .5, w), "wood_light")
    for z in (-w, w - 3):
        s.box((0, .5, z), (L - 10, .9, z + 3), "gray")
    s.box((10, .5, -w + 3), (12, .6, w - 3), "red", thick=False)
    for k in range(5):
        z = -7 + k * 3.5
        x = 60 + abs(k - 2) * 6
        s.face([(x, .62, z - 1.2), (x, .62, z + 1.2), (x + 5, .62, z)], "red")
    for row in range(4):
        for k in range(row + 1):
            x, z = 246 + row * 8, (k - row / 2) * 6.4
            s.lathe([(1, .5), (1, .6)], "white", sides=6, at=(x, z))
    s.box((L - 4, .5, -w), (L, .7, w), "wood_red", thick=False)
    return s


PAINT_SPOTS = [(-18, -8, "red"), (-4, -13, "yellow"), (12, -10, "green_leaf"), (22, 3, "blue")]


@model()
def paint_palette():
    # 床に置いた大きな絵の具のパレット (横 x 70 cm・縦 z 46 cm)。4 色の絵の具のたまりと筆
    s = Shape()
    ring = [(35 * math.cos(a) * (1 + .06 * math.sin(3 * a)), 23 * math.sin(a)) for a in [6.2831853 * i / 16 for i in range(16)]]
    top = [(x, .4, z) for x, z in ring]
    bot = [(x, 0, z) for x, z in ring]
    s.face(top, "cream")
    s.face(bot, "cream")
    s.loft([bot + [bot[0]], top + [top[0]]], "wood_light")
    s.lathe([(4, .38), (4, .44)], "wood", sides=10, at=(-24, 10))
    for x, z, c in PAINT_SPOTS:
        s.lathe([(9, .4), (8.6, .7), (5, .85), (0, .9)], c, sides=10, at=(x, z))
    s.tube((-6, 1.4, 14), (24, 1.4, 18), .9, .9, "wood_red", sides=6)
    s.tube((-6, 1.4, 14), (-10, 1.4, 13.4), 1.1, 1.1, "gray_light", sides=6)
    s.tube((-10, 1.4, 13.4), (-15, 1.2, 12.6), 1.1, .2, "blue", sides=6)
    return s


@model()
def paint_tube():
    # 絵の具のチューブ (白で作り、ゲームで色を付ける)
    s = Shape()
    s.box((-3, 0, -1.4), (2.6, 2, 1.4), "white")
    s.tube((2.6, 1, 0), (4.4, 1, 0), .8, .8, "gray_light", sides=6)
    s.box((-3.4, 0, -1.5), (-3, 2, 1.5), "gray_light")
    return s


@model()
def spill():
    # こぼれた液体のたまり (半径 10 cm、白で作り、ゲームで色を付ける)
    s = Shape()
    ring = []
    for i in range(14):
        a = 6.2831853 * i / 14
        r = 10 * (1 + .18 * math.sin(3 * a + .7) + .1 * math.cos(5 * a))
        ring.append((r * math.cos(a), r * math.sin(a)))
    top = [(x, .4, z) for x, z in ring]
    bot = [(x, 0, z) for x, z in ring]
    s.face(top, "white")
    s.loft([bot + [bot[0]], top + [top[0]]], "white")
    return s


@model()
def honey_jar():
    s = Shape()
    s.lathe([(4.6, 0), (5.2, 1), (5.2, 8), (4, 9.4), (3.4, 9.4)], "honey", sides=10)
    s.lathe([(3.6, 9.2), (4, 9.4), (4, 11), (0, 11.2)], lambda band, i: "red" if i % 2 else "white", sides=10)
    s.lathe([(5.25, 3), (5.25, 6)], "cream", sides=10)
    return s


@model()
def glue_bottle():
    s = Shape()
    s.lathe([(3, 0), (3.2, .6), (3.2, 10), (2.2, 12), (1, 12.6)], "white", sides=10)
    s.lathe([(1.4, 12.2), (1.4, 14), (.5, 16), (0, 16.4)], "orange", sides=8)
    s.lathe([(3.25, 3), (3.25, 7.4)], "blue", sides=10)
    return s


@model()
def juice_cup():
    s = Shape()
    s.lathe([(3, 0), (4, 9), (3.6, 9), (2.6, .8), (0, .8)], "pink", sides=10)
    s.tube((1, 2, 0), (2.6, 14, 1), .35, .35, "white", sides=4)
    return s


@model()
def kami_hikoki():
    # 紙飛行機 (先が +x)。翼と胴の折り目を薄い板で作る
    s = Shape()
    wing = [(8, 0), (-6, -5.2), (-6, 5.2)]
    a = [(x, 1.5, z) for x, z in wing]
    b = [(x, 1.9, z) for x, z in wing]
    s.loft([a + [a[0]], b + [b[0]]], "paper")
    s.cap(a, "paper")
    s.cap(b, "white")
    keel = [(8, 1.6), (-6, 1.6), (-6, 0)]
    prism(s, [(7.6, 1.45), (-6, 1.45), (-6, 0)], -.2, .2, "paper")
    return s
