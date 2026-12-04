# lowpoly_town_parts.py
# 坂の町 (lowpoly_town.py・lowpoly_town_big.py) のモデルで共通に使う部品 (板・屋根・窓・木など)。
import math

from lowpoly_core import Shape, circle, model, prism, rot, rounded_rect, set_group, wheel  # noqa: F401


# ---- 共通の部品 ----------------------------------------------------------------------------------
def bx(s, a, b, color, thick=True):
    """2 つの角から箱を作る (角の順番は問わない)"""
    s.box(tuple(min(a[i], b[i]) for i in range(3)), tuple(max(a[i], b[i]) for i in range(3)), color, thick)


def plate(s, pts, t, color, side=None):
    """上の面 pts を下へ t だけ押し出した板 (屋根・ひさし)"""
    top = [tuple(p) for p in pts]
    bot = [(x, y - t, z) for x, y, z in top]
    s.loft([bot, top], side or color)
    s.cap(top, color)
    s.cap(bot, side or color)


def merge(dst, src, swap=False, at=(0, 0, 0)):
    """別に作った形を足す。swap で x と z を入れ替える (x の向きに作った物を z の向きにする)"""
    for f, uv in zip(src.faces, src.uvs):
        pts = [src.verts[i] for i in f]
        if swap:
            pts = [(z, y, x) for x, y, z in pts]
        dst.face([(x + at[0], y + at[1], z + at[2]) for x, y, z in pts], None, uv=uv)


def gable(s, hw, hd, h, ridge, over, color, wall, t=6, side="wood_old"):
    """切妻の屋根 (棟は x の向き)。壁の上 h から棟 ridge へ上がり、軒を over だけ出す。両端の三角の壁と棟も作る"""
    slope = (ridge - h) / hd
    e = h - slope * over
    W = hw + over
    plate(s, [(-W, e, hd + over), (W, e, hd + over), (W, ridge, 0), (-W, ridge, 0)], t, color, side)
    plate(s, [(W, e, -hd - over), (-W, e, -hd - over), (-W, ridge, 0), (W, ridge, 0)], t, color, side)
    s.face([(hw, h, -hd), (hw, h, hd), (hw, ridge - t, 0)], wall)
    s.face([(-hw, h, hd), (-hw, h, -hd), (-hw, ridge - t, 0)], wall)
    s.tube((-W, ridge + t * .3, 0), (W, ridge + t * .3, 0), t * 1.3, t * 1.3, color, sides=4)


def hip(s, hw, hd, h, rise, over, color, t=6, side="wood_old"):
    """寄棟の屋根 (4 面。棟は x の向き)"""
    W, D = hw + over, hd + over
    e = h - rise / hd * over
    top = h + rise
    r = max(W - D, W * .12)
    plate(s, [(-W, e, D), (W, e, D), (r, top, 0), (-r, top, 0)], t, color, side)
    plate(s, [(W, e, -D), (-W, e, -D), (-r, top, 0), (r, top, 0)], t, color, side)
    plate(s, [(W, e, D), (W, e, -D), (r, top, 0)], t, color, side)
    plate(s, [(-W, e, -D), (-W, e, D), (-r, top, 0)], t, color, side)
    s.tube((-r, top + t * .3, 0), (r, top + t * .3, 0), t * 1.3, t * 1.3, color, sides=4)


def window(s, face, u, y, w, h, glass="glass", frame="white", bars=1):
    """壁の外の面に窓を貼る。face は (軸 "x" か "z", 壁の位置, 外の向き ±1)、u は壁に沿う中心、y は下の端"""
    axis, pos, out = face

    def put(u0, u1, y0, y1, d0, d1, c):
        if axis == "z":
            bx(s, (u0, y0, pos + out * d0), (u1, y1, pos + out * d1), c, thick=False)
        else:
            bx(s, (pos + out * d0, y0, u0), (pos + out * d1, y1, u1), c, thick=False)
    # 枠は窓のまわりの 4 本の帯にして、ガラスと重ねない (重なると遠くでちらつく)。ガラスは枠と桟より 3cm 奥
    put(u - w / 2 - 3, u + w / 2 + 3, y - 3, y, 0, 5.5, frame)
    put(u - w / 2 - 3, u + w / 2 + 3, y + h, y + h + 3, 0, 5.5, frame)
    put(u - w / 2 - 3, u - w / 2, y, y + h, 0, 5.5, frame)
    put(u + w / 2, u + w / 2 + 3, y, y + h, 0, 5.5, frame)
    put(u - w / 2, u + w / 2, y, y + h, 0, 2.5, glass)
    for k in range(1, bars + 1):
        m = u - w / 2 + w * k / (bars + 1)
        put(m - 1.2, m + 1.2, y, y + h, 0, 5.5, frame)


def crown(s, x, y, z, r, color, squash=1.0, level=1):
    s.ball((x, y, z), r, color, squash=squash, level=level)


def leafy(a="green_leaf", b="green_dark"):
    return lambda i: b if i % 3 == 0 else a


def tree_on(s, trunk, crowns, leaf, branches=(), fruit=None, bark="bark"):
    """幹 (lathe の輪郭)・枝 (始点, 終点, 太さ)・葉の塊 (x, y, z, 半径) から木を作る。fruit は (色, 半径, 数)"""
    s.lathe(trunk, bark, sides=7)
    for a, b, r in branches:
        s.tube(a, b, r, r * .6, bark, sides=5)
    for x, y, z, r in crowns:
        crown(s, x, y, z, r, leaf)
    if fruit:
        color, fr, count = fruit
        for k in range(count):
            x, y, z, r = crowns[k % len(crowns)]
            a, b = k * 2.4, .2 + (k * 1.3) % 1.1
            s.ball((x + r * .92 * math.cos(a) * math.cos(b), y + r * .92 * math.sin(b), z + r * .92 * math.sin(a) * math.cos(b)), fr, color, level=1)
