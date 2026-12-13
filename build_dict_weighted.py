# -*- coding: utf-8 -*-
import urllib.request
from collections import defaultdict

bopo_to_key = {
    'ㄅ':'1', 'ㄆ':'q', 'ㄇ':'a', 'ㄈ':'z',
    'ㄉ':'2', 'ㄊ':'w', 'ㄋ':'s', 'ㄌ':'x',
    'ㄍ':'e', 'ㄎ':'d', 'ㄏ':'c',
    'ㄐ':'r', 'ㄑ':'f', 'ㄒ':'v',
    'ㄓ':'5', 'ㄔ':'t', 'ㄕ':'g', 'ㄖ':'b',
    'ㄗ':'y', 'ㄘ':'h', 'ㄙ':'n',
    'ㄧ':'u', 'ㄨ':'j', 'ㄩ':'m',
    'ㄚ':'8', 'ㄛ':'i', 'ㄜ':'k', 'ㄝ':',',
    'ㄞ':'9', 'ㄟ':'o', 'ㄠ':'l', 'ㄡ':'.',
    'ㄢ':'0', 'ㄣ':'p', 'ㄤ':';', 'ㄥ':'/',
    'ㄦ':'-',
    'ˊ':'6', 'ˇ':'3', 'ˋ':'4', '˙':'7'
}

def bopo_str_to_keys(bopo):
    keys = ""
    has_tone = False
    for ch in bopo:
        if ch in bopo_to_key:
            k = bopo_to_key[ch]
            if k in "6347":
                has_tone = True
            keys += k
        else:
            return None
    if not keys:
        return None
    if not has_tone:
        keys += " "
    return keys

def is_cjk_word(w):
    return all('\u4e00' <= ch <= '\u9fff' for ch in w)

# 1. 下載 McBopomofo phrase.occ（語料實際出現次數）
occ_url = "https://raw.githubusercontent.com/openvanilla/McBopomofo/master/Source/Data/phrase.occ"
print("Downloading phrase.occ...")
raw_occ = urllib.request.urlopen(occ_url, timeout=30).read().decode("utf-8")

occ_map = {}
for line in raw_occ.splitlines():
    parts = line.strip().split()
    if len(parts) < 2:
        continue
    word = parts[0]
    try:
        cnt = int(parts[1])
    except ValueError:
        continue
    if cnt > occ_map.get(word, 0):
        occ_map[word] = cnt

# 2. 下載 McBopomofo BPMFMappings.txt（詞彙與正確注音）
map_url = "https://raw.githubusercontent.com/openvanilla/McBopomofo/master/Source/Data/BPMFMappings.txt"
print("Downloading BPMFMappings.txt...")
raw_map = urllib.request.urlopen(map_url, timeout=30).read().decode("utf-8")

phrase_map = defaultdict(dict)  # key_seq -> {word: weight}
for line in raw_map.splitlines():
    parts = line.strip().split()
    if len(parts) < 2:
        continue
    word = parts[0]
    bopos = parts[1:]
    if not (2 <= len(word) <= 4) or len(bopos) != len(word):
        continue
    if not is_cjk_word(word):
        continue
    key_parts = []
    valid = True
    for b in bopos:
        k = bopo_str_to_keys(b)
        if not k:
            valid = False
            break
        key_parts.append(k)
    if not valid:
        continue

    weight = occ_map.get(word, 1)
    # 過濾只出現 0 次且不在常用語料中的冷門詞，保留至少出現 2 次的詞
    if weight < 1:
        continue
    key_seq = "|".join(key_parts)
    if weight > phrase_map[key_seq].get(word, 0):
        phrase_map[key_seq][word] = weight

out_path = "phrase_dict_weighted.new.txt"
with open(out_path, "w", encoding="utf-8") as out:
    for key_seq, words_dict in phrase_map.items():
        sorted_items = sorted(words_dict.items(), key=lambda x: -x[1])
        formatted = " ".join(f"{w}:{wt}" for w, wt in sorted_items)
        out.write(f"{key_seq}\t{formatted}\n")

print(f"完成！共輸出 {len(phrase_map)} 組鍵位至 {out_path}")
