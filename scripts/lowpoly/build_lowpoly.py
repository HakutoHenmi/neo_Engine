# build_lowpoly.py
# ローポリのモデルを Blender で作り、Resources/Models/Lowpoly へ OBJ で書き出す。
# 形はここに書いた数値だけで決まる (外部のモデルは使わない)。大きさの単位は cm で、y が上、底は y=0。
# このファイルはステージ 1 (部屋) のモデル。坂の町のモデルは lowpoly_town.py、共通の部品は lowpoly_core.py。
# 使い方: C:/blender/blender.exe --background --factory-startup --python scripts/lowpoly/build_lowpoly.py -- [--preview 画像のパス] [--only id,id] [--group room|town]
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from lowpoly_core import *  # noqa: E402,F401,F403

set_group("room")


# ---- 和室 -------------------------------------------------------------------------------------
@model()
def kotatsu():
    # 布団の面はゲームの地面と同じ形 (RoomRules.h の丘)。1cm = 1.2 単位で、裾から天板の下まで同じ傾きで登れる
    s = Shape()
    hems = [98.3, 86, 74, 60, 47, 37]
    height = lambda hw: 33.4 * (98.3 - hw) / 61.3
    rings = [rounded_rect(hw, hw, 14 if hw > 50 else 7, height(hw), .012 if hw > 50 else 0) for hw in hems]
    s.loft(rings, lambda band, i: ("red_dark", "cream", "red", "orange", "red")[band])
    s.cap(list(reversed(rings[0])), "red_dark")
    s.cap(rings[-1], "red")
    # 天板
    s.box((-41, 33.4, -41), (41, 35, 41), "wood_light")
    s.box((-37, 35, -37), (37, 35.1, 37), "wood")
    return s


@model()
def zabuton():
    # 上面の周りがなだらかなので、そのまま乗り越えられる (RoomRules.h の丘)
    s = Shape()
    rings = [rounded_rect(30.8, 30.8, 7, 0), rounded_rect(28, 28, 7, 1.7), rounded_rect(24, 24, 7, 3.8), rounded_rect(21.6, 21.6, 6, 5)]
    s.loft(rings, lambda band, i: "indigo" if band < 2 else "purple")
    s.cap(list(reversed(rings[0])), "indigo")
    s.cap(rings[-1], "purple")
    # 真ん中の綴じと四隅の房
    s.lathe([(1.8, 4.9), (1.2, 5.5), (0, 5.7)], "gold", sides=6)
    for x, z in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
        p = (x * 26, 1.6, z * 26)
        s.tube(p, (x * 31, .8, z * 31), 1.1, .4, "gold", sides=4)
    return s


@model()
def shogi_board():
    s = Shape()
    w, d, y0, y1 = 18, 19.5, 7, 19
    s.box((-w, y0, -d), (w, y1, d), "wood_light")
    for x, z in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
        s.lathe([(2.2, 0), (3.2, 2.5), (2.2, 5), (3, 7)], "wood_dark", sides=6, at=(x * (w - 5), z * (d - 5)))
    # 9 x 9 の升目の線
    m, t = 1.4, .09
    for i in range(10):
        x = -w + m + (2 * w - 2 * m) * i / 9
        z = -d + m + (2 * d - 2 * m) * i / 9
        s.box((x - t, y1 - .05, -d + m), (x + t, y1 + .1, d - m), "black", thick=False)
        s.box((-w + m, y1 - .1, z - t), (w - m, y1 + .18, z + t), "black", thick=False)
    return s


@model()
def mikan():
    s = Shape()
    r = 3.5
    # 面ごとに色を少し変えて手で塗ったように見せる
    s.ball((0, r * .86, 0), r, lambda i: ("orange", "orange", "orange_light", "orange", "orange_dark")[(i * 7) % 5], squash=.86)
    # へた
    s.lathe([(1.0, r * 1.7), (.8, r * 1.76), (0, r * 1.8)], "green_dark", sides=5)
    return s


@model()
def kago():
    s = Shape()
    # 外側と内側の壁を持つ浅いかご。編み目は交互の色で見せる
    profile = [(9, 0), (12, 2.5), (14.5, 8), (15, 10), (13.6, 10), (13, 8), (10.6, 3), (0, 2.4)]
    weave = lambda band, i: "wood_dark" if band >= 3 and band < 4 else ("wood_light" if (band + i) % 2 else "wood")
    s.lathe(profile, weave, sides=12)
    return s


@model()
def yunomi():
    s = Shape()
    colors = ["wood_dark", "navy", "navy", "sky", "white", "white", "tea"]
    profile = [(2.2, 0), (2.4, .7), (3.5, 1.2), (3.9, 6.8), (4, 8.6), (3.6, 8.6), (3.2, 6.6), (0, 6.6)]
    s.lathe(profile, lambda band, i: colors[band], sides=10)
    return s


@model()
def kyusu():
    s = Shape()
    body = [(3.6, 0), (5.6, 1.2), (6.8, 3.6), (6.4, 6.4), (4.6, 8)]
    s.lathe(body, "wood_red", sides=10)
    # ふたとつまみ
    s.lathe([(4.8, 8), (4.2, 9.1), (1.2, 9.8), (.9, 10.4), (1.4, 11.2), (0, 11.5)], lambda band, i: "wood_dark" if band >= 2 else "wood_red", sides=8)
    # 注ぎ口と、横へ伸びる持ち手
    s.tube((5.2, 3.8, 0), (10.5, 7.2, 0), 2.2, 1.0, "wood_red", sides=6)
    s.tube((0, 4.2, 5.6), (0, 6.2, 15), 1.4, 1.0, "wood_dark", sides=6)
    return s


def koma(key):
    def build():
        s = Shape()
        w, length, t = 1.35, 3.2, .85
        h = length / 2
        # 上から見た五角形 (先が +z)。上の面は少し小さい
        outline = [(-w, -h), (w, -h), (w * .8, h * .42), (0, h), (-w * .8, h * .42)]
        low = [(x, 0, z) for x, z in outline]
        top = [(x * .9, t, z * .94) for x, z in outline]
        s.loft([low, top], "koma")
        s.cap(list(reversed(low)), "koma")
        u0, v0, g = glyph_rect(key)
        span = max(2 * w, length)
        s.face(top, "koma", uv=[(u0 + g * (.5 + x / span), v0 + g * (.5 + z / span)) for x, _, z in top])
        return s
    return build


for key in SPEC["glyphs"]:
    add_model("koma_" + key, koma(key))


# ---- 子ども部屋の家具 -----------------------------------------------------------------------------
@model()
def bed():
    # ゲームでは 1cm = 1.2 単位。枕と掛け布団の上面は RoomRules.h の地面と同じ高さにする
    s = Shape()
    L, W = 100, 50
    for x, z in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
        s.box((x * (L - 6) - 4, 0, z * (W - 6) - 4), (x * (L - 6) + 4, 25, z * (W - 6) + 4), "wood_dark")
    s.box((-L, 25, -W), (L, 31, W), "wood")
    s.box((-L + 2, 31, -W + 2), (L - 2, 44, W - 2), "white")
    s.box((-L, 25, -W), (-L + 6, 72, W), "wood")
    s.box((L - 6, 25, -W), (L, 45, W), "wood")
    # 枕: なだらかな丘の形
    rings = [rounded_rect(26, 40, 8, 44), rounded_rect(21, 35, 8, 50), rounded_rect(16, 30, 8, 52)]
    pillow = [[(x - 72, y, z) for x, y, z in ring] for ring in rings]
    s.loft(pillow, "sky")
    s.cap(pillow[-1], "white")
    # 掛け布団: 上面と、ベッドの横に少し垂れた裾
    s.box((-44, 43.6, -47), (92, 46.7, 50), "blue")
    s.box((-44, 30, 50), (92, 46.7, 51), "sky")
    return s


@model()
def desk():
    s = Shape()
    w, d, h = 54, 30, 72
    s.box((-w, h - 3, -d), (w, h, d), "wood_light")
    for x, z in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
        s.box((x * (w - 3) - 2, 0, z * (d - 3) - 2), (x * (w - 3) + 2, h - 3, z * (d - 3) + 2), "gray_light")
    s.box((w - 34, h - 22, -d + 2), (w - 3, h - 3, d - 2), "wood")
    for i in range(2):
        y = h - 12 - i * 8
        s.box((w - 30, y, d - 2), (w - 7, y + 6.5, d - 1), "wood_light")
        s.box((w - 21, y + 2.5, d - 1), (w - 16, y + 3.8, d - .2), "gray")
    s.box((-w, h, -d), (w, h + 26, -d + 2), "wood")
    return s


@model()
def chair():
    s = Shape()
    w, h = 20, 42
    s.box((-w, h - 3, -w), (w, h, w), "red")
    s.box((-w, h + 12, -w), (w, h + 34, -w + 3), "red")
    for x in (-1, 1):
        s.box((x * (w - 3) - 1.5, h, -w), (x * (w - 3) + 1.5, h + 13, -w + 3), "gray")
    s.lathe([(2, 12), (2, h - 3)], "gray", sides=6)
    for i in range(5):
        a = 6.2831853 * i / 5
        p = (math.cos(a) * 20, 5, math.sin(a) * 20)
        s.tube((0, 12, 0), p, 1.8, 1.4, "gray", sides=4)
        s.lathe([(2.6, 0), (2.6, 5)], "charcoal", sides=6, at=(p[0], p[2]))
    return s


@model()
def bookshelf():
    s = Shape()
    w, d, h = 42, 15, 118
    s.box((-w, 0, -d), (-w + 2, h, d), "wood")
    s.box((w - 2, 0, -d), (w, h, d), "wood")
    s.box((-w + 1, 0, -d - .6), (w - 1, h - 1, -d + 1), "wood_dark")
    colors = ["red", "blue", "yellow", "green_leaf", "orange", "purple", "teal", "pink", "navy", "cream"]
    k = 0
    for i in range(5):
        y = i * 28.5
        s.box((-w + 1, y, -d + 1.4), (w - 1, y + 2.5, d - 1.4), "wood_light")
        if i == 4:
            break
        x = -w + 3
        while x < w - 12:
            t = 2.6 + (k * 7 % 5) * .9
            hgt = 15 + (k * 11 % 7) * 1.2
            s.box((x, y + 2.5, -d + 3), (x + t, y + 2.5 + hgt, d - 4 - (k % 3)), colors[k % len(colors)])
            x += t + .2
            k += 1
            if k % 9 == 8:
                x += 8
    return s


