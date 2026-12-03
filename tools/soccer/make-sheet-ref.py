#!/usr/bin/env python3
"""指示書の登録ページ（web/account/soccer-sheet.js）の「書き方リファレンス」の元データ web/account/soccer-sheet-ref-data.js を作る。
元は docs/soccer-script.md（行の種類・条件・行動・持ち場の項目・向きの語・書き方の決まり・例）と
docs/soccer-default-scripts.md（読み方の早見）。表の「書き方」「意味」は docs の文をそのまま写す（食い違わないように）。
クリックで入力欄へ入れる「例」だけは、このスクリプトの中（INSERT_*）に持つ。
docs を直したら、作り直す（python3 tools/soccer/make-sheet-ref.py）。
作り直さずに docs だけ直してあるかは `python3 tools/soccer/make-sheet-ref.py --check` で確かめる（tests/server/test_soccer_sheet_ui.js も呼ぶ）。"""
import json, os, re, sys
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
OUT = os.path.join(root, 'web', 'account', 'soccer-sheet-ref-data.js')

def read(name):
    return open(os.path.join(root, 'docs', name), encoding='utf-8').read()

def cells(line):
    return [c.strip() for c in line.strip().strip('|').split('|')]

def table_after(md, marker):
    """marker を含む行より後の最初の表の行（見出しと区切りを除く）を、セルの配列で返す"""
    lines = md.split('\n')
    i = next(k for k, ln in enumerate(lines) if marker in ln)
    while not lines[i].startswith('|'):
        i += 1
    rows = []
    while i < len(lines) and lines[i].startswith('|'):
        rows.append(cells(lines[i]))
        i += 1
    return rows[2:]

def unq(s):
    """先頭と末尾の `` を外す"""
    return re.sub(r'^`(.*)`$', r'\1', s.strip())

# ---- クリックで入れる例（{役割} は編集中のスクリプトの役割名・{持ち場} は持ち場名に置き換わる） ----
INSERT_LINE = {
    '作戦': ('作戦 押し継ぎ型', 'block'),
    '説明': ('説明 追い手が押して守りが残る', 'block'),
    '番号': ('番号 7', 'block'),
    '役割': ('役割 追い手 受け手 守り', 'block'),
    '持ち場': ('持ち場 追い手 距離 4 行 65', 'block'),
    '数': ('数 余白 3', 'block'),
    'ルール': ('ルール 通常\n  いつでも\n    {役割} は 回り込んで押す', 'block'),
    '条件の行（1 つだけ）': ('  もし ボールが自陣 かつ 押したのは敵 なら', 'block'),
    '行動の行（役割ごと）': ('    {役割} は 回り込んで押す', 'block'),
}
INSERT_RULE = {'コメント': ('# メモ（ここは動きに関係しません）', 'block'), '否定': ('でない', 'word')}
INSERT_PARAM = {'距離': '距離 4', '行': '行 65', 'GX': 'GX 3', 'GY': 'GY 3', '向き': '向き ゴール方向', '押す向き': '押す向き ゴール方向',
                '先': '先 -3', '横ずれ': '横ずれ 0', '上限': '上限 5', '余裕': '余裕 1', '歩く順': '歩く順 1'}
EXAMPLE_RULES = ['膠着で押し手を引く', '敵が押している自陣', '敵陣の壁際で押し継ぎ', '負けていて残りわずか', '通常']

def cond_insert(form):
    s = form
    s = s.replace('持ち場名', '{持ち場}').replace('役割名', '{役割}')
    s = re.sub(r'○秒', '60秒', s)
    s = re.sub(r'○ミリ秒', '800ミリ秒', s)
    s = re.sub(r'○点', '1点', s)
    s = re.sub(r'○マス', '2マス', s)
    return s

