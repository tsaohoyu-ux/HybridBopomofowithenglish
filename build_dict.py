# -*- coding: utf-8 -*-
import urllib.request

COMMON_CHARS = (
    "的一是不了在人有我他這個們中來上大為和國地到以說時要就出會可也你對生能而子那得於著下自之年過發後作裡用道行所然家種事成方多經麼去法學如都同現當沒動面起看定天分還進好小部其些主樣理心她本前開但因只從想實日軍者意無力它與長把機十民第公此已工使情明性知全三又關點正業外將兩高間由問很最重並物手應戰向頭文體政美相見被利什二等產或新己制身果加西斯月話合回特代內信表化老給世位次度門任常先海通教兒原東聲提立及比員解水名真論處走義各入幾口認條平氣題活爾更別打女變四神總何電數安少報才結反受目太量再感建務做接必場件計管期市直德資命山金指克許統區保至隊形社便空決治展馬科司五基眼書非則聽白卻界達光放強即像難且權思王象完設式色路記南品住告類求據程北邊死張該交規萬取拉格望覺術領共確傳師觀清麻快士切卻試測"
)
char_rank = {ch: idx for idx, ch in enumerate(COMMON_CHARS)}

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

# 1. 下載單字庫
base_url = "https://raw.githubusercontent.com/openvanilla/McBopomofo/master/Source/Data/BPMFBase.txt"
raw_base = urllib.request.urlopen(base_url, timeout=15).read().decode("utf-8")

dict_map = {}
char_to_bopo_keys = {}

for line in raw_base.splitlines():
    parts = line.strip().split()
    if len(parts) < 3:
        continue
    word, bopo = parts[0], parts[1]
    if len(word) != 1:
        continue
    try:
        freq = float(parts[2])
    except ValueError:
        freq = -99.0
    k = bopo_str_to_keys(bopo)
    if k:
        dict_map.setdefault(k, []).append((freq, word))
        char_to_bopo_keys.setdefault(word, []).append((freq, k))

primary_key_of_char = {}
for ch, items in char_to_bopo_keys.items():
    items.sort(key=lambda x: x[0], reverse=True)
    primary_key_of_char[ch] = items[0][1]

with open("zh_dict.txt", "w", encoding="utf-8") as out:
    for k, items in dict_map.items():
        items.sort(key=lambda x: (char_rank.get(x[1], 99999), -x[0]))
        seen = set()
        ordered = [w for _, w in items if not (w in seen or seen.add(w))]
        out.write(f"{k}\t{' '.join(ordered)}\n")

# 2. 下載 RIME 八股文詞頻庫並過濾冷門詞（freq >= 500 才納入自動組詞，避免冷門詞覆蓋常用單字）
essay_url = "https://raw.githubusercontent.com/rime/rime-essay/master/essay.txt"
raw_essay = urllib.request.urlopen(essay_url, timeout=30).read().decode("utf-8")

phrase_map = {}
for line in raw_essay.splitlines():
    parts = line.strip().split("\t")
    if len(parts) < 2:
        continue
    word = parts[0]
    if not (2 <= len(word) <= 4):
        continue
    # 排除無意義的單字重複（如「測測」、「次次」以外的冷門疊字）
    if len(set(word)) == 1 and word not in {"謝謝", "看看", "試試", "想想", "走走", "聽聽", "說說", "問問", "常常", "剛剛", "慢慢", "好好", "天天", "人人", "年年", "處處"}:
        continue
    if not all(ch in primary_key_of_char for ch in word):
        continue
    try:
        freq = float(parts[1])
    except ValueError:
        freq = 0.0

    # 僅保留高頻常用詞（freq >= 500），避免生僻詞把「次」蓋成「廁」
    if freq < 80:
        continue

    key_seq = "|".join(primary_key_of_char[ch] for ch in word)
    phrase_map.setdefault(key_seq, []).append((freq, word))

with open("phrase_dict.txt", "w", encoding="utf-8") as out:
    for k, items in phrase_map.items():
        items.sort(key=lambda x: x[0], reverse=True)
        seen = set()
        uniq = [w for _, w in items if not (w in seen or seen.add(w))]
        out.write(f"{k}\t{' '.join(uniq)}\n")

print(f"過濾完成！單字音節：{len(dict_map)} 組，高頻關聯詞組：{len(phrase_map)} 組。")