@model()
def toybox():
    s = Shape()
    w, d, h, t = 30, 20, 36, 2.2
    s.box((-w, 0, -d), (w, 2, d), "yellow")
    s.box((-w, 0, -d), (w, h, -d + t), "red")
    s.box((-w, 0, d - t), (w, h, d), "red")
    s.box((-w, 0, -d), (-w + t, h, d), "blue")
    s.box((w - t, 0, -d), (w, h, d), "blue")
    s.box((-w + t, 0, -d + t), (w - t, h - 6, d - t), "charcoal")
    for x, z, c, r in ((-14, 4, "green_leaf", 8), (6, -6, "orange", 7), (18, 7, "pink", 6)):
        s.ball((x, h - 5, z), r, c, level=1)
    return s


# ---- 部屋の小物 --------------------------------------------------------------------------------
@model()
def marble():
    s = Shape()
    s.ball((0, 1, 0), 1, "white", level=1)
    return s


@model()
def coin():
    s = Shape()
    s.lathe([(1.3, 0), (1.3, .2), (1.0, .24), (0, .24)], "gold", sides=10)
    return s


@model()
def candy():
    s = Shape()
    s.ball((0, 1, 0), 1, "pink", squash=.9, level=1)
    for x in (-1, 1):
        s.tube((x * .9, 1, 0), (x * 1.9, 1, 0), .15, .7, "yellow", sides=4)
    return s


@model()
def sock():
    s = Shape()
    s.tube((-9, 2, 0), (-6, 2, 0), 2.6, 2.7, "red", sides=6)
    s.tube((-6, 2, 0), (-3, 2, 0), 2.7, 2.8, "white", sides=6)
    s.tube((-3, 2, 0), (-1, 2, 0), 2.8, 2.85, "blue", sides=6)
    s.tube((-1, 2, 0), (1, 2, 0), 2.85, 2.9, "white", sides=6)
    s.tube((1, 2, 0), (5, 2, 8), 2.9, 2.2, "white", sides=6)
    s.ball((5, 2, 8), 2.3, "gray_light", squash=.8, level=1)
    return s


@model()
def tsumiki():
    s = Shape()
    b = .35
    rings = [rounded_rect(2 - b, 2 - b, .3, 0), rounded_rect(2, 2, .3, b), rounded_rect(2, 2, .3, 4 - b), rounded_rect(2 - b, 2 - b, .3, 4)]
    s.loft(rings, "white")
    s.cap(rings[0], "white")
    s.cap(rings[-1], "white")
    return s




@model()
def minicar():
    s = Shape()
    s.box((-3.8, .7, -1.6), (3.8, 1.9, 1.6), "red")
    s.box((-2, 1.9, -1.4), (1.5, 2.9, 1.4), "sky")
    s.box((-2.1, 2.9, -1.45), (1.6, 3.1, 1.45), "red")
    s.box((3.8, 1.1, -1.2), (3.9, 1.6, 1.2), "yellow")
    for x in (-2.3, 2.3):
        for z in (-1.6, 1.6):
            wheel(s, x, z, .75, .75, .3, sides=6)
    return s


@model()
def nuigurumi():
    s = Shape()
    c = "wood_light"
    s.ball((0, 4.5, 0), 4.5, c, level=1)
    s.ball((0, 11, 0), 3.9, c, level=2)
    for x in (-1, 1):
        s.ball((x * 3, 14.2, 0), 1.3, "wood", level=1)
        s.tube((x * 3.6, 7, 0), (x * 6, 4.5, 2), 1.5, 1.2, c, sides=5)
        s.tube((x * 2.6, 1.8, 2), (x * 3.8, 1.6, 7), 1.8, 1.8, c, sides=5)
        s.ball((x * 1.4, 11.8, 3.5), .42, "black", level=1)
    s.ball((0, 10.2, 3.6), 1.5, "cream", squash=.8, level=1)
    s.ball((0, 10.6, 4.9), .5, "black", level=1)
    s.box((-2.5, 7.6, -2.5), (2.5, 8.4, 3.4), "red")
    return s


@model()
def toy_ball():
    s = Shape()
    s.ball((0, 7, 0), 7, lambda i: ("white", "red", "white", "yellow", "white", "blue")[i % 6], level=2)
    return s


# ---- 戦闘フェーズの能力の元になるおもちゃ (BattleAbility.cpp。図鑑の action) --------------------------------
@model()
def taketombo():
    # 竹とんぼ: 細い軸と、ねじった羽 (戦闘では回る翼)
    s = Shape()
    s.tube((0, 0, 0), (0, 9, 0), .35, .3, "wood_light", sides=5)
    s.box((-7, 9, -.9), (7, 9.5, .9), "wood")
    s.box((-7, 9.5, -.9), (-5.5, 9.7, .9), "red")
    s.box((5.5, 9.5, -.9), (7, 9.7, .9), "red")
    return s


@model()
def mizudeppo():
    # 水鉄砲: 本体・筒・水のタンク・持ち手 (戦闘では前へ水を撃つ)
    s = Shape()
    s.box((-1.5, 4, -5), (1.5, 7.2, 3), "sky")
    s.tube((0, 6, 3), (0, 6, 8.5), .8, .7, "blue", sides=6)
    s.box((-1.1, 0, -4.2), (1.1, 4.2, -1.4), "blue")
    s.ball((0, 8.6, -1.2), 1.9, "orange", level=1)
    s.box((-.4, 2.6, -1.4), (.4, 4, -.4), "yellow")
    return s


@model()
def bowling_ball():
    # ボウリングの玉: 指の穴が 3 つ (戦闘では転がって轢く)
    s = Shape()
    s.ball((0, 10.8, 0), 10.8, lambda i: ("navy", "purple")[i % 7 == 0], level=2)
    for x, y in ((-2.2, 19), (2.2, 19), (0, 16)):
        s.ball((x, y, 4.5), 1.1, "black", level=1)
    return s


@model()
def toy_koma():
    # こま: 色の帯のある胴と、上の軸 (戦闘では回ってまわりを弾く)
    s = Shape()
    s.lathe([(0, 0), (1.2, 1.2), (3.2, 2.6), (3.4, 3.2), (2.4, 4.0), (0.6, 4.3)], lambda band, i: ("red", "yellow", "red", "green_leaf", "wood")[band], sides=10)
    s.tube((0, 4.2, 0), (0, 6.6, 0), .45, .4, "wood", sides=6)
    return s


@model()
def toy_sword():
    # おもちゃの剣: 床に寝かせた刃・つば・柄 (戦闘では剣でなぎ払う)
    s = Shape()
    s.box((0, 0, -.9), (16, .7, .9), "gray_light")
    s.box((16, 0, -.6), (18, .7, .6), "gray_light")
    s.box((-1, 0, -3), (0, 1.3, 3), "gold")
    s.tube((-6, .7, 0), (-1, .7, 0), .7, .7, "red", sides=6)
    s.ball((-6.6, .7, 0), .95, "gold", level=1)
    return s


@model()
def toy_plane():
    # おもちゃの飛行機: 胴・主翼・尾翼・プロペラ (戦闘では飛んで突っ込む)
    s = Shape()
    s.tube((-8, 2.6, 0), (7, 2.6, 0), 1.3, 1.6, "white", sides=8)
    s.ball((7.2, 2.6, 0), 1.6, "red", level=1)
    s.box((-1.5, 2.3, -9), (2, 2.9, 9), "red")
    s.box((-8, 2.5, -3.5), (-6.2, 2.9, 3.5), "red")
    s.box((-8, 2.9, -.25), (-6.2, 5.6, .25), "blue")
    s.box((8.6, .8, -.3), (8.9, 4.4, .3), "charcoal")
    for z in (-2, 2):
        s.tube((0, 0, z), (0, 1.4, z), .25, .25, "charcoal", sides=4)
        s.ball((0, .5, z), .55, "black", level=1)
    return s


@model()
def bane():
    # ばねのおもちゃ: 色を替えて重ねた輪 (戦闘では跳んで押しつぶす)
    s = Shape()
    colors = ("pink", "sky", "yellow", "green_leaf", "orange", "purple")
    for i in range(10):
        y = i * .55
        s.lathe([(2.3, y), (3.1, y), (3.1, y + .45), (2.3, y + .45)], colors[i % len(colors)], sides=12)
    return s


# ---- 特別な形の部品 (組み立てキットの部品。そろえると特別な形になる) ------------------------------------------
# 飛行機のキット: 翼・プロペラ・胴体。消防車のキット: タイヤ・車体・ホース。
# どの部品も 1 つだけでも普通の材料として使える (collection.json の action)
def plate(s, pts, color, lift=lambda x, z: 0.0, thick=.8):
    """床に寝かせた板: (x, z) の凸の形を、lift(x, z) の高さから thick だけ上へ押し出す"""
    e = s.grow()
    bottom = [(x, lift(x, z) - e, z) for x, z in pts]
    top = [(x, lift(x, z) + thick + e, z) for x, z in pts]
    s.loft([bottom, top], color)
    s.cap(list(reversed(bottom)), color)
    s.cap(top, color)


@model()
def plane_wing():
    # 飛行機の翼: 根もとが太く先が細い赤い主翼。先は上へ反り (上反角)、先の近くに白い帯。真ん中に胴へはめる白い突起
    s = Shape()
    rise = lambda x, z: .13 * abs(z)
    for side in (1, -1):
        half = [(3.0, 0), (2.4, 9.2), (1.4, 10.4), (-1.0, 10.4), (-2.0, 9.4), (-3.4, 0)]
        pts = [(x, side * z) for x, z in half]
        plate(s, pts if side > 0 else list(reversed(pts)), "red", rise, .9)
        band = [(2.58, 6.8), (2.48, 7.8), (-2.2, 7.8), (-2.32, 6.8)]
        pts = [(x, side * z) for x, z in band]
        plate(s, pts if side > 0 else list(reversed(pts)), "white", rise, .9)
    s.tube((0, .8, 0), (0, 2.0, 0), .9, .9, "white", sides=8)
    s.tube((0, 2.0, 0), (0, 2.3, 0), .55, .55, "gray_light", sides=8)
    return s