def build():
    sc = read('soccer-script.md')
    ds = read('soccer-default-scripts.md')
    ref = {}
    # 行の種類
    lines = []
    for r in table_after(sc, '| 行頭の語 |'):
        key = unq(r[0])
        ins, mode = INSERT_LINE[key]
        lines.append({'key': key, 'form': unq(r[1]) if r[1].count('`') == 2 else r[1].replace('`', ''), 'mean': r[2], 'insert': ins, 'mode': mode})
    for r in table_after(sc, '| 行 | 書き方 | 意味 |'):
        ins, mode = INSERT_LINE[r[0]]
        lines.append({'key': r[0], 'form': r[1].replace('`', ''), 'mean': r[2], 'insert': ins, 'mode': mode})
    ref['lines'] = lines
    # 書き方の決まり
    rules = []
    sec = sc.split('### 書き方の決まり')[1].split('\n## ')[0]
    for m in re.finditer(r'^- \*\*(.+?)\*\*(.*)$', sec, re.M):
        name, rest = m.group(1), m.group(2)
        e = {'key': name, 'mean': rest.lstrip('：').strip()}
        for k, (ins, mode) in INSERT_RULE.items():
            if name.startswith(k):
                e['insert'], e['mode'] = ins, mode
        rules.append(e)
    ref['rules'] = rules
    # 条件
    conds = []
    for r in table_after(sc, '### 条件（`もし` の行に書く）'):
        form = unq(r[0])
        conds.append({'form': form, 'mean': r[1], 'insert': cond_insert(form)})
    ref['conds'] = conds
    # 行動
    acts = []
    for r in table_after(sc, '### 行動（役割ごとの行に書く）'):
        req = r[0].rstrip().endswith('*')
        forms = [f.strip() for f in r[0].rstrip('* ').replace('`', '').split(' / ')]
        last = forms[-1].replace('持ち場の名前', '{持ち場}')
        acts.append({'form': ' / '.join(forms), 'required': req, 'mean': r[1], 'insert': '    {役割} は ' + last})
    ref['acts'] = acts
    # 持ち場の項目
    params = []
    for r in table_after(sc, '### 持ち場の項目'):
        k = unq(r[0])
        params.append({'form': k, 'mean': r[1], 'range': r[2], 'insert': INSERT_PARAM[k]})
    ref['params'] = params
    # 向きの語
    dirs = []
    for r in table_after(sc, '**向きの語**'):
        dirs.append({'form': unq(r[0]), 'num': r[1], 'mean': r[2], 'insert': unq(r[0])})
    ref['dirs'] = dirs
    # 用語（読み方の早見）
    terms = []
    sec = ds.split('## 読み方の早見')[1].split('\n## ')[0]
    for m in re.finditer(r'^- \*\*(.+?)\*\*：?(.*)$', sec, re.M):
        terms.append({'key': m.group(1), 'mean': m.group(2).strip()})
    for m in re.finditer(r'^- (選手 3 人は.*)$', sec, re.M):
        terms.append({'key': '選手 3 人', 'mean': m.group(1)})
    ref['terms'] = terms
    # 例（ルールのまとまり）
    exs = []
    for blk in re.findall(r'```script\n(.*?)```', sc, re.S):
        for m in re.finditer(r'^ルール (.+)\n((?:[ \t]+.*\n)+)', blk, re.M):
            if m.group(1).strip().strip('"') in EXAMPLE_RULES and not any(e['name'] == m.group(1).strip().strip('"') for e in exs):
                exs.append({'name': m.group(1).strip().strip('"'), 'insert': ('ルール ' + m.group(1).strip() + '\n' + m.group(2)).rstrip('\n')})
    exs.sort(key=lambda e: EXAMPLE_RULES.index(e['name']))
    ref['examples'] = exs
    # 制限
    lim = sc.split('## 制限')[1].split('\n## ')[0]
    ref['limits'] = [re.sub(r'\*\*|`', '', ln[2:]) for ln in lim.strip().split('\n') if ln.startswith('- ')]
    ref['aiPrompt'] = build_ai_prompt(sc, ref)
    return ref

def plain(s):
    return re.sub(r'\*\*|`', '', s)

