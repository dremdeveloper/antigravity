#!/usr/bin/env python3
"""Generate in-place Google Docs batch operations (descending UTF-16 index order)
so every paragraph style, heading, bullet, table cell, font, and color is preserved."""
import json

TAB_ID = 't.0'
body = json.load(open('body.json'))
nt = json.load(open('revised_paras.json'))

p_nodes = []
for el in body['content']:
    if 'paragraph' in el:
        p_nodes.append(el)
    elif 'table' in el:
        for r in el['table']['tableRows']:
            for c in r['tableCells']:
                for x in c['content']:
                    if 'paragraph' in x:
                        p_nodes.append(x)


def u16len(s: str) -> int:
    return len(s.encode('utf-16-le')) // 2


requests = []
changed = 0

# Iterate in strictly descending paragraph order (which is strictly descending startIndex)
prev_start = 10**12
for i in range(len(p_nodes) - 1, -1, -1):
    pid = f'P{i:04d}'
    node = p_nodes[i]
    s = node['startIndex']
    e = node['endIndex']
    assert s < prev_start, (pid, s, prev_start)
    prev_start = s

    runs = [el['textRun']['content'] for el in node['paragraph'].get('elements', []) if 'textRun' in el]
    old_full = ''.join(runs)
    assert old_full.endswith('\n'), (pid, old_full)
    old_text = old_full[:-1]
    assert s + u16len(old_full) == e, (pid, s, e, u16len(old_full))

    new_text = nt[pid]
    if new_text == old_text:
        continue
    changed += 1

    # Special case: P0005, P0006, P0007 preserve bold 3-char prefix ("검증형", "예측형", "검토형")
    if pid in ('P0005', 'P0006', 'P0007'):
        prefix = old_text[:3]
        assert new_text.startswith(prefix), (pid, prefix, new_text)
        ins_pos = s + u16len(prefix)
        new_tail = new_text[len(prefix):]
        old_tail_len = (e - 1) - ins_pos
        new_tail_len = u16len(new_tail)
        requests.append({
            'insertText': {
                'location': {'index': ins_pos, 'tabId': TAB_ID},
                'text': new_tail,
            }
        })
        if old_tail_len > 0:
            requests.append({
                'deleteContentRange': {
                    'range': {
                        'startIndex': ins_pos + new_tail_len,
                        'endIndex': ins_pos + new_tail_len + old_tail_len,
                        'tabId': TAB_ID,
                    }
                }
            })
        continue

    old_len = (e - 1) - s
    new_len = u16len(new_text)
    if new_len == 0:
        if old_len > 0:
            requests.append({
                'deleteContentRange': {
                    'range': {'startIndex': s, 'endIndex': e - 1, 'tabId': TAB_ID}
                }
            })
    elif old_len == 0:
        requests.append({
            'insertText': {
                'location': {'index': s, 'tabId': TAB_ID},
                'text': new_text,
            }
        })
    else:
        # Insert at s first so new_text inherits the exact textStyle at index s, then delete shifted old text
        requests.append({
            'insertText': {
                'location': {'index': s, 'tabId': TAB_ID},
                'text': new_text,
            }
        })
        requests.append({
            'deleteContentRange': {
                'range': {
                    'startIndex': s + new_len,
                    'endIndex': s + new_len + old_len,
                    'tabId': TAB_ID,
                }
            }
        })

batch = [{'op': 'raw', 'raw_request': req} for req in requests]
json.dump(batch, open('gdocs_inplace_ops.json', 'w'), ensure_ascii=False, indent=1)
print(f'Prepared {len(batch)} raw_request ops across {changed} modified paragraphs -> gdocs_inplace_ops.json')
