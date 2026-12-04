# lowpoly_town.py
# ステージ 2「坂の町」のローポリのモデル。谷底の川と線路から、駄菓子屋の通り・ひな壇の住宅・山の上の神社と墓地へ登る段々の町。
# 単位は cm の実寸で、y が上、底は y=0、正面は +z。小物 (〜1m)・中くらい (1〜5m)・大物 (5m〜)・地形の部品の順に並べる。
# build_lowpoly.py から読み込まれる (--group town でこの組だけ作れる)。
import math

from lowpoly_core import Shape, circle, model, prism, rot, rounded_rect, set_group, wheel  # noqa: F401

# 大きな建物でも細い部品が太りすぎないよう、太らせる量は 0.6cm までにする
set_group("town", eps=.6)


# ---- 共通の部品 (lowpoly_town_parts.py) -----------------------------------------------------------
from lowpoly_town_parts import *  # noqa: E402,F401,F403


# ==== 小物 (〜1m) ===================================================================================
@model()
def bou_gashi():
    # 棒の駄菓子 (長さ 17cm)。両端をねじった包み
    s = Shape()
    s.tube((-6, 1.5, 0), (6, 1.5, 0), 1.5, 1.5, "yellow", sides=8)
    for x in (-1, 1):
        s.tube((x * 6, 1.5, 0), (x * 7.4, 1.5, 0), 1.3, .35, "yellow", sides=6)
        s.tube((x * 7.4, 1.5, 0), (x * 8.4, 1.5, 0), .35, 1.1, "yellow", sides=6)
    s.tube((-2.4, 1.5, 0), (2.4, 1.5, 0), 1.55, 1.55, "red", sides=8)
    s.tube((-.8, 1.5, 0), (.8, 1.5, 0), 1.6, 1.6, "white", sides=8)
    return s


@model()
def ramune():
    # ラムネの瓶 (高さ 21cm)。くびれにビー玉が入る
    s = Shape()
    prof = [(3, 0), (3.3, .6), (3.3, 11), (2.6, 13), (1.8, 15.5), (2.3, 16.5), (1.6, 18), (1.4, 20), (1.6, 21), (0, 21.3)]
    s.lathe(prof, lambda band, i: "blue" if band >= 7 else "glass", sides=8)
    s.lathe([(3.36, 4), (3.36, 8.5)], "sky", sides=8)
    return s


@model()
def dagashi_box():
    # 駄菓子を並べた浅い木の箱 (44 x 30cm)
    s = Shape()
    w, d = 22, 15
    bx(s, (-w, 0, -d), (w, 2, d), "wood_light")
    bx(s, (-w, 0, d - 1.5), (w, 6, d), "wood")
    bx(s, (-w, 0, -d), (w, 10, -d + 1.5), "wood")
    for x in (-w, w - 1.5):
        bx(s, (x, 0, -d), (x + 1.5, 8, d), "wood")
    colors = ["red", "yellow", "pink", "sky", "green_leaf", "orange", "purple", "white"]
    for i in range(5):
        for j in range(3):
            x, z, c = -w + 5 + i * 8.4, -d + 5 + j * 9.2, colors[(i * 3 + j) % len(colors)]
            k = (i + j) % 3
            if k == 0:
                s.ball((x, 4.4, z), 2.6, c, level=1)
            elif k == 1:
                bx(s, (x - 3, 2, z - 3.5), (x + 3, 5 + (i + j) % 2 * 2.5, z + 3.5), c)
            else:
                s.tube((x - 3.4, 3.4, z), (x + 3.4, 3.4, z), 1.3, 1.3, c, sides=6)
    return s


@model()
def gachagacha():
    # カプセルの自動販売機 (高さ 1.1m)。丸い窓の中にカプセルが見える
    s = Shape()
    bx(s, (-24, 0, -22), (24, 8, 22), "charcoal")
    bx(s, (-22, 8, -20), (22, 62, 20), "red")
    bx(s, (-15, 24, 20), (15, 50, 21.4), "white")
    s.tube((0, 40, 21), (0, 40, 25), 7, 7, "gray_light", sides=10)
    bx(s, (-7, 39, 24), (7, 41.5, 28), "gray")
    bx(s, (-9, 11, 19), (9, 20, 23), "charcoal")
    s.ball((0, 86, 0), 23, lambda i: ("glass", "pink", "glass", "yellow", "glass", "sky", "glass", "green_leaf")[i % 8], level=2)
    s.lathe([(16, 61), (18, 64), (0, 64)], "red", sides=10)
    s.lathe([(9, 107), (9, 111), (0, 112)], "red", sides=8)
    return s


@model()
def kasa():
    # 開いて置いた傘 (直径 92cm)
    s = Shape()
    s.tube((0, 10, 0), (0, 93, 0), .9, .9, "charcoal", sides=5)
    s.lathe([(0, 97), (14, 95), (30, 89), (42, 81), (46, 77)], lambda band, i: "red" if i % 2 else "white", sides=8)
    s.tube((0, 10, 0), (0, 4, 0), 1.4, 1.4, "wood", sides=5)
    s.tube((0, 4, 0), (5, 1.5, 0), 1.4, 1.4, "wood", sides=5)
    s.tube((5, 1.5, 0), (8, 5, 0), 1.4, 1.4, "wood", sides=5)
    return s


@model()
def nagagutsu():
    # 黄色い長靴 1 足 (高さ 32cm)
    s = Shape()
    for z in (-7, 7):
        s.lathe([(5.4, 4), (5.8, 30), (6.3, 31.5)], lambda band, i: "charcoal" if band == 1 else "yellow", sides=8, at=(0, z))
        bx(s, (-6, 0, z - 5.4), (13, 5, z + 5.4), "yellow")
        bx(s, (-6.5, 0, z - 5.8), (13.5, 1.4, z + 5.8), "charcoal")
    return s