def build_ai_prompt(sc, ref):
    """登録ページの「AIに頼む用の文章をコピー」で渡す依頼文。上で読んだ docs の表・文だけから作る（docs と食い違わない）。
    例は docs/soccer-script.md の「例 1」「例 3」のスクリプトをそのまま使う。"""
    def example(title_marker):
        sec = sc.split(title_marker)[1]
        return re.search(r'```script\n(.*?)```', sec, re.S).group(1).rstrip('\n')
    out = []
    out.append('あなたは、サッカーゲーム SBO2003 のNPC用「指示書スクリプト」を書くアシスタントです。')
    out.append('下の【書式】【条件】【行動】【持ち場の項目】【向きの語】【用語】【制限】と【例】だけを使って、'
               '一番下の【作りたい動き】を実現するスクリプトを書いてください。')
    out.append('スクリプトは、選手 3 人以内のチームの動かし方（条件 → 行動のルールの表）を日本語に近い書き方で書いたものです。'
               'プログラムではなく、ここに書いてある語しか使えません。')
    out.append('')
    out.append('【書式】')
    for e in ref['lines']:
        out.append('- ' + plain(e['key']) + '：' + plain(e['form']) + '　… ' + plain(e['mean']))
    for e in ref['rules']:
        out.append('- ' + plain(e['key']) + ('' if e['mean'][:1] in '（。は' else '：') + plain(e['mean']))
    out.append('')
    out.append('【条件】（「もし」の行に、かつ でつないで書く。○ には数が入る）')
    for e in ref['conds']:
        out.append('- ' + e['form'] + '　… ' + plain(e['mean']))
    out.append('')
    out.append('【行動】（役割ごとの行に書く。* は持ち場の名前が必須）')
    for e in ref['acts']:
        out.append('- ' + e['form'] + ('（*）' if e['required'] else '') + '　… ' + plain(e['mean']))
    out.append('')
    out.append('【持ち場の項目】（「持ち場 名前 項目 数 項目 数 …」）')
    for e in ref['params']:
        out.append('- ' + e['form'] + '　… ' + plain(e['mean']) + '（' + plain(e['range']) + '）')
    out.append('')
    out.append('【向きの語】（「向き」「押す向き」の値）')
    for e in ref['dirs']:
        out.append('- ' + e['form'] + '（' + e['num'] + '）… ' + plain(e['mean']))
    out.append('')
    out.append('【用語】')
    for e in ref['terms']:
        out.append('- ' + plain(e['key']) + '：' + plain(e['mean']) if e['key'] != '選手 3 人' else '- ' + plain(e['mean']))
    out.append('')
    out.append('【制限】')
    for ln in ref['limits']:
        out.append('- ' + ln)
    out.append('')
    out.append('【例 1：押し継ぎ型】')
    out.append(example('### 例 1'))
    out.append('')
    out.append('【例 2：条件の否定・時間と点差・名前の引用】')
    out.append(example('### 例 3'))
    out.append('')
    out.append('【出力のルール】')
    out.append('- スクリプトだけを、1 つのコードブロックに入れて出してください。前置き・説明は要りません（試し場で試した時だけ、コードブロックの後ろに、直した点と試合の結果を 1〜2 行で添えてかまいません）。')
    out.append('- 上の【条件】【行動】【持ち場の項目】【向きの語】に無い語は、使わないでください（作らないでください）。数は整数です。')
    out.append('- 位置を使う条件・行動で使う持ち場の名前は、必ず「持ち場」の行で先に決めてください。')
    out.append('- 最後のルールは「いつでも」にしてください。ルールは 32 個まで、1 つのルールの条件は 8 個までです。')
    out.append('- 変換後の作戦表が 8192 バイト以内、スクリプトが 24576 バイト（24 KB）・1000 行以内に収まるようにしてください。長くなりすぎる時は、ルールや持ち場を減らしてください。')
    out.append('- 作りたい動きに足りない点・あいまいな点があっても質問せず、いちばん素直な解釈で書いてください。')
    out.append('')
    out.extend(lab_prompt(sc))
    out.append('【元のスクリプト】（改善したい時はここに貼る。新しく作る時は「なし」のままで。「なし」でなければ、これを出発点に【作りたい動き】のとおり直してください）')
    out.append('なし')
    out.append('')
    out.append('【作りたい動き】')
    out.append('ここに書いてください')
    return '\n'.join(out) + '\n'

