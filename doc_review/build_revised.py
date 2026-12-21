#!/usr/bin/env python3
"""Build revised_document.md from body.json + rev/*.tsv and run quality checks."""
import glob, json, re, unicodedata

body = json.load(open('body.json'))
paras = json.load(open('paras.json'))

rev = {}
partial = {}  # P0005~ style: keep bold prefix up to fullwidth space, replace suffix with " — " + text
for path in sorted(glob.glob('rev/rev_*.tsv')):
    with open(path) as f:
        for ln, raw in enumerate(f, 1):
            raw = raw.rstrip('\n')
            if not raw:
                continue
            pid, text = raw.split('\t', 1)
            text = text.replace('\\n', '\n')
            if pid.endswith('~'):
                partial[pid[:-1]] = text
            else:
                rev[pid] = text

new_texts = {}
for p in paras:
    pid = p['id']
    if pid in partial:
        label = p['text'].split('\u3000', 1)[0]
        new_texts[pid] = f"{label}: {partial[pid]}"
    elif pid in rev:
        new_texts[pid] = rev[pid]
    else:
        new_texts[pid] = p['text']

# Render revised_document.md mirroring clean_document.md structure
HMAP = {
    'HEADING_1': '# ',
    'HEADING_2': '## ',
    'HEADING_3': '### ',
    'HEADING_4': '#### ',
    'HEADING_5': '##### ',
    'HEADING_6': '###### ',
}
idx = 0
md_lines = []


def next_text():
    global idx
    pid = f'P{idx:04d}'
    idx += 1
    return pid, new_texts[pid]


for el in body['content']:
    if 'paragraph' in el:
        pid, t = next_text()
        st = el['paragraph'].get('paragraphStyle', {}).get('namedStyleType', 'NORMAL_TEXT')
        is_bul = 'bullet' in el['paragraph']
        if not t and st == 'NORMAL_TEXT' and not is_bul:
            continue
        pref = HMAP.get(st, '- ' if is_bul else '')
        if '\n' in t and not pref:
            for sub in t.split('\n'):
                md_lines.append(sub)
        else:
            md_lines.append(pref + t)
    elif 'table' in el:
        rows = []
        for row in el['table']['tableRows']:
            r = []
            for cell in row['tableCells']:
                parts = []
                for c in cell['content']:
                    if 'paragraph' in c:
                        _, ct = next_text()
                        if ct != '':
                            parts.append(ct)
                r.append(' '.join(parts))
            rows.append(r)
        # Drop completely empty trailing row (e.g. T39 blank 15th row) in markdown preview? Keep table shape for fidelity, just render pipes
        md_lines.append('')
        md_lines.append('')
        if rows:
            ncol = len(rows[0])
            md_lines.append('| ' + ' | '.join(rows[0]) + ' |')
            md_lines.append('| ' + ' | '.join(['---'] * ncol) + ' |')
            for r in rows[1:]:
                if any(x != '' for x in r) or ncol <= 4:
                    md_lines.append('| ' + ' | '.join(r) + ' |')
        md_lines.append('')
        md_lines.append('')

assert idx == len(paras), (idx, len(paras))
full_md = '\n'.join(md_lines) + '\n'
with open('revised_document.md', 'w') as f:
    f.write(full_md)

json.dump(new_texts, open('revised_paras.json', 'w'), ensure_ascii=False, indent=1)

print(f'Wrote revised_document.md: {len(md_lines)} lines, {len(full_md)} bytes; revised {len(rev)+len(partial)} / {len(paras)} paragraphs')

# --- LINT CHECKS ---
# 1. Polite / informal endings remaining anywhere
polite_pat = re.compile(r'([가-힣]+(?:해요|예요|이에요|세요|까요|나요|가요|어요|아요|네요|군요|볼게요|할게요|부탁해요|봐요|둬요|돼요|줘요|래요|데요))(?=[.?!,\s\)]|$)')
hits = []
for p in paras:
    pid = p['id']
    t = new_texts[pid]
    m = polite_pat.findall(t)
    if m:
        hits.append((pid, m, t[:90]))
print(f'[Check 1] Polite/해요체 endings remaining: {len(hits)}')
for h in hits[:30]:
    print('  ', h)

# 2. Banned / ununified terms
banned = ['대기열', '전이표', '자리 평균', '기본 도시', '돌연변이 시험', '동률', '해 볼게요', '부를게요', '몸풀기', '손해를 봐', '한참 작아서', '통째로', '끝까지 돌리', '한 실험에서', '오른쪽으로 밀면']
for b in banned:
    locs = [p['id'] for p in paras if b in new_texts[p['id']]]
    if locs:
        print(f'[Check 2] Term "{b}" still in: {locs}')

# 3. Unexpected Unicode scripts
weird = []
for p in paras:
    t = new_texts[p['id']]
    for ch in t:
        if ord(ch) < 128:
            continue
        if '\uac00' <= ch <= '\ud7a3' or ch == '\u3000':
            continue
        cat = unicodedata.name(ch, '')
        if not any(k in cat for k in ('HANGUL', 'SUPERSCRIPT', 'SUBSCRIPT', 'MULTIPLICATION', 'DIVISION',
                                       'MINUS', 'FLOOR', 'CEILING', 'RIGHT SINGLE', 'LEFT SINGLE',
                                       'LEFT DOUBLE', 'RIGHT DOUBLE', 'BLACK STAR', 'WHITE STAR',
                                       'MIDDLE DOT', 'HORIZONTAL ELLIPSIS', 'EM DASH', 'EN DASH',
                                       'LESS-THAN', 'GREATER-THAN', 'GREEK', 'SQUARE ROOT', 'N-ARY',
                                       'ALMOST EQUAL', 'DEGREE', 'LEFTWARDS', 'RIGHTWARDS',
                                       'LEFT RIGHT ARROW', 'CORNER BRACKET', 'WHITE CORNER BRACKET')):
            weird.append((p['id'], ch, hex(ord(ch)), cat))
print(f'[Check 3] Unusual Unicode chars: {len(weird)}')
for w in weird[:20]:
    print('  ', w)