@model()
def plane_propeller():
    # プロペラ: 真ん中の赤いとがった帽子 (上向き) と、ねじれた 3 枚の木の羽根 (先は黄色)。床に寝かせた形
    s = Shape()
    s.lathe([(1.9, 0), (2.1, .9), (1.7, 2.2), (1.0, 3.4), (0, 4.3)], "red", sides=10)
    blade = [(1.4, -.6), (4.5, -1.25), (7.0, -1.05), (7.7, 0), (7.0, 1.05), (4.5, 1.25), (1.4, .6)]
    tip = [(6.0, -1.15), (7.0, -1.05), (7.7, 0), (7.0, 1.05), (6.0, 1.15)]
    for k in range(3):
        a = k * 2.0943951 + .4
        c, n = math.cos(a), math.sin(a)
        place = lambda pts: [(u * c - v * n, u * n + v * c) for u, v in pts]
        # (羽根の前のふちを上げて、ねじれて見せる)
        twist = lambda x, z, c=c, n=n: 1.1 + .3 * (-x * n + z * c)
        plate(s, place(blade), "wood_light", twist, .5)
        plate(s, place(tip), "yellow", twist, .5)
    return s


@model()
def plane_body():
    # 飛行機の胴体: 前が丸く後ろへ細くなる白い胴 (床に寝かせる)。赤い鼻先と尾翼、水色の窓、
    # 翼をはめる黒い溝と、プロペラをはめる軸
    s = Shape()
    s.tube((-8, 2.3, 0), (5, 2.3, 0), 1.0, 2.2, "white", sides=10)
    s.tube((5.0, 2.3, 0), (6.4, 2.3, 0), 2.2, 1.6, "red", sides=10)
    s.tube((6.4, 2.3, 0), (7.1, 2.3, 0), 1.6, .7, "red", sides=10)
    s.ball((2.4, 3.9, 0), 1.35, "sky", squash=.7, level=2)
    prism(s, [(-8.4, 2.4), (-6.4, 2.4), (-7.5, 5.8), (-8.7, 5.8)], -.3, .3, "red")
    s.box((-8.6, 2.0, -2.8), (-6.6, 2.5, 2.8), "red")
    s.box((-1.6, 2.0, -2.3), (1.6, 2.7, 2.3), "charcoal")
    s.tube((7.0, 2.3, 0), (8.4, 2.3, 0), .38, .38, "gray", sides=6)
    return s


@model()
def fire_tire():
    # 消防車のタイヤ: 太い黒いゴムに、溝の山。真ん中は銀色のホイールと赤い軸受け。立てて置く
    s = Shape()
    r, w = 4.4, 1.7
    s.tube((0, r, -w), (0, r, w), r - .4, r - .4, "black", sides=14)
    for k in range(14):
        a = k * 6.2831853 / 14
        z = .75 if k % 2 else -.75
        p0 = (math.cos(a) * (r - .9), r + math.sin(a) * (r - .9), z)
        p1 = (math.cos(a) * (r - .12), r + math.sin(a) * (r - .12), z)
        s.tube(p0, p1, .55, .55, "charcoal", sides=4)
    s.tube((0, r, -w - .12), (0, r, w + .12), 2.4, 2.4, "gray_light", sides=10)
    s.tube((0, r, -w - .3), (0, r, w + .3), .95, .95, "red", sides=6)
    return s


@model()
def fire_body():
    # 消防車の車体 (タイヤが外れている): 運転席が前に乗った箱形 (キャブオーバー)。後ろの高い荷台の箱と、前の一段高い運転席。
    # 運転席は大きな前の窓と横の窓、屋根に赤い回転灯の台。荷台は横に扉 (シャッター) の線、屋根にはしご。
    # 横に白い帯、前に銀のバンパーと黒いグリルと黄色いライト。下にタイヤをはめる黒い軸受け
    s = Shape()
    s.box((-9, 1.4, -3.6), (3.6, 7.6, 3.6), "red")
    s.box((3.6, 1.4, -3.6), (9, 8.6, 3.6), "red")
    s.box((8.95, 5.0, -3.1), (9.1, 8.0, 3.1), "sky")
    s.box((5.6, 5.2, -3.7), (8.4, 7.9, 3.7), "sky")
    s.box((5.1, 1.6, -3.7), (5.35, 7.9, 3.7), "red_dark")
    s.box((-9.1, 3.0, -3.7), (9.1, 3.5, 3.7), "white")
    for x in (-6.2, -3.0, .2):
        s.box((x, 3.7, -3.7), (x + .25, 7.2, 3.7), "red_dark")
    for z in (-1.7, 1.7):
        s.box((-8.4, 7.6, z - .25), (3.0, 8.2, z + .25), "gray_light")
    for i in range(8):
        x = -8.0 + i * 1.5
        s.box((x, 7.65, -1.7), (x + .3, 7.95, 1.7), "gray_light")
    s.box((5.4, 8.6, -2.2), (7.8, 9.3, 2.2), "red")
    s.box((5.6, 9.3, -1.6), (7.6, 9.6, 1.6), "white")
    s.box((9, .9, -3.5), (9.7, 2.4, 3.5), "white")
    s.box((9.0, 2.5, -1.8), (9.15, 4.2, 1.8), "charcoal")
    for z in (-2.7, 2.7):
        s.box((9.0, 2.6, z - .6), (9.2, 3.5, z + .6), "yellow")
    for x0, x1 in ((4.6, 7.6), (-7.4, -4.4)):
        s.box((x0, 0, -3.0), (x1, 1.6, 3.0), "charcoal")
    return s


@model()
def fire_hose():
    # 消防車のホース: 床にくるくる巻いた白いホースと、外の端の金色の筒先 (ノズル)、内の端の赤い金具
    s = Shape()
    rad = .75
    turns, steps = 2.2, 30
    pts = []
    for k in range(steps + 1):
        u = k / steps
        a = u * turns * 6.2831853
        r = 2.4 + 3.8 * u
        pts.append((r * math.cos(a), rad, r * math.sin(a)))
    for i in range(steps):
        s.tube(pts[i], pts[i + 1], rad, rad, "white", sides=6)
        if i:
            s.ball(pts[i], rad, "white", level=1)
    # 内の端: 赤い金具
    d = [pts[0][j] - pts[1][j] for j in range(3)]
    l = math.sqrt(sum(v * v for v in d))
    d = [v / l for v in d]
    s.tube(pts[0], tuple(pts[0][j] + d[j] * 1.1 for j in range(3)), .95, .95, "red", sides=8)
    # 外の端: まっすぐ伸びて、金色の筒先
    d = [pts[-1][j] - pts[-2][j] for j in range(3)]
    l = math.sqrt(sum(v * v for v in d))
    d = [v / l for v in d]
    end = tuple(pts[-1][j] + d[j] * 2.0 for j in range(3))
    s.tube(pts[-1], end, rad, rad, "white", sides=6)
    s.tube(end, tuple(end[j] + d[j] * .8 for j in range(3)), .95, .95, "red", sides=8)
    nozzle = tuple(end[j] + d[j] * 4.0 for j in range(3))
    s.tube(tuple(end[j] + d[j] * .8 for j in range(3)), nozzle, .8, .42, "gold", sides=8)
    return s


# ---- 組み立てキットの部品 (2): ドラゴン・ネコ・ロケット・ロボット・雪だるま・海賊船・新幹線・魔法使い -------------------
# どれも前は +x、上は +y。そろえると特別な形になる (WeaponShapeGrammar.h の CraftKits)
def path_tube(s, pts, radii, color, sides=6, joints=True):
    """点の列をつなぐ太さの変わる管 (曲がった角・しっぽ)。color は色の名前か (区間の番号) を受ける関数"""
    pick = color if callable(color) else (lambda i: color)
    for i in range(len(pts) - 1):
        s.tube(pts[i], pts[i + 1], radii[i], radii[i + 1], pick(i), sides=sides)
        if joints and 0 < i:
            s.ball(pts[i], radii[i], pick(i), level=1)


def extrude(s, poly, origin, u, v, n, d0, d1, color):
    """平面 (origin から u・v の向き) に描いた凸の形 poly を、n の向きへ d0 から d1 まで押し出す"""
    at = lambda a, b, d: tuple(origin[k] + u[k] * a + v[k] * b + n[k] * d for k in range(3))
    lo = [at(a, b, d0) for a, b in poly]
    hi = [at(a, b, d1) for a, b in poly]
    s.loft([lo, hi], color)
    s.cap(list(reversed(lo)), color)
    s.cap(hi, color)


def star_plate(s, origin, u, v, n, r_out, r_in, half, color):
    """星形の板 (へこんだ多角形は 1 面にできないので、真ん中の五角形と 5 つの三角に分ける)"""
    a0 = 1.5707963
    outer = [(r_out * math.cos(a0 + k * 1.2566371), r_out * math.sin(a0 + k * 1.2566371)) for k in range(5)]
    inner = [(r_in * math.cos(a0 + .6283185 + k * 1.2566371), r_in * math.sin(a0 + .6283185 + k * 1.2566371)) for k in range(5)]
    extrude(s, inner, origin, u, v, n, -half, half, color)
    for k in range(5):
        extrude(s, [inner[k - 1], outer[k], inner[k]], origin, u, v, n, -half, half, color)


# ドラゴン (恐竜のおもちゃの部品)
@model()
def dino_horn():
    # 恐竜の角: 緑の台座から上へ伸びて後ろへ反る、象牙色の太い角 (根もとに茶色の輪)
    s = Shape()
    s.lathe([(2.4, 0), (2.6, .8), (2.0, 1.4)], "green_dark", sides=10)
    pts, radii = [], []
    for k in range(7):
        u = k / 6
        pts.append((-2.2 * u * u, 1.2 + 7.0 * u, 0))
        radii.append(1.9 * (1 - u) + .15)
    path_tube(s, pts, radii, lambda i: "wood_light" if i else "wood", sides=8)
    return s


@model()
def dino_wing():
    # 恐竜 (翼竜) の翼: 肩から外へ伸びる骨と 3 本の指の骨、そのあいだの緑の膜 (床に寝かせた形。外は +z)
    s = Shape()
    wrist = (1.0, .6, 7.0)
    s.tube((0, .6, 0), wrist, 1.0, .7, "green_dark", sides=6)
    tips = [(-1.5, .6, 14.5), (-5.0, .6, 12.0), (-7.0, .6, 7.5)]
    for t in tips:
        s.tube(wrist, t, .55, .25, "green_dark", sides=5)
    s.tube(wrist, (3.0, .6, 9.0), .5, .2, "cream", sides=5)
    lift = lambda x, z: .3
    plate(s, [(0, 0), (1.0, 7.0), (-7.0, 7.5), (-5.0, 2.0)], "green_leaf", lift, .35)
    plate(s, [(1.0, 7.0), (-1.5, 14.5), (-3.8, 12.6)], "green_leaf", lift, .35)
    plate(s, [(1.0, 7.0), (-3.8, 12.6), (-5.0, 12.0), (-5.6, 9.6)], "green_leaf", lift, .35)
    plate(s, [(1.0, 7.0), (-5.6, 9.6), (-7.0, 7.5)], "green_leaf", lift, .35)
    return s