LAB_ORIGIN = 'https://（サーバーのアドレス）'
LAB_ORIGIN_VAR = '{{LAB_ORIGIN}}'   # 登録ページが、開いているサーバーのアドレスに置き換える（soccer-sheet-ref.js）

def subsection(sc, title):
    """docs/soccer-script.md の「### title」の本文（次の見出しまで）"""
    return sc.split('### ' + title + '\n')[1].split('\n##')[0]

def lab_prompt(sc):
    """依頼文の【試し場】：docs/soccer-script.md の「AIで改善ループを回す」の表・流れ・curl 例・制限・サマリの読み方をそのまま使う。
    サーバーのアドレスは {{LAB_ORIGIN}}（ページが実際のアドレスに置き換える）。"""
    sec = sc.split('## AIで改善ループを回す\n')[1].split('\n## ')[0]
    def bullets(text):
        res, cur = [], None
        for ln in text.split('\n'):
            if ln.startswith('- ') or re.match(r'^\d+\. ', ln):
                cur = plain(ln)
                res.append(cur)
        return res
    out = []
    out.append('【試し場】（ログイン不要。あなたがネットに HTTP を送れるなら、スクリプトを直しながらこの API で試合を試してください。'
               '保存はされません。送れない時は、人に「書式を確かめる」「試せるページ」の結果を貼ってもらってください）')
    out.append('サーバーのアドレス：' + LAB_ORIGIN_VAR)
    for e in table_after(sec, '| URL | 中身 |'):
        out.append('- ' + plain(e[0]) + '　… ' + plain(e[1]))
    out.append('')
    out.append('run の項目')
    run = sec.split('`run` の項目：')[1].split('\n###')[0]
    out.extend(bullets(run))
    out.append('')
    out.append('改善の流れ')
    out.extend(bullets(subsection(sc, '改善の流れ')))
    out.append('')
    out.append('curl の例')
    out.append(re.search(r'```bash\n(.*?)```', subsection(sc, 'curl の例'), re.S).group(1).rstrip('\n').replace(LAB_ORIGIN, LAB_ORIGIN_VAR))
    out.append('')
    out.append('試し場の制限（超えたら retryAfterSec の秒を待って、同じ内容でやり直す）')
    out.extend(bullets(subsection(sc, '試し場の制限'))[:3])
    out.append('')
    out.append('結果サマリの読み方')
    out.extend(bullets(subsection(sc, '結果サマリの読み方')))
    out.append('')
    out.append('完成したスクリプトは、人が自分の登録ページのスクリプト欄に貼って保存します。')
    out.append('')
    return out

def render(ref):
    body = json.dumps(ref, ensure_ascii=False, indent=1)
    return ('/* 指示書の登録ページの「書き方リファレンス」の元データ。docs/soccer-script.md・docs/soccer-default-scripts.md から\n'
            ' * tools/soccer/make-sheet-ref.py が作る（手で直さない。docs を直したら python3 tools/soccer/make-sheet-ref.py） */\n'
            'window.SBO_SOCCER_REF = ' + body + ';\n')

if __name__ == '__main__':
    text = render(build())
    if '--check' in sys.argv:
        cur = open(OUT, encoding='utf-8').read() if os.path.exists(OUT) else ''
        if cur != text:
            sys.stderr.write('soccer-sheet-ref-data.js が docs と食い違っています。python3 tools/soccer/make-sheet-ref.py で作り直してください\n')
            sys.exit(1)
        print('OK')
    else:
        open(OUT, 'w', encoding='utf-8').write(text)
        print('wrote', OUT)