@model()
def randoseru():
    s = Shape()
    w, h, d = 12, 30, 9
    bx(s, (-w, 0, -d), (w, h, d), "red")
    bx(s, (-w - .6, 5, d - 1), (w + .6, h + 1.4, d + 2), "red_dark")
    bx(s, (-2.5, 6, d + 2), (2.5, 11, d + 3), "gold")
    for x in (-7, 7):
        bx(s, (x - 2, 4, -d - 2.2), (x + 2, h - 2, -d), "black")
    return s


@model()
def bat():
    # 木のバット (長さ 85cm、横に寝かせる)
    s = Shape()
    y = 3.3
    s.tube((-43, y, 0), (-41.5, y, 0), 2.3, 2.3, "wood_dark", sides=6)
    s.tube((-41.5, y, 0), (-22, y, 0), 1.3, 1.5, "charcoal", sides=6)
    s.tube((-22, y, 0), (8, y, 0), 1.5, 3.2, "wood_light", sides=8)
    s.tube((8, y, 0), (42, y, 0), 3.2, 3.3, "wood_light", sides=8)
    return s


@model()
def yakyu_ball():
    s = Shape()
    s.ball((0, 3.7, 0), 3.7, lambda i: "red" if i % 13 == 0 else "white", level=2)
    return s


@model()
def takebouki():
    # 竹ぼうき (高さ 1.35m)
    s = Shape()
    s.tube((0, 24, 0), (0, 135, 0), 1.6, 1.4, "straw", sides=6)
    for y in (60, 100):
        s.tube((0, y, 0), (0, y + 1.5, 0), 1.9, 1.9, "wood", sides=6)
    s.lathe([(18, 0), (15, 12), (6, 24), (2, 30), (0, 30.5)], lambda band, i: "wood_old" if band == 2 else ("straw" if i % 2 else "wood_light"), sides=10)
    return s


@model()
def gyunyu_box():
    # 牛乳びんの木の箱 (びん 8 本)
    s = Shape()
    w, d = 21, 14
    bx(s, (-w, 0, -d), (w, 2, d), "wood")
    for z in (-d, d - 1.5):
        bx(s, (-w, 0, z), (w, 13, z + 1.5), "wood")
    for x in (-w, w - 1.5):
        bx(s, (x, 0, -d), (x + 1.5, 13, d), "wood")
    for i in range(4):
        for k in range(2):
            s.lathe([(3, 2), (3.2, 3), (3.2, 15), (2, 19), (2, 20.5), (2.3, 21), (0, 21.2)],
                    lambda band, j: "sky" if band >= 5 else "white", sides=8, at=(-15 + i * 10, -6.5 + k * 13))
    return s


@model()
def kingyobachi():
    # 金魚鉢 (直径 28cm)。ふちが赤い波形のガラス
    s = Shape()
    colors = ["water", "water", "glass", "glass", "glass", "red", "water"]
    s.lathe([(7, 0), (11, 3), (13.5, 9), (13, 15), (10, 19.5), (11.5, 21), (12.5, 22), (0, 19.6)], lambda band, i: colors[band], sides=10)
    s.ball((2.5, 19.8, 0), 2.2, "orange", squash=.5, level=1)
    s.tube((.5, 19.9, 0), (-2.5, 20.2, 1), .6, 1.6, "orange_light", sides=3)
    return s


@model()
def furin():
    # 小さな台につるした風鈴 (高さ 36cm)
    s = Shape()
    bx(s, (-8, 0, -6), (8, 2, 6), "wood_dark")
    s.tube((-6, 2, 0), (-6, 35, 0), .8, .8, "wood_dark", sides=5)
    s.tube((-6, 35, 0), (5, 35, 0), .8, .8, "wood_dark", sides=5)
    s.tube((4, 35, 0), (4, 33, 0), .2, .2, "gray", sides=4)
    s.lathe([(0, 33.5), (2.6, 32), (4, 28), (4.4, 24.5), (0, 24.5)], lambda band, i: "red" if band == 2 and i % 2 else "glass", sides=10, at=(4, 0))
    s.tube((4, 24.5, 0), (4, 18, 0), .15, .15, "gray", sides=4)
    bx(s, (2.2, 8, -.2), (5.8, 18, .2), "sky")
    return s


@model()
def chochin():
    # 赤い提灯 (高さ 55cm)
    s = Shape()
    b = 4
    s.lathe([(6, b), (13, b + 4), (16, b + 12), (16, b + 30), (13, b + 38), (6, b + 42)], "red", sides=10)
    for y in (10, 16, 22, 28, 34, 40):
        r = 16 if 16 <= y <= 34 else 14.8
        s.lathe([(r + .3, b + y - 4), (r + .3, b + y - 3.4)], "red_dark", sides=10)
    s.lathe([(7, 0), (7, b + 1), (0, b + 1)], "black", sides=8)
    s.lathe([(7, b + 41), (7, b + 46), (0, b + 46)], "black", sides=8)
    s.tube((0, b + 46, 0), (0, b + 52, 0), .6, .6, "black", sides=4)
    return s


@model()
def bonsai():
    s = Shape()
    bx(s, (-22, 0, -14), (22, 9, 14), "navy")
    bx(s, (-20, 7, -12), (20, 9.6, 12), "soil")
    s.tube((0, 9, 0), (-5, 20, 2), 3, 2.4, "bark", sides=5)
    s.tube((-5, 20, 2), (6, 30, -1), 2.4, 1.8, "bark", sides=5)
    s.tube((6, 30, -1), (-2, 38, 0), 1.8, 1.2, "bark", sides=5)
    s.tube((-5, 20, 2), (-12, 23, 4), 1.2, .8, "bark", sides=4)
    s.tube((6, 30, -1), (12, 30, -2), 1.2, .8, "bark", sides=4)
    for x, y, z, r in ((-12, 25, 4, 7), (12, 31, -2, 8), (-3, 40, 1, 7)):
        crown(s, x, y, z, r, "green_dark", squash=.5)
    return s


