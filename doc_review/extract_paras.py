#!/usr/bin/env python3
"""Extract every paragraph (body + table cells) from body.json.

Outputs:
  paras.json  : list of {id, where, style, text, runs:[{text, style}]}
  paras.txt   : one line per paragraph "ID<TAB>text" for editing
"""
import json, sys

b = json.load(open('body.json'))
out = []


def para_rec(p, where):
    runs = []
    for e in p['paragraph'].get('elements', []):
        tr = e.get('textRun')
        if tr:
            runs.append({'text': tr['content'], 'style': tr.get('textStyle', {})})
    text = ''.join(r['text'] for r in runs)
    if text.endswith('\n'):
        text = text[:-1]
    st = p['paragraph'].get('paragraphStyle', {})
    out.append({
        'id': f'P{len(out):04d}',
        'where': where,
        'style': st.get('namedStyleType'),
        'bullet': 'bullet' in p['paragraph'],
        'start': p.get('startIndex'),
        'text': text,
        'nruns': len(runs),
        'run_styles': sorted({json.dumps({k: v for k, v in r['style'].items()
                                           if k in ('bold', 'italic', 'foregroundColor', 'weightedFontFamily', 'fontSize')},
                                          sort_keys=True) for r in runs if r['text'].strip()}),
    })


tcount = 0
for el in b['content']:
    if 'paragraph' in el:
        para_rec(el, 'body')
    elif 'table' in el:
        for ri, row in enumerate(el['table']['tableRows']):
            for ci, cell in enumerate(row['tableCells']):
                for c in cell['content']:
                    if 'paragraph' in c:
                        para_rec(c, f'T{tcount}.{ri}.{ci}')
        tcount += 1

json.dump(out, open('paras.json', 'w'), ensure_ascii=False, indent=0)
with open('paras.txt', 'w') as f:
    for p in out:
        f.write(f"{p['id']}\t{p['text']}\n")

multi = [p for p in out if len(p['run_styles']) > 1]
print('paragraphs', len(out), 'tables', tcount, 'mixed-style paragraphs', len(multi))
for p in multi[:40]:
    print(p['id'], p['where'], p['style'], p['text'][:60], p['run_styles'])
