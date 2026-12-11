"""Check that every first-party class / struct definition has a class comment.

確認課題 03_01 (クラスコメント) の決まり: 自作のクラスと構造体の定義のすぐ上の行に、
何をするクラスかを書いたコメント (// か /* */) を置く。template<...> と requires の行はその間に挟んでよい。

対象は git が管理する Engine/ Game/ tests/ scripts/ の .h .hpp .cpp .inl (Engine/ThirdParty は除く)。
前方宣言・enum class・関数の引数の中の struct は数えない。
コメントの無い定義があれば一覧を出して 1 で終わる。

    python scripts/build/check_class_comments.py          # 確認する
    python scripts/build/check_class_comments.py --summary  # 数だけ出す
"""

import argparse
import re
import subprocess
import sys

ROOTS = ['Engine', 'Game', 'tests', 'scripts']
EXTENSIONS = ('.h', '.hpp', '.cpp', '.inl')
EXCLUDED = ('Engine/ThirdParty/',)
DEFINITION = re.compile(
    r'^\s*(?:template\s*<.*>\s*)?(class|struct)\s+(?:\[\[[^\]]*\]\]\s*)?(?:alignas\([^)]*\)\s*)?'
    r'([A-Za-z_]\w*)\b(?!\s*;)([^;]*)$')
TEMPLATE = re.compile(r'^\s*(template\s*<|requires\b)')


def source_files():
    out = subprocess.check_output(['git', 'ls-files', *ROOTS], text=True, encoding='utf-8')
    for path in out.splitlines():
        if path.endswith(EXTENSIONS) and not path.startswith(EXCLUDED):
            yield path


def definitions(path):
    """Yield (line number, kind, name, has comment) for each class / struct definition."""
    with open(path, encoding='utf-8-sig') as file:
        lines = file.read().split('\n')
    for i, line in enumerate(lines):
        stripped = line.strip()
        if stripped.startswith(('//', '*')) or 'enum ' in stripped or 'friend ' in stripped:
            continue
        match = DEFINITION.match(line)
        if not match:
            continue
        rest = match.group(3)
        # 定義か (同じ行か続く数行に { があり、その前に ; が無い)
        j, text = i, rest
        while '{' not in text and ';' not in text and j + 1 < len(lines) and j - i < 4:
            j += 1
            text += lines[j]
        if '{' not in text or (';' in text and text.index(';') < text.index('{')):
            continue
        # 関数の戻り値や引数の中の struct (例: struct X* f(...)) は除く
        head = rest.split('{')[0]
        if '(' in head and ':' not in head.split('(')[0]:
            continue
        k = i - 1
        while k >= 0 and TEMPLATE.match(lines[k]):
            k -= 1
        previous = lines[k].strip() if k >= 0 else ''
        # マクロの中では /* ... */ \ の形で書く
        has_comment = previous.startswith('//') or re.search(r'\*/\s*\\?$', previous) is not None
        yield i + 1, match.group(1), match.group(2), has_comment


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--summary', action='store_true', help='print only the counts')
    args = parser.parse_args()
    sys.stdout.reconfigure(encoding='utf-8')
    total = 0
    missing = []
    for path in source_files():
        for line, kind, name, has_comment in definitions(path):
            total += 1
            if not has_comment:
                missing.append(f'{path}:{line}: {kind} {name} has no class comment')
    if not args.summary:
        for entry in missing:
            print(entry)
    print(f'class comments: {total - len(missing)} / {total} definitions')
    return 1 if missing else 0


if __name__ == '__main__':
    sys.exit(main())