@model()
def dino_tail():
    # 恐竜のしっぽ: 根もと (前) が太く、後ろへ細く垂れる緑のしっぽ。背中にオレンジのとげが並ぶ
    s = Shape()
    pts, radii = [], []
    for k in range(8):
        u = k / 7
        pts.append((-14.0 * u, 2.6 - 1.4 * u + .8 * math.sin(u * 3.0), 1.2 * math.sin(u * 4.0)))
        radii.append(2.5 * (1 - u) + .35)
    path_tube(s, pts, radii, "green_leaf", sides=8)
    s.lathe([(2.6, 0), (2.8, .3)], "green_dark", sides=8, at=(0, 0))
    for k in range(1, 7):
        x, y, z = pts[k]
        r = radii[k]
        h = 1.6 * (1 - k / 8) + .5
        extrude(s, [(-h * .6, 0), (h * .6, 0), (0, h)], (x, y + r * .8, z), (1, 0, 0), (0, 1, 0), (0, 0, 1), -.25, .25, "orange")
    return s


# ネコ
@model()
def cat_ears():
    # ネコ耳のカチューシャ: 黒い半円の輪 (立てた形) の上に、黒い三角の耳と桃色の内側
    s = Shape()
    pts = []
    for k in range(11):
        a = math.pi * k / 10
        pts.append((0, 5.0 * math.sin(a), 5.0 * math.cos(a)))
    path_tube(s, pts, [.45] * 11, "black", sides=6)
    for side in (1, -1):
        a = math.pi * (.5 - side * .22)
        cz, cy = 5.0 * math.cos(a), 5.0 * math.sin(a)
        # (耳の面は前 (+x) へ向ける: 三角は左右 (z)・上 (y) の面に描き、前後 (x) へ厚みを付ける)
        o = (0, cy - .3, cz)
        extrude(s, [(-1.8, 0), (1.8, 0), (0, 3.6)], o, (0, 0, 1), (0, 1, 0), (1, 0, 0), -.5, .5, "black")
        extrude(s, [(-1.1, .5), (1.1, .5), (0, 2.8)], o, (0, 0, 1), (0, 1, 0), (1, 0, 0), .5, .65, "pink")
    return s


@model()
def cat_bell():
    # 鈴の首輪: 床に寝かせた赤い輪と、前に下がる金の鈴 (割れ目と玉)
    s = Shape()
    pts = []
    for k in range(17):
        a = 6.2831853 * k / 16
        pts.append((4.0 * math.cos(a), .7, 4.0 * math.sin(a)))
    path_tube(s, pts, [.7] * 17, "red", sides=6)
    s.box((3.6, .1, -.9), (4.6, 1.3, .9), "gold")
    s.ball((5.6, 1.4, 0), 1.5, "gold", level=2)
    s.box((5.6, .4, -.15), (7.15, 1.2, .15), "charcoal")
    s.ball((7.0, 1.0, 0), .35, "charcoal", level=1)
    return s


@model()
def cat_tail():
    # ネコのしっぽ: 根もと (下) から上へ立って先が前へ丸まる、茶トラのしっぽ (先は白)
    s = Shape()
    pts, radii = [], []
    for k in range(9):
        u = k / 8
        a = u * 2.3
        pts.append((-1.5 + 4.0 * math.sin(a) * u, 9.0 * math.sin(a * .7) + .8, 0))
        radii.append(1.1 - .35 * u)
    path_tube(s, pts, radii, lambda i: "cream" if i >= 6 else ("orange_dark" if i % 2 else "orange"), sides=8)
    return s


# ロケット
@model()
def rocket_nose():
    # ロケットの先: 赤いとがった円すいと、白い帯、下の銀の輪 (立てた形)
    s = Shape()
    s.lathe([(2.6, 0), (2.6, .6)], "gray_light", sides=12)
    s.lathe([(2.55, .6), (2.3, 2.2), (1.7, 4.0), (.9, 5.8), (0, 7.0)], lambda b, i: "white" if b == 1 else "red", sides=12)
    return s


@model()
def rocket_tank():
    # 燃料タンク: 白い筒に青い帯と丸い窓 (前)、上下に銀のふち (立てた形)
    s = Shape()
    s.lathe([(2.7, 0), (2.7, .6)], "gray_light", sides=12)
    s.lathe([(2.6, .6), (2.6, 3.0), (2.6, 4.0), (2.6, 8.0), (2.6, 9.0), (2.6, 10.4)],
            lambda b, i: "blue" if b in (1, 3) else "white", sides=12)
    s.lathe([(2.7, 10.4), (2.7, 11.0)], "gray_light", sides=12)
    s.tube((2.4, 6.0, 0), (2.85, 6.0, 0), 1.2, 1.2, "gray", sides=10)
    s.tube((2.6, 6.0, 0), (2.95, 6.0, 0), .85, .85, "sky", sides=10)
    return s


@model()
def rocket_nozzle():
    # 噴射口: 上の細い首から下へ広がる黒っぽい釣鐘と、まわりの 3 枚の赤い羽根 (立てた形)
    s = Shape()
    s.lathe([(1.2, 0), (2.2, .6), (2.6, 1.0)], "orange", sides=12)
    s.lathe([(2.4, 1.0), (1.8, 2.4), (1.3, 3.6), (1.5, 4.4)], "charcoal", sides=12)
    s.lathe([(2.0, 4.4), (2.0, 5.2)], "gray_light", sides=12)
    for k in range(3):
        a = k * 2.0943951 + .5236
        c, n = math.cos(a), math.sin(a)
        fin = [(1.8, 5.0), (1.8, 1.6), (4.2, -.3), (4.4, 1.2), (2.6, 5.0)]
        ring = [(u * c, y, u * n) for u, y in fin]
        side = (-n * .25, 0, c * .25)
        a0 = [(p[0] - side[0], p[1], p[2] - side[2]) for p in ring]
        a1 = [(p[0] + side[0], p[1], p[2] + side[2]) for p in ring]
        s.loft([a0, a1], "red")
        s.cap(list(reversed(a0)), "red")
        s.cap(a1, "red")
    return s


# ロボット (ブリキのおもちゃ)
@model()
def robot_head():
    # ブリキの頭: 角ばった銀の頭に黄色い丸い目、口の格子、横の耳のボルト、上のアンテナ (赤い玉)
    s = Shape()
    s.box((-3.0, 0, -3.2), (3.0, 5.6, 3.2), "tin_teal")
    s.box((-3.1, -.2, -3.3), (3.1, .6, 3.3), "steel")
    for z in (-1.4, 1.4):
        s.tube((2.9, 3.6, z), (3.3, 3.6, z), 1.0, 1.0, "charcoal", sides=10)
        s.tube((3.0, 3.6, z), (3.45, 3.6, z), .65, .65, "yellow", sides=10)
    s.box((3.0, 1.0, -1.8), (3.25, 2.0, 1.8), "charcoal")
    for z in (-1.2, -.4, .4, 1.2):
        s.box((3.1, 1.1, z - .12), (3.35, 1.9, z + .12), "gray_light")
    for z in (-3.2, 3.2):
        s.tube((0, 3.0, z), (0, 3.0, z * 1.18), 1.1, .9, "steel", sides=8)
    s.tube((0, 5.6, 0), (0, 8.0, 0), .2, .2, "gray", sides=6)
    s.ball((0, 8.4, 0), .7, "red", level=2)
    return s


@model()
def robot_arm():
    # ブリキの腕: 肩の玉から前へ伸びる筒の腕、ひじの輪、先に 2 本指のはさみの手 (前 +x)
    s = Shape()
    s.ball((0, 2.0, 0), 1.9, "steel", level=2)
    s.tube((0, 2.0, 0), (5.0, 2.0, 0), 1.2, 1.1, "tin_teal", sides=8)
    s.tube((4.8, 2.0, 0), (5.6, 2.0, 0), 1.45, 1.45, "steel", sides=8)
    s.tube((5.4, 2.0, 0), (9.4, 2.0, 0), 1.05, .95, "tin_teal", sides=8)
    s.tube((9.2, 2.0, 0), (10.2, 2.0, 0), 1.35, 1.35, "red", sides=8)
    for y in (1.0, -1.0):
        s.tube((10.0, 2.0 + y * .5, 0), (12.0, 2.0 + y * 1.0, 0), .5, .45, "steel", sides=6)
        s.tube((12.0, 2.0 + y * 1.0, 0), (13.2, 2.0 + y * .35, 0), .45, .3, "steel", sides=6)
    return s


@model()
def robot_leg():
    # ブリキの足: 上の腰の玉から下へ、ももの筒・ひざの輪・すね・前へ長い四角い靴 (立てた形)
    s = Shape()
    s.ball((0, 11.0, 0), 1.6, "steel", level=2)
    s.tube((0, 11.0, 0), (0, 6.6, 0), 1.25, 1.15, "tin_teal", sides=8)
    s.tube((0, 6.9, 0), (0, 6.0, 0), 1.5, 1.5, "steel", sides=8)
    s.tube((0, 6.2, 0), (0, 2.0, 0), 1.1, 1.3, "tin_teal", sides=8)
    s.box((-2.2, 0, -1.9), (3.8, 2.2, 1.9), "red")
    s.box((-2.3, -.1, -2.0), (3.9, .5, 2.0), "charcoal")
    return s


# 雪だるま
@model()
def snow_bucket():
    # バケツ: 下が広く上がせまい青いバケツ (雪だるまの帽子なので逆さ) と、銀の取っ手
    s = Shape()
    s.lathe([(3.4, 0), (3.5, .5), (3.0, 5.0), (2.9, 5.4), (0, 5.4)], lambda b, i: "gray_light" if b == 0 else "blue", sides=12)
    # (取っ手: 逆さのバケツの横に垂れる弧。左右の付け根は縁の近く)
    pts = [(1.2 * math.sin(math.pi * k / 8), 1.6 - 1.4 * math.sin(math.pi * k / 8), 3.4 * math.cos(math.pi * k / 8)) for k in range(9)]
    path_tube(s, pts, [.22] * 9, "steel", sides=5)
    return s


