#!/usr/bin/env python3
"""既定の作戦 id1・id2 の頭脳スクリプト（Lua）を、サーバーに埋め込む形にする。
元は docs/soccer-brain-base1.lua・docs/soccer-brain-base2.lua（これが正）。
出力は SboSvr/src/SboSvrSoccerBrainDefaults.inl（SboSvrSoccerTactic.cpp が取り込み、SoccerTacticDefaults の brainScript にする）。
docs の .lua を直したら、このスクリプトで作り直す（python3 tools/soccer/make-brain-defaults.py）。
一致の確認だけなら --check（tests/server の回帰テストも、埋め込みと docs の .lua が同じかを見ている）。"""
import os, sys
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
OUT = os.path.join(root, 'SboSvr', 'src', 'SboSvrSoccerBrainDefaults.inl')
DELIM = 'BRAINLUA'

def build():
    text = ('/* 自動生成（tools/soccer/make-brain-defaults.py）。直接は直さない。\n'
            '   元は docs/soccer-brain-base1.lua・docs/soccer-brain-base2.lua（既定の作戦 id1・id2 の頭脳スクリプト） */\n')
    for n in (1, 2):
        src = open(os.path.join(root, 'docs', 'soccer-brain-base%d.lua' % n), encoding='utf-8', newline='').read()
        if ')' + DELIM + '"' in src:
            sys.exit('Lua の中に区切り文字列があります: %s' % DELIM)
        if len(src.encode('utf-8')) > 16384:
            sys.exit('base%d.lua が 16384 バイトを超えています' % n)
        text += 'static const char s_szBrainBase%d[] = R"%s(%s)%s";\n' % (n, DELIM, src, DELIM)
    return text

if __name__ == '__main__':
    text = build()
    if '--check' in sys.argv:
        cur = open(OUT, encoding='utf-8', newline='').read() if os.path.exists(OUT) else ''
        if cur != text:
            sys.exit('SboSvrSoccerBrainDefaults.inl が docs の .lua と違います。python3 tools/soccer/make-brain-defaults.py で作り直してください')
        print('一致')
    else:
        open(OUT, 'w', encoding='utf-8', newline='').write(text)
        print('書きました:', OUT)