@model()
def tanuki():
    # たぬきの置物 (高さ 60cm)。笠・とっくり・通い帳
    s = Shape()
    s.ball((0, 18, 0), 17, "wood", squash=.95, level=2)
    s.ball((0, 15, 9), 12, "cream", squash=.9, level=1)
    s.ball((0, 41, 2), 11, "wood", level=2)
    s.ball((0, 39, 11), 4.5, "cream", squash=.8, level=1)
    s.ball((0, 40, 15), 1.6, "black", level=1)
    for x in (-1, 1):
        s.ball((x * 4, 44, 9), 2.6, "wood_dark", squash=.7, level=1)
        s.ball((x * 4, 44.5, 11), 1.1, "white", level=1)
        s.tube((x * 6, 3, 6), (x * 7, 1, 13), 4, 3.6, "wood", sides=5)
    s.lathe([(16, 50), (16, 51.5), (8, 52), (7, 57), (0, 59)], "straw", sides=10)
    s.lathe([(4.5, 10), (5, 16), (3.5, 22), (1.6, 26), (2, 28), (0, 28)], "cream", sides=8, at=(-16, 6))
    s.lathe([(5.05, 14), (5.05, 18)], "black", sides=8, at=(-16, 6))
    s.tube((-12, 22, 4), (-16, 25, 6), 3, 2.6, "wood", sides=5)
    bx(s, (13, 14, 3), (19, 25, 7), "cream")
    s.tube((12, 24, 3), (16, 21, 5), 3, 2.6, "wood", sides=5)
    s.tube((0, 8, -14), (4, 3, -24), 5, 3, "wood_dark", sides=5)
    return s


@model()
def suzume():
    # すずめ (長さ 17cm)
    s = Shape()
    s.ball((0, 6, 0), 4.4, "wood", squash=.85, level=1)
    s.ball((3.8, 9, 0), 3, "wood_dark", level=1)
    s.tube((6.4, 9, 0), (8, 8.6, 0), .8, .1, "charcoal", sides=4)
    s.tube((-3, 6.5, 0), (-9, 8, 0), 1.6, .4, "wood_dark", sides=4)
    for z in (-1, 1):
        s.ball((4.4, 8, z * 2.3), .9, "white", level=1)
        s.ball((5.4, 9.6, z * 1.6), .5, "black", level=1)
        s.tube((0, 3, z * 1.2), (0, 0, z * 1.2), .3, .3, "orange_dark", sides=3)
        s.tube((1, 7, z * 3.6), (-5, 6.5, z * 3), 1.6, .4, "wood_old", sides=4)
    return s


@model()
def hato():
    # はと (長さ 32cm)
    s = Shape()
    s.ball((0, 12, 0), 9, "gray", squash=.8, level=1)
    s.ball((7, 18, 0), 5, lambda i: ("teal", "purple")[i % 2], level=1)
    s.ball((10, 23, 0), 4, "gray_light", level=1)
    s.tube((13, 23, 0), (16, 22, 0), 1, .2, "charcoal", sides=4)
    s.tube((-6, 11, 0), (-16, 9, 0), 3, 1.5, "charcoal", sides=4)
    for z in (-1, 1):
        s.ball((12, 24, z * 2.4), .7, "orange", level=1)
        s.tube((2, 14, z * 6), (-12, 12, z * 4), 4, 1, "gray_light", sides=4)
        s.tube((-3, 13.2, z * 6.4), (-6, 12.8, z * 6), 2.2, 2, "charcoal", sides=4)
        s.tube((1, 6, z * 2), (1, 0, z * 2.4), .6, .6, "pink", sides=3)
    return s


@model()
def planter():
    # 花のプランター (長さ 60cm)
    s = Shape()
    bx(s, (-30, 0, -9), (30, 18, 9), "wood_red")
    bx(s, (-28, 15, -7), (28, 17.5, 7), "soil")
    colors = ("red", "yellow", "pink", "purple", "orange", "white", "red")
    for i, c in enumerate(colors):
        x, h = -24 + i * 8, 32 + (i * 7 % 3) * 6
        s.tube((x, 16, 0), (x, h, 0), .5, .5, "green_dark", sides=4)
        s.ball((x, h + 2, 0), 3.2, c, squash=.7, level=1)
        s.ball((x, h + 3.4, 0), 1.1, "yellow" if c != "yellow" else "orange", level=1)
        s.ball((x + 2, h * .62, 1), 2.4, "green_leaf", squash=.5, level=1)
    return s


@model()
def shokaki():
    # 消火器 (高さ 50cm)
    s = Shape()
    s.lathe([(8, 0), (8.5, 1), (8.5, 38), (6, 44), (2, 46), (0, 46)], "red", sides=10)
    s.lathe([(8.6, 18), (8.6, 30)], "white", sides=10)
    bx(s, (-2, 46, -1.5), (7, 48, 1.5), "charcoal")
    bx(s, (-2, 49, -1.5), (6, 50.5, 1.5), "charcoal")
    s.tube((3, 46, 2), (6, 34, 9), 1.2, 1.2, "black", sides=5)
    s.tube((6, 34, 9), (7, 16, 9.5), 1.2, 1.6, "black", sides=5)
    return s


@model()
def baketsu():
    s = Shape()
    s.lathe([(11, 0), (14, 28), (15, 28.5), (15, 30), (13.6, 30), (12.8, 28), (10, 3), (0, 3)], "sky", sides=10)
    s.tube((-15, 29, 0), (-10, 40, 0), .4, .4, "gray", sides=4)
    s.tube((-10, 40, 0), (10, 40, 0), .4, .4, "gray", sides=4)
    s.tube((10, 40, 0), (15, 29, 0), .4, .4, "gray", sides=4)
    return s