@model()
def snow_carrot():
    # にんじん: 前 (+x) へとがったオレンジの円すいに、すじと、後ろの緑の葉
    s = Shape()
    s.tube((0, 1.3, 0), (8.5, 1.3, 0), 1.3, .12, "orange", sides=8)
    for x in (2.0, 4.0, 6.0):
        r = 1.3 * (1 - x / 8.5) + .08
        s.tube((x, 1.3, 0), (x + .25, 1.3, 0), r + .02, r, "orange_dark", sides=8)
    for a in (-.6, 0, .6):
        s.tube((0, 1.3, 0), (-2.6, 1.3 + 1.6 * math.cos(a), 1.6 * math.sin(a)), .45, .2, "green_leaf", sides=5)
    return s


@model()
def snow_scarf():
    # マフラー: 床に寝かせた赤と白のしまの輪と、前から垂れる 2 本の端 (先に房)
    s = Shape()
    pts = []
    for k in range(17):
        a = 6.2831853 * k / 16
        pts.append((3.6 * math.cos(a), 1.0, 3.6 * math.sin(a)))
    path_tube(s, pts, [1.0] * 17, lambda i: "red" if i % 2 else "white", sides=6)
    for z, ang in ((.9, .25), (-.9, -.15)):
        x0 = 3.6
        seg = [(x0, 1.0, z), (x0 + 3.0, .7, z + ang * 3), (x0 + 6.0, .55, z + ang * 5.5)]
        for i in range(2):
            s.tube(seg[i], seg[i + 1], .95, .9, "red" if i == 0 else "white", sides=4)
        end = seg[-1]
        for dz in (-.5, 0, .5):
            s.tube(end, (end[0] + 1.2, .4, end[2] + dz), .25, .2, "red", sides=4)
    return s


# 海賊船
@model()
def pirate_sail():
    # 帆: 木のマストと横の帆げた、ふくらんだ白い帆 (前へ張り出す)、てっぺんに黒い旗 (白いどくろの印)
    s = Shape()
    s.tube((0, 0, 0), (0, 16.0, 0), .55, .45, "wood_dark", sides=6)
    s.tube((0, 13.0, -5.5), (0, 13.0, 5.5), .35, .35, "wood", sides=6)
    s.tube((0, 3.5, -5.0), (0, 3.5, 5.0), .35, .35, "wood", sides=6)
    rows = []
    for j in range(5):
        v = j / 4
        y = 3.5 + 9.5 * v
        half = 5.0 + .5 * v
        bulge = 1.8 * math.sin(math.pi * v)
        rows.append([(bulge * math.cos(math.pi * (i / 6 - .5)) + .5, y, -half + 2 * half * i / 6) for i in range(7)])
    for j in range(4):
        for i in range(6):
            q = [rows[j][i], rows[j][i + 1], rows[j + 1][i + 1], rows[j + 1][i]]
            s.face(q, "cream")
            s.face(list(reversed(q)), "cream")
    prism(s, [(0, 0), (0, 2.2), (-.2, 2.2), (-.2, 0)], -.15, 3.6, "black", y=13.8)
    s.box((-.3, 14.4, 1.4), (.05, 15.4, 2.4), "white")
    return s


@model()
def pirate_anchor():
    # いかり: 上の輪、縦の柄、横の棒 (ストック)、下の弧の腕と先の三角のつめ (立てた形。黒っぽい鉄)
    s = Shape()
    s.tube((0, 12.4, -1.1), (0, 12.4, 1.1), 1.2, 1.2, "charcoal", sides=8)
    s.tube((0, 12.4, -1.2), (0, 12.4, 1.2), .6, .6, "gray_light", sides=8)
    s.tube((0, 11.4, 0), (0, 1.6, 0), .7, .7, "charcoal", sides=6)
    s.tube((0, 10.0, -3.4), (0, 10.0, 3.4), .45, .45, "wood", sides=6)
    arc = []
    for k in range(9):
        a = math.pi * (k / 8)
        arc.append((0, 4.4 - 3.6 * math.sin(a), -5.0 * math.cos(a)))
    path_tube(s, arc, [.6] * 9, "charcoal", sides=6)
    for z in (-1, 1):
        tip = arc[0] if z < 0 else arc[-1]
        # (腕の先の上に、外へ向けた三角のつめ)
        extrude(s, [(-1.2, -1.0), (1.2, -1.0), (0, 1.8)], (0, tip[1], tip[2]), (0, 0, z), (0, 1, 0), (1, 0, 0), -.35, .35, "gray")
    return s


@model()
def pirate_cannon():
    # 大砲: 黒い鉄の砲身 (前 +x へ。口は太く、後ろに玉)、木の台と 2 つの車輪
    s = Shape()
    s.tube((-4.5, 4.2, 0), (6.5, 4.8, 0), 1.9, 1.4, "charcoal", sides=10)
    s.tube((6.3, 4.8, 0), (7.4, 4.85, 0), 1.75, 1.75, "charcoal", sides=10)
    s.tube((7.3, 4.85, 0), (7.45, 4.85, 0), 1.0, 1.0, "black", sides=10)
    s.ball((-4.9, 4.2, 0), 1.0, "charcoal", level=1)
    for x in (-1.5, 3.0):
        s.tube((x, 4.4, -.1), (x + .5, 4.5, .1), 2.0, 2.0, "gold", sides=10)
    s.box((-5.0, 1.0, -1.9), (3.0, 3.4, 1.9), "wood")
    for z in (-2.4, 2.4):
        wheel(s, 1.5, z, 2.0, 2.0, .45, tire="wood_dark", hub="gold", sides=10)
        wheel(s, -3.8, z, 1.6, 1.6, .45, tire="wood_dark", hub="gold", sides=10)
    return s


# 新幹線
@model()
def train_head():
    # 新幹線の先頭車両: 後ろは四角い白い車体、前 (+x) へ長くのびて低くとがる鼻。青い帯、黒い運転席の窓と横の窓、下に灰色の台車
    s = Shape()
    rings = []
    profile = [(-9.0, 3.0, 3.0), (2.0, 3.0, 3.0), (5.0, 2.7, 2.6), (8.0, 1.9, 1.9), (10.5, 1.1, 1.1), (12.0, .5, .5)]
    for x, hy, hz in profile:
        cy = 1.4 + hy * .5 + (3.0 - hy) * .1
        ring = []
        for i in range(10):
            a = 6.2831853 * i / 10
            c, n = math.cos(a), math.sin(a)
            # (下は平たく、上は丸い)
            y = cy + hy * (n if n > 0 else n * .55)
            ring.append((x, y, hz * c))
        rings.append(ring)
    s.loft(rings, lambda b, i: "white")
    s.cap(list(reversed(rings[0])), "white")
    s.cap(rings[-1], "white")
    s.box((-9.05, 1.9, -3.05), (5.0, 2.5, 3.05), "blue")
    s.box((3.4, 4.0, -1.5), (6.2, 4.4, 1.5), "charcoal")
    for x in (-7.5, -5.0, -2.5, 0):
        s.box((x, 3.0, -3.06), (x + 1.6, 3.9, 3.06), "navy")
    s.box((-8.0, 0, -2.2), (-4.5, 1.5, 2.2), "gray")
    s.box((-1.0, 0, -2.2), (2.5, 1.5, 2.2), "gray")
    return s


@model()
def train_coupler():
    # 連結器: 灰色の台の箱から前 (+x) へ伸びる腕と、先の四角い連結の頭 (黒い口)。横に赤い管
    s = Shape()
    s.box((-3.5, 0, -2.0), (0, 3.0, 2.0), "gray")
    s.tube((0, 1.6, 0), (4.0, 1.6, 0), .8, .8, "steel", sides=6)
    s.box((4.0, .3, -1.6), (6.4, 2.9, 1.6), "gray_light")
    s.box((6.3, 1.0, -.9), (6.5, 2.2, .9), "black")
    s.tube((-.5, .8, 1.6), (4.6, .6, 1.8), .3, .3, "red", sides=5)
    return s


@model()
def train_rail():
    # 線路: 茶色の枕木を並べた上に、銀の 2 本のレール (前後 x の向き)
    s = Shape()
    for k in range(6):
        x = -7.5 + 3.0 * k
        s.box((x - .7, 0, -4.2), (x + .7, .8, 4.2), "wood_dark")
    for z in (-2.6, 2.6):
        s.box((-9.0, .8, z - .25), (9.0, 1.4, z + .25), "gray")
        s.box((-9.0, 1.4, z - .55), (9.0, 1.9, z + .55), "steel")
    return s


# 魔法使い
@model()
def wizard_hat():
    # とんがり帽子: 広いつば、紫の高い円すいの先が後ろへ折れる、金の帯と黄色い星
    s = Shape()
    s.lathe([(6.0, 0), (6.0, .4)], "purple", sides=14)
    s.lathe([(3.4, .4), (3.2, 1.6), (2.6, 3.6), (1.9, 5.6), (1.3, 7.2)], lambda b, i: "gold" if b == 0 else "purple", sides=12)
    s.tube((0, 7.0, 0), (-1.6, 9.0, 0), 1.3, .7, "purple", sides=10)
    s.tube((-1.6, 9.0, 0), (-3.6, 9.4, 0), .7, .15, "purple", sides=8)
    # (星は前 (+x) の面に立てる)
    star_plate(s, (2.75, 3.0, 0), (0, 0, 1), (0, 1, 0), (1, 0, 0), 1.2, .5, .2, "yellow")
    return s


@model()
def wizard_wand():
    # 魔法の杖: こげ茶の細い棒 (前 +x へ)、握りに金の輪、先に黄色い星と光の玉
    s = Shape()
    s.tube((-6.0, 1.0, 0), (6.0, 1.0, 0), .55, .35, "wood_dark", sides=6)
    for x in (-3.5, -2.0):
        s.tube((x, 1.0, 0), (x + .4, 1.0, 0), .7, .7, "gold", sides=6)
    star_plate(s, (7.6, 1.0, 0), (0, 0, 1), (0, 1, 0), (1, 0, 0), 2.0, .85, .45, "yellow")
    s.ball((7.6, 1.0, 0), .7, "white", level=1)
    return s


