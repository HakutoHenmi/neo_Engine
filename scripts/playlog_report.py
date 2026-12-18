# playlog_report.py
# プレイ記録 (DevourPlayLog.cpp が書く JSON) を日ごとにまとめて表示する。読むだけで、記録は書きかえない。
#   python scripts/playlog_report.py                  … 今日の分
#   python scripts/playlog_report.py 20261215         … その日の分 (202612 のように途中まででもよい)
#   python scripts/playlog_report.py 20261215 --dir X … 別の PC から持ってきた playlogs フォルダを読む
# version 1 (2026-12-15 の途中まで) の記録には、門・本当のフレームの長さ・チャレンジの結果が無いので「-」と出す。
import argparse
import datetime
import json
import os
import sys
from collections import Counter
from pathlib import Path

sys.stdout.reconfigure(encoding="utf-8")
parser = argparse.ArgumentParser(description="プレイ記録のまとめ")
parser.add_argument("day", nargs="?", default=datetime.date.today().strftime("%Y%m%d"))
parser.add_argument("--dir", type=Path, default=Path(os.environ.get("LOCALAPPDATA", ".")) / "LiquidTime" / "playlogs")
args = parser.parse_args()

logs = []
for path in sorted(args.dir.glob(args.day + "*.json")):
    try:
        logs.append(json.loads(path.read_text(encoding="utf-8")))
    except (OSError, ValueError) as error:
        print(f"読めない記録: {path.name} ({error})")
if not logs:
    sys.exit(f"{args.dir} に {args.day} の記録がありません")


def hitch_text(frames):
    if not frames:
        return "引っかかり -"
    text = f"引っかかり 100ms以上 {frames['over100']}回 (最大 {frames['worstMs']:.0f}ms)"
    worst = sorted(frames["hitches"], key=lambda h: -h["ms"])[:3]
    return text + "".join(f" {h['t']:.0f}秒:{h['ms']:.0f}ms" for h in worst)


finished, exits, ranks, tries = 0, Counter(), Counter(), []
for d in logs:
    print(f"== {d['stamp']} {d['stage']}  起動 {d.get('session', '-')} の {d.get('play', '-')} 回目")
    if "result" in d:
        done = d["result"] != "playing"
        goal = d.get("nextGoalCm", -1)
        print(f"  吸収: {'途中でやめた' if not done else d.get('exitBy') or d['result']}  ランク {d['rank']}  {d['finalCm']:.1f}cm"
              + (f" (次の目標まで {goal - d['finalCm']:.1f}cm)" if goal > 0 else "")
              + f"  残り {d['left']:.0f}秒  飲んだ数 {d['eaten']}/{d['total']}")
        if d["version"] >= 2:
            print(f"  門: 開いた {d['materialsReady']:.0f}秒  確認の窓 {d['gateAsks']}回 (残った {d['gateStays']}回)"
                  f"  説明などで時計が止まっていた {d['paused']:.0f}秒")
        print("  " + hitch_text(d.get("frames")))
        if done:
            finished += 1
            exits[d["stage"], d.get("exitBy") or d["result"]] += 1
            ranks[d["stage"], d["rank"]] += 1
    for t in d.get("challenge", {}).get("tries", []):
        tries.append(t)
        state = "" if t.get("result", "finished") == "finished" else f" (途中でやめた: {t['phase']})"
        print(f"  チャレンジ {t['try']} 回目{state}: 最大コンボ {t['maxCombo']}"
              f"  武器 {t.get('weapon', {}).get('name') or '-'} ({t['craftTime']:.0f}秒で作った)")
        if "blocks" in t:
            b = t["blocks"]
            print(f"    積み木 {b['broken']}個 (金 {b['gold']})  山のランク {b['pileRank']}  "
                  + ("月にとどいた" if b["moon"] else f"月まであと {b['toMoon']}個"))
        print("    " + hitch_text(t["frames"]))

print(f"\n記録 {len(logs)}件、吸収を最後まで遊んだ {finished}件")
for title, counts in (("終わり方", exits), ("吸収のランク", ranks)):
    print(f"{title}: " + "  ".join(f"{stage} {name} {n}回" for (stage, name), n in sorted(counts.items())))
broken = sorted(t["blocks"]["broken"] for t in tries if t.get("result", "finished") == "finished" and "blocks" in t)
if broken:
    moons = sum(t["blocks"]["moon"] for t in tries if "blocks" in t and t.get("result", "finished") == "finished")
    print(f"こわした積み木: 最少 {broken[0]}  真ん中 {broken[len(broken) // 2]}  最多 {broken[-1]}  月にとどいた {moons}/{len(broken)}回")