@model()
def mushikago():
    # 虫かご (カブトムシ入り)
    s = Shape()
    w, h, d = 14, 18, 9
    bx(s, (-w, 0, -d), (w, 2, d), "green_leaf")
    bx(s, (-w, h, -d), (w, h + 2.5, d), "green_leaf")
    bx(s, (-w + 1, 2, -d + 1), (w - 1, 4, d - 1), "grass")
    for i in range(8):
        x = -w + .6 + i * (2 * w - 1.2) / 7
        for z in (-d, d):
            bx(s, (x - .5, 2, z - .5), (x + .5, h, z + .5), "green_leaf", thick=False)
    for i in range(5):
        z = -d + .6 + i * (2 * d - 1.2) / 4
        for x in (-w, w):
            bx(s, (x - .5, 2, z - .5), (x + .5, h, z + .5), "green_leaf", thick=False)
    s.ball((0, 5, 0), 2.6, "wood_old", squash=.6, level=1)
    s.tube((2, 5.5, 0), (5, 7, 0), .4, .2, "wood_old", sides=3)
    s.tube((-w, h + 2, 0), (-6, h + 12, 0), .6, .6, "blue", sides=4)
    s.tube((-6, h + 12, 0), (6, h + 12, 0), .6, .6, "blue", sides=4)
    s.tube((6, h + 12, 0), (w, h + 2, 0), .6, .6, "blue", sides=4)
    return s


@model()
def mugiwara():
    s = Shape()
    s.lathe([(20, 0), (20, 1.2), (11, 2), (10.7, 5), (10, 9), (9, 12), (0, 12.5)], lambda band, i: "red" if band == 2 else "straw", sides=12)
    return s