@model()
def wizard_cape():
    # マント: 床に寝かせた紫の大きな台形の布 (裏は赤)、上のふちに金の留め金。前 (+x) が首、後ろ (-x) へ広がる
    s = Shape()
    wave = lambda x, z: .5 * math.sin(z * .9) * (1 - (x + 8) / 12) + .4
    plate(s, [(4.0, -3.0), (4.0, 3.0), (-8.0, 7.0), (-8.0, -7.0)], "purple", wave, .35)
    plate(s, [(3.8, -2.8), (3.8, 2.8), (-7.8, 6.8), (-7.8, -6.8)], "red_dark", lambda x, z: wave(x, z) - .25, .25)
    s.tube((4.0, 1.0, -3.4), (4.0, 1.0, 3.4), .6, .6, "purple", sides=6)
    s.ball((4.3, 1.1, 0), .9, "gold", level=1)
    return s


@model()
def handy_cleaner():
    # ハンディ掃除機: 本体・持ち手・前へ伸びる吸い込み口 (戦闘では前を吸い込む)
    s = Shape()
    s.box((-2.5, 2, -8), (2.5, 6.8, 2), "red")
    s.box((-2.6, 2.6, -8.2), (2.6, 3.2, -6), "charcoal")
    s.tube((0, 6.8, -7), (0, 9, -1.5), 1, 1, "gray", sides=6)
    s.tube((0, 3.6, 2), (0, 1.2, 14), 1.4, 1.1, "gray_light", sides=8)
    s.box((-2.4, 0, 13.2), (2.4, 1.6, 15), "charcoal")
    return s


@model()
def rc_car():
    # ラジコンカー: 大きな車輪・車体・羽・アンテナ (戦闘では長く走り回る)
    s = Shape()
    s.box((-7, 2.2, -3.6), (7, 4.4, 3.6), "blue")
    s.box((-3, 4.4, -2.8), (3, 6.4, 2.8), "sky")
    s.box((-7.6, 6, -4), (-6.4, 6.5, 4), "yellow")
    s.box((-7.2, 4.4, -.3), (-6.8, 6, .3), "yellow")
    s.tube((5, 4.4, 2.6), (5, 11, 2.6), .15, .1, "black", sides=4)
    for x in (-4.6, 4.6):
        for z in (-4.2, 4.2):
            wheel(s, x, z, 2.2, 2.2, .9, sides=8)
    return s


@model()
def enpitsu():
    s = Shape()
    r = .42
    s.tube((-6, r, 0), (8, r, 0), r, r, "green_dark", sides=6)
    s.tube((8, r, 0), (9.6, r, 0), r, .16, "wood_light", sides=6)
    s.tube((9.6, r, 0), (10, r, 0), .16, .02, "black", sides=6)
    s.tube((-6.8, r, 0), (-6, r, 0), r * 1.14, r * 1.14, "gold", sides=6)
    s.tube((-7.6, r, 0), (-6.8, r, 0), r * .9, r * .9, "pink", sides=6)
    return s


@model()
def keshigomu():
    s = Shape()
    s.box((-2.6, 0, -1.1), (2.6, 1.2, 1.1), "white")
    s.box((-1.6, -.02, -1.15), (2.65, 1.25, 1.15), "blue")
    s.box((-.2, 1.25, -1.15), (.5, 1.27, 1.15), "white")
    return s


@model()
def note():
    s = Shape()
    w, d = 9, 12.5
    s.box((-w, 0, -d), (w, .1, d), "sky")
    s.box((-w + .1, .1, -d + .1), (w - .1, .7, d - .1), "white")
    s.box((-w, .7, -d), (w, .8, d), "sky")
    s.box((-w, .8, -d), (-w + 1.4, .82, d), "navy")
    s.box((-5, .8, 3), (6, .82, 8), "white")
    return s


@model()
def manga():
    s = Shape()
    w, d = 5.6, 8.8
    s.box((-w, 0, -d), (w, 2, d), "white")
    s.box((-w, 0, -d), (w, .15, d), "red")
    s.box((-w, 1.85, -d), (w, 2, d), "red")
    s.box((-w, 0, -d), (-w + .3, 2, d), "yellow")
    s.box((-3.5, 2, 2.5), (4, 2.02, 7), "yellow")
    s.box((-3.5, 2, -6), (4, 2.02, 1), "white")
    return s


@model()
def remocon():
    s = Shape()
    s.box((-2.5, 0, -8.5), (2.5, 2, 8.5), "charcoal")
    s.box((-1.5, 2, 5.5), (-.3, 2.15, 6.8), "red")
    for row in range(5):
        for col in range(3):
            x, z = -1.8 + col * 1.4, 2.8 - row * 1.8
            s.box((x, 2, z), (x + .85, 2.12, z + 1), "gray_light" if row < 4 else "blue")
    return s


def trump(color):
    def build():
        s = Shape()
        w, d, t = 3.15, 4.45, .12
        s.box((-w, 0, -d), (w, t, d), "white" if color else "navy")
        if color:
            s.face([(0, t + .06, 2.2), (1.5, t + .06, 0), (0, t + .06, -2.2), (-1.5, t + .06, 0)], color)
            for k in (-1, 1):
                x, z = k * 2.3, k * 3.5
                s.face([(x, t + .06, z + .5), (x + .35, t + .06, z), (x, t + .06, z - .5), (x - .35, t + .06, z)], color)
        else:
            s.box((-2.5, t, -3.8), (2.5, t + .06, 3.8), "red_dark", thick=False)
            s.face([(0, t + .13, 2.6), (1.6, t + .13, 0), (0, t + .13, -2.6), (-1.6, t + .13, 0)], "white")
        return s
    return build


add_model("trump_red", trump("red"))
add_model("trump_black", trump("black"))
add_model("trump_back", trump(None))


@model()
def maneki():
    s = Shape()
    s.lathe([(4.8, 0), (5.2, 1), (4.8, 6), (3.2, 8.6)], "white", sides=8)
    s.ball((0, 11, 0), 3.6, "white", squash=.92, level=1)
    for x in (-1, 1):
        s.tube((x * 2.2, 13.4, 0), (x * 2.5, 15.6, 0), 1.2, .15, "red" if x > 0 else "white", sides=3)
        s.ball((x * 1.4, 11.6, 3.1), .36, "black", level=1)
    s.tube((-3.8, 6.4, 1), (-4.7, 11.6, 1.2), 1.3, 1.1, "white", sides=5)
    s.ball((-4.7, 11.8, 1.2), 1.4, "white", level=1)
    s.tube((3.6, 6.6, 1.6), (2, 4.6, 4.8), 1.3, 1.1, "white", sides=5)
    s.lathe([(3.5, 8.3), (3.6, 9), (3.2, 9)], "red", sides=8)
    s.ball((0, 8, 3.5), .8, "gold", level=1)
    s.box((-1.4, 3, 3.9), (1.4, 6.4, 5), "gold")
    s.ball((0, 10.6, 3.5), .3, "pink", level=1)
    return s


@model()
def daruma():
    s = Shape()
    s.lathe([(3, 0), (5.5, 1.6), (6, 4.6), (5, 8), (3.2, 10.6), (0, 12)], "red", sides=10)
    s.ball((0, 7.4, 2.4), 3.1, "white", squash=1.05, level=2)
    for x in (-1, 1):
        s.ball((x * 1.3, 7.8, 5.2), .5, "black", level=1)
        s.tube((x * .4, 9.3, 5.2), (x * 2.2, 9, 4.7), .24, .1, "black", sides=4)
    s.box((-1.7, 2.2, 5), (1.7, 3.6, 5.7), "gold")
    return s


@model()
def tissue():
    s = Shape()
    w, d, h = 11.5, 6, 6
    s.box((-w, 0, -d), (w, h, d), "white")
    s.box((-w - .02, 0, -d - .02), (w + .02, 1.6, d + .02), "sky")
    s.box((-6, h, -1.6), (6, h + .05, 1.6), "gray_light")
    s.face([(-3, h, 0), (3.2, h, -.6), (2, h + 3, .3), (-2.4, h + 3.4, -.3)], "white")
    s.face([(-3, h, 0), (-2.4, h + 3.4, -.3), (2, h + 3, .3), (3.2, h, -.6)], "white")
    return s


# ---- 住宅街の小物 ------------------------------------------------------------------------------
@model()
def gomibukuro():
    s = Shape()
    s.ball((0, 22, 0), 26, lambda i: ("white", "gray_light", "white")[i % 3], squash=.8, level=2)
    s.lathe([(5, 38), (2.4, 44), (7, 52), (5, 54), (0, 53)], "gray_light", sides=6)
    return s


@model()
def danboru():
    s = Shape()
    s.box((-25, 0, -20), (25, 35, 20), "wood_light")
    s.box((-25.1, 34.9, -3), (25.1, 35.2, 3), "cream")
    s.box((-25.1, 24, -3), (-24.9, 35, 3), "cream")
    s.box((24.9, 24, -3), (25.1, 35, 3), "cream")
    s.box((-12, 16, 20), (-3, 26, 20.1), "wood_dark")
    return s


@model()
def gomibako():
    s = Shape()
    s.lathe([(19, 0), (23, 58), (24.5, 58), (24.5, 62), (20, 66), (5, 68), (0, 68)], lambda band, i: "charcoal" if band >= 2 else "blue", sides=8)
    return s


@model()
def karasu():
    s = Shape()
    s.ball((0, 17, 0), 10, "black", squash=.8, level=1)
    s.ball((13, 26, 0), 6, "black", level=1)
    s.tube((17, 26, 0), (26, 24, 0), 2.6, .2, "charcoal", sides=4)
    s.tube((-6, 17, 0), (-26, 10, 0), 6, 1.5, "charcoal", sides=4)
    for z in (-1, 1):
        s.tube((0, 10, z * 3), (0, 0, z * 3), .8, .7, "charcoal", sides=4)
        s.ball((15, 28, z * 4.6), 1, "white", level=1)
        s.tube((6, 22, z * 8), (-16, 15, z * 8), 5, 1, "charcoal", sides=4)
    return s


@model()
def uekibachi():
    s = Shape()
    s.lathe([(10, 0), (15, 20), (16.5, 20), (16.5, 24), (0, 24)], lambda band, i: "wood_dark" if band == 3 else "wood_red", sides=8)
    s.ball((0, 42, 0), 16, "green_leaf", level=1)
    s.ball((9, 34, 5), 9, "green_dark", level=1)
    s.ball((-8, 36, -6), 10, "green_dark", level=1)
    return s


@model()
def joro():
    s = Shape()
    s.lathe([(10, 0), (11, 16), (7, 22), (0, 22)], "green_leaf", sides=8)
    s.tube((9, 6, 0), (24, 24, 0), 2.6, 1.6, "green_leaf", sides=5)
    s.tube((24, 24, 0), (27, 28, 0), 1.6, 4, "yellow", sides=6)
    s.tube((-10, 16, 0), (-9, 27, 0), 1.2, 1.2, "green_dark", sides=4)
    s.tube((-9, 27, 0), (7, 24, 0), 1.2, 1.2, "green_dark", sides=4)
    return s


@model()
def monohoshi():
    s = Shape()
    for x in (-100, 100):
        s.box((x - 8, 0, -32), (x + 8, 6, 32), "gray")
        s.tube((x, 6, 0), (x, 170, 0), 2.2, 2, "gray_light", sides=5)
        s.tube((x, 150, -22), (x, 150, 22), 1.6, 1.6, "gray_light", sides=4)
    for z in (-20, 20):
        s.tube((-108, 150, z), (108, 150, z), 1.4, 1.4, "sky", sides=4)
    return s


@model()
def sentakumono():
    s = Shape()
    # 物干し竿から垂れる T シャツ (上端が高さ 72)
    p = [(-14, 72, 0), (14, 72, 0), (26, 58, 0), (19, 50, 0), (14, 55, 0), (14, 2, 0), (-14, 2, 0), (-14, 55, 0), (-19, 50, 0), (-26, 58, 0)]
    s.face(p, "white")
    s.box((-13, 30, -.4), (13, 42, .4), "blue")
    s.tube((0, 72, 0), (0, 84, 0), .8, .6, "gray", sides=4)
    s.tube((-16, 72, 0), (16, 72, 0), .7, .7, "gray", sides=4)
    return s


@model()
def inugoya():
    s = Shape()
    w, d, h, top = 38, 46, 50, 86
    s.box((-w, 0, -d), (w, h, d), "wood_light")
    s.face([(-w, h, d), (w, h, d), (0, top, d)], "wood_light")
    s.face([(-w, h, -d), (0, top, -d), (w, h, -d)], "wood_light")
    s.face([(-w - 6, h - 3, -d - 5), (-w - 6, h - 3, d + 5), (0, top + 2, d + 5), (0, top + 2, -d - 5)], "red")
    s.face([(w + 6, h - 3, d + 5), (w + 6, h - 3, -d - 5), (0, top + 2, -d - 5), (0, top + 2, d + 5)], "red")
    s.box((-16, 0, d), (16, 38, d + .4), "charcoal")
    s.box((-9, 50, d + .1), (9, 58, d + .6), "cream")
    return s


@model()
def inu():
    s = Shape()
    c = "orange_light"
    s.ball((0, 28, 0), 17, c, squash=.74, level=1)
    s.ball((20, 40, 0), 12, c, level=1)
    s.tube((27, 37, 0), (34, 36, 0), 6, 4.4, "cream", sides=5)
    s.ball((35, 36.6, 0), 2, "black", level=1)
    for z in (-1, 1):
        s.tube((18, 50, z * 6), (17, 58, z * 8), 4, .3, c, sides=3)
        s.ball((28, 43, z * 5), 1.3, "black", level=1)
        for x in (-11, 11):
            s.tube((x, 20, z * 8), (x, 0, z * 8), 3.6, 3, c, sides=5)
    s.tube((-16, 34, 0), (-20, 48, 0), 3.6, 2.6, "cream", sides=5)
    s.ball((-16, 49, 0), 3.4, "cream", level=1)
    return s


@model()
def yubinuke():
    s = Shape()
    s.box((-3, 0, -3), (3, 96, 3), "wood_dark")
    s.box((-17, 96, -13), (17, 124, 13), "red")
    s.box((-19, 124, -15), (19, 127, 15), "charcoal")
    s.box((-11, 112, 13), (11, 116, 13.3), "charcoal")
    return s


@model()
def sanrinsha():
    s = Shape()
    wheel(s, 24, 0, 13, 13, 1.8, tire="charcoal", hub="red")
    for z in (-14, 14):
        wheel(s, -22, z, 8, 8, 1.4, tire="charcoal", hub="red", sides=6)
    s.tube((-22, 8, -14), (-22, 8, 14), 1, 1, "red", sides=4)
    s.tube((-22, 8, 0), (22, 27, 0), 1.8, 1.8, "red", sides=4)
    s.tube((24, 13, 0), (20, 42, 0), 1.6, 1.6, "red", sides=4)
    s.tube((20, 42, -14), (20, 42, 14), 1.2, 1.2, "charcoal", sides=4)
    s.box((-16, 22, -8), (4, 26, 8), "blue")
    s.box((-18, 26, -8), (-15, 38, 8), "blue")
    return s


@model()
def jitensha():
    s = Shape()
    for x in (-54, 54):
        wheel(s, x, 0, 33, 33, 1.2, tire="charcoal", hub="gray", sides=10)
    c = "sky"
    seat, head, bb = (-18, 66, 0), (34, 74, 0), (-2, 33, 0)
    s.tube((-54, 33, 0), seat, 1.5, 1.5, c, sides=4)
    s.tube(bb, seat, 1.7, 1.7, c, sides=4)
    s.tube(bb, (32, 60, 0), 2, 2, c, sides=4)
    s.tube((-54, 33, 0), bb, 1.5, 1.5, c, sides=4)
    s.tube((54, 33, 0), head, 1.7, 1.7, "gray_light", sides=4)
    s.tube((34, 74, 0), (30, 92, 0), 1.5, 1.5, "gray_light", sides=4)
    s.tube((30, 92, -26), (30, 92, 26), 1.2, 1.2, "charcoal", sides=4)
    s.box((-30, 74, -7), (-6, 79, 7), "black")
    s.tube(seat, (-18, 74, 0), 1.3, 1.3, "gray", sides=4)
    s.box((46, 66, -14), (74, 84, 14), "gray_light")
    s.box((48, 68, -12), (72, 84.2, 12), "charcoal")
    s.box((-64, 60, -13), (-30, 63, 13), "gray")
    return s


@model()
def denchu():
    s = Shape()
    s.lathe([(17, 0), (13, 800), (0, 804)], "gray_light", sides=6)
    for y, w in ((720, 90), (660, 70)):
        s.box((-w, y, -6), (w, y + 10, 6), "gray")
        for x in (-w + 6, 0, w - 6):
            s.lathe([(4, y + 10), (2.4, y + 26)], "white", sides=5, at=(x, 0))
    s.lathe([(32, 560), (32, 640), (0, 646)], "charcoal", sides=6, at=(0, 42))
    s.box((-22, 180, 13), (22, 230, 16), "yellow")
    return s


@model()
def curve_mirror():
    s = Shape()
    s.lathe([(5, 0), (4, 300), (0, 302)], "orange", sides=6)
    p, q = (0, 330, 7), (0, 330, 10)
    s.tube(p, q, 44, 44, "orange", sides=10)
    s.tube((0, 330, 10), (0, 330, 16), 39, 34, "sky", sides=10)
    s.box((-4, 280, 0), (4, 300, 7), "orange")
    return s


@model()
def cone():
    s = Shape()
    s.box((-20, 0, -20), (20, 4, 20), "charcoal")
    colors = ["red", "white", "red", "white", "red"]
    s.lathe([(14, 4), (10.8, 20), (8.2, 32), (6, 44), (3.5, 58), (1.6, 70)], lambda band, i: colors[band], sides=8)
    return s


@model()
def yubin_post():
    s = Shape()
    s.box((-22, 0, -22), (22, 5, 22), "charcoal")
    s.lathe([(20, 5), (22, 10), (22, 108), (20, 112), (0, 128)], lambda band, i: "red_dark" if band >= 2 else "red", sides=8)
    s.box((-14, 88, 21), (14, 94, 23.5), "charcoal")
    s.box((-11, 54, 21.5), (11, 74, 22.6), "white")
    return s


@model()
def jihanki():
    s = Shape()
    w, d, h = 50, 35, 183
    s.box((-w, 0, -d), (w, h, d), "red")
    s.box((-w + 5, 76, d), (w - 5, h - 10, d + .4), "white")
    colors = ["blue", "orange", "green_leaf", "yellow", "red", "sky", "teal", "pink"]
    for row in range(3):
        y = 86 + row * 30
        s.box((-w + 7, y - 2, d + .4), (w - 7, y - 1, d + 1), "gray")
        for col in range(8):
            s.lathe([(4, y), (4, y + 18), (2.6, y + 23)], colors[(row * 3 + col) % 8], sides=5, at=(-w + 12 + col * 10.8, d + .6))
    s.box((-w + 7, 52, d), (w - 30, 72, d + .6), "navy")
    s.box((w - 26, 52, d), (w - 8, 74, d + .6), "gray_light")
    s.box((-w + 12, 12, d), (w - 12, 32, d + .5), "black")
    return s


@model()
def akikan():
    s = Shape()
    s.lathe([(2.6, 0), (3.3, .8), (3.3, 10.4), (2.8, 12), (2.6, 12), (0, 11.6)], lambda band, i: "gray_light" if band in (0, 3, 4) else ("red" if i % 2 else "white"), sides=8)
    return s


@model()
def bench():
    s = Shape()
    for i in range(4):
        z = -18 + i * 11
        s.box((-75, 40, z), (75, 43, z + 8), "wood")
    for i in range(3):
        y = 52 + i * 11
        s.box((-75, y, -24), (75, y + 8, -21), "wood")
    for x in (-62, 62):
        s.box((x - 2.5, 0, -22), (x + 2.5, 40, 24), "charcoal")
        s.box((x - 2.5, 40, -26), (x + 2.5, 86, -21), "charcoal")
    return s