@model()
def suika():
    s = Shape()
    s.ball((0, 13.8, 0), 15, lambda i: "green_dark" if (i // 4) % 2 else "green_leaf", squash=.92, level=2)
    s.tube((0, 27.5, 0), (2, 30, 1), .5, .3, "wood_old", sides=3)
    return s


@model()
def geta():
    # げた 1 足
    s = Shape()
    for z in (-6, 6):
        bx(s, (-11, 5, z - 4.5), (11, 7, z + 4.5), "wood_light")
        for x in (-6, 6):
            bx(s, (x - 1, 0, z - 4), (x + 1, 5, z + 4), "wood")
        s.tube((-4, 7, z - 3.5), (6, 9, z), .6, .6, "red", sides=4)
        s.tube((-4, 7, z + 3.5), (6, 9, z), .6, .6, "red", sides=4)
    return s


# ==== 中くらい (1〜5m) ================================================================================
@model()
def jizo():
    # お地蔵さま (高さ 92cm)。赤い前掛けと帽子
    s = Shape()
    bx(s, (-30, 0, -26), (30, 14, 26), "stone_dark")
    s.lathe([(20, 14), (22, 20), (20, 45), (14, 60), (10, 64)], "stone", sides=8)
    s.lathe([(19.5, 46), (16.4, 57), (11, 64.5)], "red", sides=8)
    s.ball((0, 74, 0), 12, "stone", level=2)
    s.lathe([(11.4, 80), (12.5, 82), (9, 88), (0, 91)], "red", sides=8)
    s.tube((0, 40, 15), (0, 50, 19), 3, 2, "stone", sides=5)
    for x in (-1, 1):
        bx(s, (x * 3.5 - 1.6, 75.5, 11), (x * 3.5 + 1.6, 76.3, 11.8), "stone_dark", thick=False)
    return s


@model()
def ishidoro():
    # 石灯籠 (高さ 2.1m)
    s = Shape()
    s.lathe([(34, 0), (34, 10), (26, 14), (0, 14)], "stone_dark", sides=6)
    s.lathe([(16, 14), (18, 18), (14, 22), (14, 92), (18, 96), (0, 96)], "stone", sides=6)
    s.lathe([(34, 96), (38, 104), (30, 110), (0, 110)], "stone", sides=6)
    s.lathe([(22, 110), (22, 150)], "stone", sides=6)
    for z in (-1, 1):
        bx(s, (-8, 120, z * 17.5), (8, 140, z * 19.8), "black")
    s.lathe([(48, 150), (46, 154), (36, 162), (14, 176), (6, 180)], "stone_dark", sides=6)
    s.lathe([(8, 180), (10, 186), (8, 192), (0, 197)], "stone", sides=6)
    s.ball((0, 202, 0), 7, "stone", level=1)
    return s


@model()
def komainu():
    # 台に座る狛犬 (高さ 1.9m)
    s = Shape()
    c = "stone"
    bx(s, (-36, 0, -46), (36, 70, 46), "stone_dark")
    bx(s, (-40, 70, -50), (40, 78, 50), "stone")
    b = 78
    s.ball((0, b + 28, -14), 26, c, squash=.9, level=2)
    s.ball((0, b + 52, 8), 22, c, level=2)
    s.ball((0, b + 86, 16), 22, c, level=2)
    for i in range(7):
        a = math.pi * (i / 6)
        s.ball((math.cos(a) * 21, b + 86 + math.sin(a) * 18, 2), 8, "stone_dark", level=1)
    s.ball((0, b + 80, 36), 10, c, squash=.8, level=1)
    s.ball((0, b + 84, 45), 4, "stone_dark", level=1)
    s.ball((0, b + 50, -38), 13, "stone_dark", level=1)
    for x in (-1, 1):
        s.ball((x * 9, b + 94, 34), 4, "stone_dark", level=1)
        s.tube((x * 14, b + 50, 18), (x * 15, b + 4, 26), 8, 9, c, sides=5)
        s.ball((x * 15, b + 5, 30), 9, c, squash=.6, level=1)
        s.tube((x * 16, b + 100, 10), (x * 25, b + 95, 4), 6, 2, c, sides=4)
    return s


@model()
def saisenbako():
    # さい銭箱 (幅 1.2m)
    s = Shape()
    w, d, h = 60, 32, 58
    bx(s, (-w - 2, 0, -d - 2), (w + 2, 6, d + 2), "wood_dark")
    bx(s, (-w, 6, -d), (w, h, d), "wood_old")
    bx(s, (-w - 3, h, -d - 3), (w + 3, h + 4, d + 3), "wood")
    for i in range(9):
        x = -w + 8 + i * 13
        prism(s, [(x - 5, h + 4), (x + 5, h + 4), (x, h + 11)], -d + 2, d - 2, "wood")
    bx(s, (-w + 10, 14, d), (w - 10, h - 10, d + .6), "wood")
    for x in (-1, 1):
        bx(s, (x * w - 1, h - 12, d - 7), (x * (w - 7), h, d + 1), "gold")
    return s


@model()
def haka():
    # 墓石 (高さ 1.5m)。花立てと線香立て
    s = Shape()
    bx(s, (-50, 0, -50), (50, 14, 50), "stone_dark")
    bx(s, (-38, 14, -38), (38, 32, 38), "stone")
    bx(s, (-30, 32, -30), (30, 50, 30), "stone_dark")
    bx(s, (-20, 50, -20), (20, 150, 20), "gray")
    bx(s, (-21.5, 149, -21.5), (21.5, 153, 21.5), "gray")
    bx(s, (-12, 14, 40), (12, 22, 48), "stone")
    for x in (-1, 1):
        s.lathe([(4, 14), (5, 18), (5, 32), (6, 34), (0, 34)], "stone_dark", sides=6, at=(x * 36, 42))
        s.ball((x * 36, 41, 42), 6, lambda i: ("yellow", "red", "purple", "white")[i % 4], level=1)
        s.ball((x * 36, 37, 42), 5, "green_leaf", level=1)
    return s


@model()
def sotoba():
    # 卒塔婆の束 (高さ 1.8m)
    s = Shape()
    bx(s, (-62, 0, -10), (62, 10, 10), "stone")
    bx(s, (-64, 100, -14), (64, 106, -8), "wood_old")
    for i in range(6):
        x, h, z = -50 + i * 20, 168 + (i * 5 % 3) * 8, -6 + (i % 2) * 2.6
        pts = [(x - 6, 10), (x + 6, 10), (x + 6, h - 14), (x + 3, h - 10), (x + 6, h - 6), (x, h), (x - 6, h - 6), (x - 3, h - 10), (x - 6, h - 14)]
        prism(s, pts, z - 1, z + 1, "wood_light")
    return s


@model()
def hokora():
    # 道ばたの小さな祠 (高さ 1.5m)
    s = Shape()
    bx(s, (-50, 0, -45), (50, 40, 45), "stone")
    bx(s, (-30, 40, -26), (30, 46, 26), "wood_old")
    bx(s, (-26, 46, -22), (26, 100, 22), "wood")
    bx(s, (-20, 50, 22), (20, 92, 23), "wood_old")
    for i in range(5):
        x = -16 + i * 8
        bx(s, (x - .8, 50, 23), (x + .8, 92, 24), "wood_light", thick=False)
    gable(s, 26, 22, 100, 126, 14, "kawara", "wood", t=4)
    s.lathe([(4, 40), (4, 46), (0, 46)], "white", sides=6, at=(-36, 34))
    s.ball((-36, 49, 34), 4, "white", level=1)
    s.lathe([(3, 40), (3.4, 52), (0, 52)], "green_dark", sides=6, at=(36, 34))
    return s


@model()
def denwa_box():
    # 電話ボックス (高さ 2.3m)
    s = Shape()
    w, h = 48, 230
    bx(s, (-w, 10, -w), (w, h - 25, w), "glass")
    bx(s, (-w - 2, 0, -w - 2), (w + 2, 10, w + 2), "white")
    for x in (-1, 1):
        for z in (-1, 1):
            bx(s, (x * w - 4, 0, z * w - 4), (x * w + 4, h, z * w + 4), "white")
    bx(s, (-w - 3, h - 25, -w - 3), (w + 3, h, w + 3), "white")
    bx(s, (-w - 3.5, h - 20, -w - 3.5), (w + 3.5, h - 8, w + 3.5), "green_dark", thick=False)
    bx(s, (-w - 5, h, -w - 5), (w + 5, h + 4, w + 5), "gray_light")
    bx(s, (-w, 96, -w - 1), (w, 102, w + 1), "white", thick=False)
    bx(s, (w - 14, 100, w), (w - 10, 130, w + 3), "gray")
    return s


@model()
def keijiban():
    # 町内会の掲示板 (幅 1.8m)
    s = Shape()
    for x in (-1, 1):
        bx(s, (x * 82 - 4, 0, -4), (x * 82 + 4, 180, 4), "wood_old")
    bx(s, (-90, 90, -3), (90, 170, 3), "wood")
    bx(s, (-86, 94, 3), (86, 166, 3.6), "cream")
    for x0, x1, y0, y1, c in ((-80, -30, 100, 150, "white"), (-24, 20, 120, 162, "yellow"), (26, 80, 98, 140, "sky"), (30, 72, 144, 163, "pink"), (-76, -36, 152, 163, "white")):
        bx(s, (x0, y0, 3.6), (x1, y1, 4.2), c, thick=False)
    plate(s, [(-98, 186, -14), (98, 186, -14), (98, 178, 16), (-98, 178, 16)], 3, "kawara")
    return s


@model()
def bus_tei():
    # バス停の標識 (高さ 2.3m)
    s = Shape()
    s.lathe([(25, 0), (25, 8), (18, 12), (0, 12)], "concrete", sides=10)
    s.tube((0, 12, 0), (0, 222, 0), 3, 3, "gray_light", sides=6)
    s.tube((0, 205, -2), (0, 205, 2), 26, 26, "yellow", sides=14)
    s.tube((0, 205, -2.5), (0, 205, 2.5), 20, 20, "white", sides=14)
    bx(s, (-16, 201, -2.8), (16, 209, 2.8), "navy")
    bx(s, (-18, 120, 3), (18, 170, 6), "white")
    for k in range(5):
        bx(s, (-14, 126 + k * 8, 6), (14, 128 + k * 8, 6.4), "gray", thick=False)
    return s


@model()
def shokasen():
    # 道ばたの消火栓 (高さ 86cm)
    s = Shape()
    s.lathe([(16, 0), (16, 4), (11, 6), (10, 60), (12, 64), (12, 72), (8, 78), (0, 80)], "red", sides=8)
    for x in (-1, 1):
        s.tube((x * 9, 50, 0), (x * 20, 50, 0), 5, 5, "red", sides=6)
        s.tube((x * 20, 50, 0), (x * 23, 50, 0), 6, 6, "gray", sides=6)
    s.lathe([(4, 79), (4, 86), (0, 86)], "gray", sides=6)
    return s


@model()
def propane():
    # プロパンガスのボンベ 2 本 (高さ 1.35m)
    s = Shape()
    bx(s, (-44, 0, -20), (44, 4, 20), "concrete")
    for x in (-22, 22):
        s.lathe([(17, 4), (18, 8), (18, 100), (14, 112), (8, 116), (8, 124), (0, 124)], "gray_light", sides=10, at=(x, 0))
        s.lathe([(10, 124), (10, 134), (0, 134)], "gray", sides=6, at=(x, 0))
        s.tube((x, 128, 0), (0, 140, -14), 1.5, 1.5, "steel", sides=4)
    s.tube((-42, 90, 18.6), (42, 90, 18.6), .7, .7, "charcoal", sides=4)
    bx(s, (-8, 134, -20), (8, 150, -8), "steel")
    return s


@model()
def ido():
    # 手押しポンプの井戸
    s = Shape()
    s.lathe([(50, 0), (50, 60), (42, 60), (42, 10), (0, 10)], lambda band, i: "stone" if (i + band) % 2 else "stone_dark", sides=10)
    bx(s, (-40, 58, -40), (40, 64, 40), "wood")
    s.lathe([(8, 64), (8, 140), (10, 146), (0, 150)], "green_dark", sides=8)
    s.tube((0, 122, 6), (0, 112, 30), 3, 2.4, "green_dark", sides=6)
    s.tube((0, 146, -4), (0, 162, -60), 2, 1.6, "green_dark", sides=5)
    s.lathe([(11, 64), (13, 80), (14, 81), (0, 81)], "wood_light", sides=8, at=(0, 30))
    return s


@model()
def endai():
    # 縁台 (長さ 1.8m)
    s = Shape()
    w, d, h = 90, 45, 42
    for i in range(7):
        z = -d + i * 13.2
        bx(s, (-w, h - 4, z), (w, h, z + 11), "wood_light")
    for x in (-80, 80):
        for z in (-36, 36):
            bx(s, (x - 3, 0, z - 3), (x + 3, h - 4, z + 3), "wood")
    bx(s, (-82, 14, -2), (82, 18, 2), "wood")
    return s


@model()
def monooki():
    # スチールの物置 (幅 2m)
    s = Shape()
    w, d, h = 100, 60, 190
    bx(s, (-w - 2, 0, -d - 2), (w + 2, 6, d + 2), "concrete_dark")
    bx(s, (-w, 6, -d), (w, h, d), "concrete")
    plate(s, [(-w - 6, h + 12, -d - 8), (w + 6, h + 12, -d - 8), (w + 6, h + 2, d + 8), (-w - 6, h + 2, d + 8)], 4, "tin_teal")
    bx(s, (-w + 4, 10, d), (-1, h - 10, d + 1.2), "plaster", thick=False)
    bx(s, (1, 10, d), (w - 4, h - 10, d + 1.6), "plaster", thick=False)
    for x in range(-80, 81, 20):
        bx(s, (x - .6, 14, d + 1.6), (x + .6, h - 14, d + 2), "concrete_dark", thick=False)
    bx(s, (-10, 90, d + 1.2), (-6, 112, d + 2.6), "charcoal", thick=False)
    bx(s, (6, 90, d + 1.6), (10, 112, d + 2.8), "charcoal", thick=False)
    return s


@model()
def gentsuki():
    # 出前の箱を積んだ原付 (長さ 1.9m)
    s = Shape()
    wheel(s, -60, 0, 24, 24, 5, tire="black", hub="gray")
    wheel(s, 74, 0, 24, 24, 5, tire="black", hub="gray")
    bx(s, (-78, 30, -16), (-10, 62, 16), "sky")
    bx(s, (-74, 62, -14), (-14, 72, 14), "black")
    bx(s, (-14, 26, -14), (30, 32, 14), "charcoal")
    prism(s, [(28, 26), (44, 26), (50, 92), (38, 96)], -18, 18, "sky")
    s.tube((74, 24, 0), (54, 112, 0), 3, 3, "gray", sides=5)
    s.tube((52, 112, -34), (52, 112, 34), 2, 2, "charcoal", sides=4)
    s.tube((56, 102, 0), (63, 102, 0), 7, 7, "yellow", sides=8)
    bx(s, (-96, 72, -20), (-56, 104, 20), "white")
    bx(s, (-97, 82, -12), (-95, 94, 12), "red")
    bx(s, (-81, 40, -8), (-78, 48, 8), "red")
    return s


@model()
def yatai():
    # 屋台 (幅 2.4m)。紅白のひさし・のれん・提灯
    s = Shape()
    w, d = 110, 50
    bx(s, (-w, 30, -d), (w, 100, d), "wood")
    bx(s, (-w - 8, 100, -d - 8), (w + 8, 106, d + 20), "wood_light")
    for z in (-1, 1):
        wheel(s, -60, z * (d + 4), 30, 30, 4, tire="wood_dark", hub="wood")
    bx(s, (70, 0, -40), (80, 30, 40), "wood_dark")
    for x in (-w + 4, w - 4):
        for z in (-d + 4, d - 4):
            bx(s, (x - 3, 106, z - 3), (x + 3, 220, z + 3), "wood_old")
    n = 8
    for i in range(n):
        x0, x1 = -w - 14 + i * (2 * w + 28) / n, -w - 14 + (i + 1) * (2 * w + 28) / n
        plate(s, [(x0, 234, -d - 20), (x1, 234, -d - 20), (x1, 218, d + 32), (x0, 218, d + 32)], 3, "red" if i % 2 else "white")
    for i in range(5):
        x = -w + 10 + i * 44
        bx(s, (x, 176, d + 26), (x + 40, 214, d + 27), "navy")
    s.lathe([(6, 166), (12, 174), (12, 194), (6, 202)], "red", sides=8, at=(w + 12, d + 22))
    s.tube((w + 12, 202, d + 22), (w + 12, 216, d + 22), .6, .6, "black", sides=4)
    s.lathe([(20, 106), (22, 122), (0, 122)], "gray", sides=8, at=(-50, 0))
    return s


@model()
def kei_truck():
    # 白い軽トラック (長さ 3.4m)
    s = Shape()
    l, w = 170, 72
    bx(s, (-l, 22, -w), (l, 48, w), "white")
    bx(s, (60, 48, -w), (l, 170, w), "white")
    bx(s, (l, 100, -w + 6), (l + 1, 160, w - 6), "glass")
    for z in (-1, 1):
        bx(s, (80, 100, z * w), (150, 160, z * (w + 1)), "glass")
    bx(s, (-l, 48, -w), (56, 52, w), "gray")
    for z in (-w, w - 3):
        bx(s, (-l, 52, z), (56, 90, z + 3), "white")
    bx(s, (-l, 52, -w), (-l + 3, 90, w), "white")
    bx(s, (52, 90, -w), (58, 176, w), "gray_light")
    for z in (-1, 1):
        bx(s, (l, 56, z * 40), (l + 2, 70, z * 60), "yellow")
    bx(s, (l, 24, -w - 1), (l + 4, 40, w + 1), "gray")
    for x in (-110, 110):
        for z in (-w + 4, w - 4):
            wheel(s, x, z, 26, 26, 8)
    return s


@model()
def block_bei():
    # ブロック塀 (長さ 4m・高さ 1.6m)
    s = Shape()
    L, t, h = 200, 7.5, 160
    bx(s, (-L, 0, -t), (L, h, t), "concrete")
    bx(s, (-L - 1, h, -t - 1.5), (L + 1, h + 6, t + 1.5), "concrete_dark")
    for row in range(8):
        y = row * 20
        for z in (-t, t):
            if row:
                bx(s, (-L, y - .6, z - .3), (L, y + .6, z + .3), "concrete_dark", thick=False)
            off = 0 if row % 2 else 20
            # 縦の目地は表 (+z) だけ
            for k in range(11 if z > 0 else 0):
                x = -L + off + k * 40
                if -L < x < L:
                    bx(s, (x - .6, y, z - .3), (x + .6, y + 20, z + .3), "concrete_dark", thick=False)
    return s


@model()
def ikegaki():
    # 生け垣 (長さ 3m・高さ 1.2m)
    s = Shape()
    L, d, h = 150, 30, 120
    rings = [rounded_rect(L, d, 14, 0), rounded_rect(L + 4, d + 4, 16, 20), rounded_rect(L + 2, d + 2, 16, h - 14), rounded_rect(L - 6, d - 6, 12, h)]
    s.loft(rings, lambda band, i: "green_dark" if band == 0 else "green_leaf")
    s.cap(rings[0], "green_dark")
    s.cap(rings[-1], "green_leaf")
    for i in range(6):
        s.ball((-L + 25 + i * 50, h - 4, (i % 2) * 8 - 4), 18, "green_leaf", squash=.5, level=1)
    return s


@model()
def kaki_no_ki():
    # 柿の木 (高さ 5m)。橙の実がなる
    s = Shape()
    tree_on(s, [(24, 0), (18, 20), (15, 180), (12, 240)],
            [(-110, 360, 20, 90), (100, 370, -30, 95), (10, 420, 50, 100), (0, 330, -60, 80)], leafy(),
            branches=[((0, 220, 0), (-90, 330, 20), 10), ((0, 230, 0), (80, 340, -30), 10), ((0, 240, 0), (10, 380, 60), 10)],
            fruit=("orange", 9, 18))
    return s


@model()
def sakura():
    # 桜の木 (高さ 6.5m)
    s = Shape()
    crowns = [(-200, 420, 40, 130), (190, 440, -40, 135), (0, 520, 0, 150), (60, 400, 190, 120), (-60, 410, -190, 115), (0, 380, 0, 120)]
    branches = [((0, 260, 0), (-170, 400, 40), 18), ((0, 270, 0), (170, 420, -40), 18), ((0, 280, 0), (0, 480, 0), 18),
                ((0, 260, 0), (50, 380, 160), 16), ((0, 260, 0), (-50, 390, -160), 16)]
    tree_on(s, [(40, 0), (30, 30), (26, 200), (20, 280)], crowns, lambda i: "pink" if i % 5 == 0 else "sakura", branches=branches)
    return s


@model()
def matsu():
    # 曲がった松 (高さ 5m)。平たい葉の塊
    s = Shape()
    pts = [(0, 0, 0), (20, 120, 0), (-10, 240, 10), (30, 360, 0), (10, 450, 0)]
    for i in range(len(pts) - 1):
        s.tube(pts[i], pts[i + 1], 24 - i * 4, 20 - i * 4, "bark", sides=6)
    for x, y, z, r, k in ((-130, 250, 20, 70, 2), (120, 320, -20, 80, 2), (-70, 400, 40, 60, 3), (40, 480, 0, 70, 4), (150, 210, 30, 50, 1)):
        s.tube(pts[k], (x, y, z), 9, 5, "bark", sides=5)
        crown(s, x, y + 10, z, r, "green_dark", squash=.4, level=2)
    return s


@model()
def takeyabu():
    # 竹やぶ (高さ 7〜8.5m)
    s = Shape()
    s.lathe([(220, 0), (200, 8), (0, 10)], "soil", sides=10)
    for k in range(14):
        a = k * 2.39996
        r = 40 + (k * 37) % 140
        x, z = math.cos(a) * r, math.sin(a) * r
        h = 680 + (k * 53) % 180
        prev = (x, 8, z)
        for seg in range(5):
            t = (seg + 1) / 5
            p = (x * (1 + .35 * t * t), 8 + h * t, z * (1 + .35 * t * t))
            s.tube(prev, p, 7, 6.6, "green_leaf", sides=6)
            if seg < 4:
                s.tube((p[0], p[1] - 2, p[2]), (p[0], p[1] + 2, p[2]), 7.8, 7.8, "green_dark", sides=6)
            prev = p
        crown(s, prev[0], prev[1] - 60, prev[2], 80, "green_leaf" if k % 2 else "green_dark", squash=.6)
    return s


@model()
def fumikiri():
    # 踏切の警報機と遮断機 (高さ 3.7m、竿の長さ 6m)
    s = Shape()
    bx(s, (-30, 0, -30), (30, 10, 30), "concrete")
    for k in range(12):
        y0 = 10 + k * 25
        s.tube((0, y0, 0), (0, y0 + 25, 0), 6, 6, "yellow" if k % 2 else "black", sides=6)
    rect = [(-62, -8), (62, -8), (62, 8), (-62, 8)]
    for a in (.7, -.7):
        prism(s, rot([(x, 330 + y) for x, y in rect], 0, 330, a), 6, 9, "yellow")
    s.tube((-50, 272, 7), (50, 272, 7), 3, 3, "black", sides=4)
    for x in (-45, 45):
        s.tube((x, 272, 7), (x, 272, 16), 16, 16, "black", sides=10)
        s.tube((x, 272, 16), (x, 272, 17.5), 11, 11, "red", sides=10)
    s.lathe([(16, 352), (14, 362), (0, 368)], "black", sides=8)
    bx(s, (14, 40, -18), (56, 130, 18), "yellow")
    for k in range(12):
        x0 = 50 + k * 50
        s.tube((x0, 110, 0), (x0 + 50, 110, 0), 5, 5, "yellow" if k % 2 == 0 else "black", sides=6)
    return s


@model()
def gomi_station():
    # ごみの集積所の網の箱 (幅 1.8m)
    s = Shape()
    w, d, h = 90, 60, 110
    bx(s, (-w, 0, -d), (w, h, d), "green_leaf")
    for x in (-1, 1):
        for z in (-1, 1):
            s.tube((x * w, 0, z * d), (x * w, h, z * d), 2.4, 2.4, "green_dark", sides=4)
    for y in (2, 55):
        bx(s, (-w - 1, y, -d - 1), (w + 1, y + 3, d + 1), "green_dark", thick=False)
    plate(s, [(-w - 6, h + 12, -d - 6), (w + 6, h + 12, -d - 6), (w + 6, h + 2, d + 6), (-w - 6, h + 2, d + 6)], 3, "green_dark")
    return s


@model()
def buranko():
    # 公園のぶらんこ (幅 3.8m)
    s = Shape()
    H, L = 230, 180
    for x in (-L, L):
        s.tube((x, 0, -90), (x, H, 0), 5, 5, "red", sides=6)
        s.tube((x, 0, 90), (x, H, 0), 5, 5, "red", sides=6)
    s.tube((-L - 10, H, 0), (L + 10, H, 0), 6, 6, "red", sides=6)
    for x in (-80, 80):
        for dx in (-22, 22):
            s.tube((x + dx, H, 0), (x + dx, 45, 0), 1, 1, "steel", sides=4)
        bx(s, (x - 26, 40, -12), (x + 26, 45, 12), "yellow")
    return s


@model()
def tetsubo():
    # 高さ違いの鉄棒 (幅 3m)
    s = Shape()
    xs, hs = (-150, -50, 50, 150), (90, 115, 140)
    for i, x in enumerate(xs):
        top = hs[min(i, 2)] if i < 3 else hs[2]
        s.tube((x, 0, 0), (x, max(hs[max(i - 1, 0)], top) + 10, 0), 4, 4, "blue", sides=6)
    for i in range(3):
        s.tube((xs[i], hs[i], 0), (xs[i + 1], hs[i], 0), 2, 2, "steel", sides=6)
    return s


@model()
def koinobori():
    # こいのぼり (竿の高さ 10m)。吹き流しと 3 匹のこい
    s = Shape()
    s.lathe([(14, 0), (10, 1000), (0, 1010)], "wood_light", sides=6)
    s.ball((0, 1030, 0), 20, "gold", level=1)
    for k, c in enumerate(("red", "blue", "yellow", "green_leaf", "white")):
        s.tube((14 + k * 70, 960, 0), (14 + (k + 1) * 70, 955 - k * 6, 0), 26 - k * 2, 24 - k * 2, c, sides=8)
    for y, L, c in ((860, 420, "black"), (720, 350, "red"), (590, 290, "blue")):
        r = L * .17
        s.tube((14, y, 0), (14 + L * .6, y - 20, 0), r, r * .8, c, sides=8)
        s.tube((14 + L * .6, y - 20, 0), (14 + L * .92, y - 36, 0), r * .8, r * .2, c, sides=8)
        prism(s, [(14 + L * .9, y - 36), (14 + L * 1.05, y - 4), (14 + L * 1.05, y - 70)], -3, 3, c)
        s.tube((12, y, 0), (20, y, 0), r * 1.05, r * 1.05, "white", sides=8)
        for z in (-1, 1):
            s.ball((14 + L * .12, y + r * .3, z * r * .8), r * .3, "white", level=1)
            s.ball((14 + L * .12, y + r * .3, z * r * .98), r * .15, "black", level=1)
    return s


# ==== 大物 (5m〜) と地形の部品 (lowpoly_town_big.py) ===============================================
import lowpoly_town_big  # noqa: E402,F401