@model()
def suberidai():
    s = Shape()
    w = 32
    s.box((-90, 170, -w), (0, 176, w), "yellow")
    for x in (-86, -4):
        for z in (-w + 4, w - 4):
            s.tube((x, 0, z), (x, 240, z), 4, 4, "blue", sides=5)
    s.box((-92, 236, -w - 4), (2, 244, w + 4), "red")
    s.face([(-92, 244, -w - 4), (2, 244, -w - 4), (2, 244, w + 4), (-92, 244, w + 4)], "red")
    s.box((0, 168, -24), (6, 176, 24), "blue")
    # すべる面
    s.box((-4, 170, -24), (6, 180, -21), "orange")
    s.box((-4, 170, 21), (6, 180, 24), "orange")
    pts = [(0, 174), (120, 80), (190, 28), (250, 16)]
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        s.face([(x0, y0, -24), (x1, y1, -24), (x1, y1, 24), (x0, y0, 24)], "sky")
        s.face([(x0, y0 - 5, -24), (x0, y0 - 5, 24), (x1, y1 - 5, 24), (x1, y1 - 5, -24)], "blue")
        for z, c in ((-24, "orange"), (21, "orange")):
            s.face([(x0, y0 - 5, z), (x1, y1 - 5, z), (x1, y1 + 9, z), (x0, y0 + 9, z)], c)
            s.face([(x0, y0 - 5, z + 3), (x0, y0 + 9, z + 3), (x1, y1 + 9, z + 3), (x1, y1 - 5, z + 3)], c)
    for i in range(6):
        y = 22 + i * 26
        s.tube((-90 - 62 + i * 10, y, -20), (-90 - 62 + i * 10, y, 20), 2.4, 2.4, "gray_light", sides=4)
    for z in (-20, 20):
        s.tube((-160, 0, z), (-90, 176, z), 3, 3, "blue", sides=4)
    return s


@model()
def soccer_ball():
    s = Shape()
    s.ball((0, 11, 0), 11, lambda i: "black" if i % 5 == 0 else "white", level=2)
    return s


@model()
def kei_car():
    s = Shape()
    w, l = 74, 170
    s.box((-l, 22, -w), (l, 76, w), "white")
    s.box((-l + 8, 76, -w + 4), (l - 80, 140, w - 4), "navy")
    s.box((-l + 6, 138, -w + 3), (l - 78, 150, w - 3), "white")
    for x in (-l + 12, l - 92):
        for z in (-w + 6, w - 10):
            s.box((x, 76, z), (x + 10, 140, z + 4), "white")
    s.box((l - 2, 40, -60), (l + 2, 56, -38), "yellow")
    s.box((l - 2, 40, 38), (l + 2, 56, 60), "yellow")
    s.box((l - 2, 21, -w - 1.5), (l + 3, 34, w + 1.5), "charcoal")
    s.box((-l - 3, 21, -w - 1.5), (-l + 2, 34, w + 1.5), "charcoal")
    s.box((-l - 2, 44, -68), (-l + 2, 58, -46), "red")
    s.box((-l - 2, 44, 46), (-l + 2, 58, 68), "red")
    for x in (-100, 100):
        for z in (-w + 2, w - 2):
            wheel(s, x, z, 28, 28, 8, sides=8)
    return s


@model()
def shitsugaiki():
    s = Shape()
    s.box((-40, 6, -15), (40, 62, 15), "white")
    s.box((-36, 0, -13), (-28, 6, 13), "gray")
    s.box((28, 0, -13), (36, 6, 13), "gray")
    s.tube((-12, 34, 15), (-12, 34, 16), 23, 23, "charcoal", sides=10)
    s.tube((-12, 34, 16), (-12, 34, 16.6), 5, 5, "gray", sides=6)
    for i in range(3):
        y = 16 + i * 14
        s.box((16, y, 15), (34, y + 6, 15.5), "gray_light")
    return s


@model()
def neko():
    s = Shape()
    c = "orange_light"
    s.lathe([(9, 0), (12, 4), (10, 18), (6, 26)], c, sides=8)
    s.ball((0, 32, 2), 8.6, c, squash=.9, level=1)
    for x in (-1, 1):
        s.tube((x * 5, 37, 1.5), (x * 6, 46, 1), 3.6, .2, c, sides=3)
        s.ball((x * 3.2, 33.6, 9.6), 1, "green_dark", level=1)
        s.tube((x * 3.6, 18, 8), (x * 3.8, 0, 11), 2.2, 2, "white", sides=4)
    s.ball((0, 30.6, 10.4), 1.4, "pink", level=1)
    s.tube((0, 3, -10), (14, 2, -14), 2.2, 1.8, c, sides=4)
    s.tube((14, 2, -14), (19, 14, -12), 1.8, 1.2, "orange_dark", sides=4)
    return s


@model()
def my_house():
    # ステージ 1 の部屋がある家。赤い屋根と青いカーテンが目印
    s = Shape()
    w, d, h, top = 420, 340, 560, 780
    s.box((-w, 0, -d), (w, h, d), "cream")
    s.box((-w - 10, 0, -d - 10), (w + 10, 40, d + 10), "gray_light")
    s.box((-w - 6, 278, -d - 6), (w + 6, 288, d + 6), "wood")
    s.face([(-w - 40, h - 20, d + 50), (w + 40, h - 20, d + 50), (w + 40, top, 0), (-w - 40, top, 0)], "red")
    s.face([(w + 40, h - 20, -d - 50), (-w - 40, h - 20, -d - 50), (-w - 40, top, 0), (w + 40, top, 0)], "red_dark")
    s.face([(w, h, -d), (w, h, d), (w, top - 8, 0)], "cream")
    s.face([(-w, h, d), (-w, h, -d), (-w, top - 8, 0)], "cream")
    s.box((-60, 40, d), (60, 240, d + 6), "wood_dark")
    s.box((-90, 240, d), (90, 252, d + 70), "red_dark")
    for x, y, c in ((-250, 100, "sky"), (250, 100, "sky"), (-250, 360, "blue"), (0, 360, "sky"), (250, 360, "sky")):
        s.box((x - 76, y, d), (x + 76, y + 120, d + 4), "white")
        s.box((x - 66, y + 10, d + 4), (x + 66, y + 110, d + 6), c)
        s.box((x - 2, y + 10, d + 4), (x + 2, y + 110, d + 7), "white")
    s.box((200, h + 60, -120), (280, top + 10, -40), "wood_red")
    return s


@model()
def storage_case():
    # ベッド下の収納ケース。ふたの上は RoomRules.h の RoomCaseHeight (7cm)
    s = Shape()
    w, d, h = 20, 5, 7
    s.box((-w + .4, 0, -d + .4), (w - .4, h - 1, d - .4), "white")
    s.box((-w, h - 1, -d), (w, h, d), "white")
    s.box((-6, 2, d - .4), (6, 4, d), "gray_light")
    return s


def book_stack(steps, half_width, rise, depth):
    def build():
        # 大きな本を積んだ階段。原点が一番高い段の端で、+z へ低くなる
        s = Shape()
        colors = ["red", "blue", "yellow", "green_leaf", "purple", "orange", "teal", "pink"]
        k = 0
        for step in range(steps):
            z0, z1 = step * depth, (step + 1) * depth
            for level in range(steps - step):
                y0, y1 = level * rise, (level + 1) * rise
                c = colors[k % len(colors)]
                k += 1
                # 表紙で挟んだ白いページ。段ごとに幅を少しずらす
                hw = half_width - (k * 3 % 7) * .22
                front = z1 - (k % 3) * .18
                s.box((-hw + .4, y0 + .5, z0 + .4), (hw - .4, y1 - .5, front - .4), "white", thick=False)
                s.box((-hw, y0, z0), (hw, y0 + .5, front), c, thick=False)
                s.box((-hw, y1 - .5, z0), (hw, y1 - .02, front), c, thick=False)
        return s
    return build


add_model("book_stairs", book_stack(8, 41.67, 5.833, 10))
add_model("book_steps", book_stack(2, 9.17, 6.375, 10))


@model()
def toy_rail():
    # 机へ登るおもちゃのレール。原点が低い端で +x へ上がる (上面は RoomRules.h の坂と同じ)
    s = Shape()
    run, rise, w = 121.67, 72, 15
    y = lambda x: rise * x / run
    s.face([(0, 0, -w), (run, rise, -w), (run, rise, w), (0, 0, w)], "gray_light")
    for z, c in ((-w, "red"), (w, "red")):
        s.face([(0, 0, z), (run, 0, z), (run, rise, z)], "yellow")
        s.face([(0, 0, z), (run, rise, z), (run, 0, z)], "yellow")
    s.face([(run, 0, -w), (run, 0, w), (run, rise, w), (run, rise, -w)], "yellow")
    # 枕木とレール
    for i in range(14):
        x0 = 3 + i * 8.4
        x1 = x0 + 3.6
        s.face([(x0, y(x0) + .25, -w + .4), (x1, y(x1) + .25, -w + .4), (x1, y(x1) + .25, w - .4), (x0, y(x0) + .25, w - .4)], "wood")
    for z in (-w - .8, w + .8):
        s.tube((0, 1.6, z), (run, rise + 1.6, z), 1, 1, "red", sides=4)
    # 横の飾りの丸
    for x, c in ((60, "blue"), (82, "green_leaf"), (104, "orange")):
        for z in (-w - .4, w):
            s.tube((x, 16, z), (x, 16, z + .4), 8, 8, c, sides=8)
    return s


@model()
def ceiling_lamp():
    # 子ども部屋の丸いシーリングライト (y=0 が天井で下へ伸びる)
    s = Shape()
    s.lathe([(26, 0), (30, -4), (26, -8), (0, -9)], "white", sides=12)
    return s


@model()
def washitsu_lamp():
    # 和室の角ばったペンダントライト
    s = Shape()
    s.tube((0, 0, 0), (0, -42, 0), .6, .6, "charcoal", sides=4)
    s.box((-22, -66, -22), (22, -42, 22), "cream")
    for x in (-1, 1):
        for z in (-1, 1):
            s.box((x * 22 - 1, -68, z * 22 - 1), (x * 22 + 1, -40, z * 22 + 1), "wood_dark")
    s.box((-24, -42, -24), (24, -39, 24), "wood_dark")
    return s


@model()
def tire():
    s = Shape()
    s.lathe([(16, 0), (30, 0), (33, 5), (33, 17), (30, 22), (16, 22), (14, 17), (14, 5), (16, 0)], lambda band, i: "gray" if band >= 6 else ("charcoal" if i % 2 else "black"), sides=12)
    s.lathe([(14, 7), (0, 7)], "gray_light", sides=10)
    return s


# ---- ギミックの道具 (lowpoly_gimmick.py) と、ほかのステージのモデル (lowpoly_town.py) ------------------------
import lowpoly_gimmick  # noqa: E402,F401
import lowpoly_town  # noqa: E402,F401

main()
