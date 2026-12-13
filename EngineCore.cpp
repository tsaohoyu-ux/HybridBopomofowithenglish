#include "EngineCore.h"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <cctype>
#include <cstdlib>
#include <sys/stat.h>

static int editDistanceAtMostOne(const std::string& a, const std::string& b) {
    size_t n = a.size(), m = b.size();
    if (n > m + 1 || m > n + 1) return 2;
    if (a == b) return 0;

    if (n == m) {
        std::vector<size_t> diffs;
        for (size_t i = 0; i < n; ++i) {
            if (a[i] != b[i]) diffs.push_back(i);
        }
        if (diffs.size() == 1) return 1;
        if (diffs.size() == 2 && diffs[1] == diffs[0] + 1 &&
            a[diffs[0]] == b[diffs[1]] && a[diffs[1]] == b[diffs[0]]) {
            return 1;
        }
        return 2;
    }

    const std::string& shorter = (n < m) ? a : b;
    const std::string& longer  = (n < m) ? b : a;
    size_t i = 0, j = 0;
    bool skipped = false;
    while (i < shorter.size() && j < longer.size()) {
        if (shorter[i] == longer[j]) {
            ++i; ++j;
        } else {
            if (skipped) return 2;
            skipped = true;
            ++j;
        }
    }
    return 1;
}


HybridBopomofoEngine::HybridBopomofoEngine() {
    const char* home = getenv("HOME");
    if (home) {
        std::string dir = std::string(home) + "/.config/HybridBopomofo";
        mkdir((std::string(home) + "/.config").c_str(), 0755);
        mkdir(dir.c_str(), 0755);
        user_freq_path_ = dir + "/user_freq.txt";
    }
    initSampleDictionaries();
    loadUserFrequency();
}

void HybridBopomofoEngine::loadUserFrequency() {
    if (user_freq_path_.empty()) return;
    std::ifstream ifs(user_freq_path_);
    if (!ifs.is_open()) return;
    std::string line;
    while (std::getline(ifs, line)) {
        std::istringstream iss(line);
        std::string key_seq, text;
        int count = 0;
        if (std::getline(iss, key_seq, '\t') &&
            std::getline(iss, text, '\t') &&
            (iss >> count)) {
            user_freq_[key_seq][text] = count;
        }
    }
}

void HybridBopomofoEngine::saveUserFrequency() const {
    if (user_freq_path_.empty()) return;
    std::ofstream ofs(user_freq_path_, std::ios::trunc);
    if (!ofs.is_open()) return;
    for (const auto& kv : user_freq_) {
        for (const auto& item : kv.second) {
            ofs << kv.first << "\t" << item.first << "\t" << item.second << "\n";
        }
    }
}

void HybridBopomofoEngine::recordUserChoice(const std::string& key_seq, const std::string& text) {
    if (key_seq.empty() || text.empty()) return;
    user_freq_[key_seq][text] += 1;
    saveUserFrequency();
}

int HybridBopomofoEngine::getUserScore(const std::string& key_seq, const std::string& text) const {
    auto it = user_freq_.find(key_seq);
    if (it == user_freq_.end()) return 0;
    auto it2 = it->second.find(text);
    return (it2 != it->second.end()) ? it2->second : 0;
}

std::vector<std::string> HybridBopomofoEngine::getSortedWords(const std::string& keys, const std::vector<std::string>& base_list) const {
    std::vector<std::string> result = base_list;
    auto it = user_freq_.find(keys);
    if (it == user_freq_.end()) return result;

    const auto& scores = it->second;
    std::stable_sort(result.begin(), result.end(), [&](const std::string& a, const std::string& b) {
        int sa = scores.count(a) ? scores.at(a) : 0;
        int sb = scores.count(b) ? scores.at(b) : 0;
        return sa > sb;
    });
    return result;
}

void HybridBopomofoEngine::initSampleDictionaries() {
    std::string user = getenv("USER") ? getenv("USER") : "";
    std::vector<std::string> base_paths = {
        "./",
        "../",
        "/Users/" + user + "/Projects/HybridBopomofoCore/",
        "/Library/Input Methods/HybridBopomofo.app/Contents/Resources/"
    };

    for (const auto& base : base_paths) {
        std::ifstream zh_file(base + "zh_dict.txt");
        if (zh_file.is_open()) {
            std::string line;
            while (std::getline(zh_file, line)) {
                size_t tab_pos = line.find('\t');
                if (tab_pos == std::string::npos) continue;
                std::string keys = line.substr(0, tab_pos);
                std::istringstream iss(line.substr(tab_pos + 1));
                std::string word;
                while (iss >> word) zh_dict_[keys].push_back(word);
            }
            if (!zh_dict_.empty()) break;
        }
    }

    for (const auto& base : base_paths) {
        std::ifstream ph_file(base + "phrase_dict_weighted.txt");
        if (!ph_file.is_open()) ph_file.open(base + "phrase_dict.txt");
        if (ph_file.is_open()) {
            std::string line;
            while (std::getline(ph_file, line)) {
                size_t tab_pos = line.find('\t');
                if (tab_pos == std::string::npos) continue;
                std::string keys = line.substr(0, tab_pos);
                std::istringstream iss(line.substr(tab_pos + 1));
                std::string token;
                while (iss >> token) {
                    size_t colon = token.rfind(':');
                    if (colon != std::string::npos) {
                        std::string word = token.substr(0, colon);
                        int score = std::atoi(token.substr(colon + 1).c_str());
                        phrase_dict_[keys].push_back(word);
                        phrase_scores_[keys][word] = score;
                    } else {
                        phrase_dict_[keys].push_back(token);
                        phrase_scores_[keys][token] = 1000;
                    }
                }
            }
            if (!phrase_dict_.empty()) break;
        }
    }

    for (const auto& base : base_paths) {
        std::ifstream en_file(base + "en_dict.txt");
        if (en_file.is_open()) {
            std::string word;
            while (en_file >> word) {
                std::transform(word.begin(), word.end(), word.begin(), ::tolower);
                if (en_dict_.insert(word).second) {
                    en_dict_order_.push_back(word);
                }
            }
            if (!en_dict_.empty()) break;
        }
    }
}

int HybridBopomofoEngine::getKeySlot(char k) const {
    // 僅小寫鍵碼與符號屬於注音，大寫英文字母 (A-Z) 一律歸類為純英文 (回傳 0)
    if (std::isupper(static_cast<unsigned char>(k))) return 0;

    static const std::string initials = "1qaz2wsxedcrfv5tgbyhn";
    static const std::string medials  = "ujm";
    static const std::string rimes    = "8ik,9ol.0p;/-";
    static const std::string tones    = " 6347";

    if (initials.find(k) != std::string::npos) return 1;
    if (medials.find(k)  != std::string::npos) return 2;
    if (rimes.find(k)    != std::string::npos) return 3;
    if (tones.find(k)    != std::string::npos) return 4;
    return 0;
}

static std::string singleKeyToBopomofo(char k) {
    switch (k) {
        case '1': return "ㄅ"; case 'q': return "ㄆ"; case 'a': return "ㄇ"; case 'z': return "ㄈ";
        case '2': return "ㄉ"; case 'w': return "ㄊ"; case 's': return "ㄋ"; case 'x': return "ㄌ";
        case 'e': return "ㄍ"; case 'd': return "ㄎ"; case 'c': return "ㄏ";
        case 'r': return "ㄐ"; case 'f': return "ㄑ"; case 'v': return "ㄒ";
        case '5': return "ㄓ"; case 't': return "ㄔ"; case 'g': return "ㄕ"; case 'b': return "ㄖ";
        case 'y': return "ㄗ"; case 'h': return "ㄘ"; case 'n': return "ㄙ";
        case 'u': return "ㄧ"; case 'j': return "ㄨ"; case 'm': return "ㄩ";
        case '8': return "ㄚ"; case 'i': return "ㄛ"; case 'k': return "ㄜ"; case ',': return "ㄝ";
        case '9': return "ㄞ"; case 'o': return "ㄟ"; case 'l': return "ㄠ"; case '.': return "ㄡ";
        case '0': return "ㄢ"; case 'p': return "ㄣ"; case ';': return "ㄤ"; case '/': return "ㄥ";
        case '-': return "ㄦ";
        case '6': return "ˊ";  case '3': return "ˇ";  case '4': return "ˋ";  case '7': return "˙";
        default: return std::string(1, k);
    }
}

std::string HybridBopomofoEngine::keysToBopomofoDisplay(const CompositionNode& node) const {
    std::string out;
    if (node.initial) out += singleKeyToBopomofo(node.initial);
    if (node.medial)  out += singleKeyToBopomofo(node.medial);
    if (node.rime)    out += singleKeyToBopomofo(node.rime);
    if (node.tone && node.tone != ' ') out += singleKeyToBopomofo(node.tone);
    return out;
}

std::string HybridBopomofoEngine::getEnglishSuggestion() const {
    if (nodes_.empty()) return "";
    size_t target_idx = (cursor_index_ > 0) ? (cursor_index_ - 1) : 0;
    const auto& node = nodes_[target_idx];
    if (node.type != NodeType::ENGLISH_WORD && node.is_committed_syllable) return "";
    if (node.raw_keys.size() < 3) return "";

    std::string lower_en = node.raw_keys;
    for (char c : lower_en) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) return "";
    }
    std::transform(lower_en.begin(), lower_en.end(), lower_en.begin(), ::tolower);

    // 1. 優先找高頻前綴補全
    for (const auto& dict_word : en_dict_order_) {
        if (dict_word.size() > lower_en.size() && dict_word.rfind(lower_en, 0) == 0) {
            return dict_word;
        }
    }
    // 2. 若不在字典內，找高頻拼字校正（編輯距離為 1）
    if (en_dict_.count(lower_en) == 0) {
        for (const auto& dict_word : en_dict_order_) {
            if (editDistanceAtMostOne(lower_en, dict_word) == 1) {
                return dict_word;
            }
        }
    }
    return "";
}

std::string HybridBopomofoEngine::getPhoneticHintText() const {
    if (nodes_.empty()) return "";
    size_t target_idx = (cursor_index_ > 0) ? (cursor_index_ - 1) : 0;
    const auto& node = nodes_[target_idx];
    std::string bopo_hint;
    if (node.type == NodeType::CHINESE_SYLLABLE && !node.is_committed_syllable && (node.initial || node.medial || node.rime)) {
        bopo_hint = keysToBopomofoDisplay(node);
    }
    std::string en_sug = getEnglishSuggestion();
    if (!en_sug.empty()) {
        if (!bopo_hint.empty()) {
            return bopo_hint + "  |  " + en_sug + " [→]";
        }
        return en_sug + " [→]";
    }
    return bopo_hint;
}

bool HybridBopomofoEngine::isValidBopomofoSequence(const std::string& keys) const {
    for (char c : keys) {
        if (getKeySlot(c) >= 1 && getKeySlot(c) <= 3) return true;
    }
    return false;
}

static std::vector<std::string> splitUtf8Chars(const std::string& str) {
    std::vector<std::string> chars;
    for (size_t i = 0; i < str.size();) {
        unsigned char c = str[i];
        size_t len = 1;
        if ((c & 0xF8) == 0xF0) len = 4;
        else if ((c & 0xF0) == 0xE0) len = 3;
        else if ((c & 0xE0) == 0xC0) len = 2;
        chars.push_back(str.substr(i, len));
        i += len;
    }
    return chars;
}

static std::string mapPunctuation(char k) {
    switch (k) {
        case '?': return "？";
        case '!': return "！";
        case ':': return "：";
        case '<': return "，";
        case '>': return "。";
        case '"': return "「";
        case '(': return "（";
        case ')': return "）";
        default:  return "";
    }
}

void HybridBopomofoEngine::recomputeAllPhrases() {
    if (nodes_.empty()) return;

    const size_t N = nodes_.size();

    // 先將未鎖定單字還原為預設最佳單字（結合使用者詞頻）
    for (size_t i = 0; i < N; ++i) {
        if (nodes_[i].type == NodeType::CHINESE_SYLLABLE && nodes_[i].is_committed_syllable && !nodes_[i].is_locked) {
            std::string ck = nodes_[i].getCanonicalKeys();
            auto it = zh_dict_.find(ck);
            if (it != zh_dict_.end() && !it->second.empty()) {
                auto sorted = getSortedWords(ck, it->second);
                nodes_[i].display_text = sorted[0];
            }
        }
    }

    // Viterbi DP：dp[i] = 處理前 i 個節點的最大總分
    std::vector<long long> dp(N + 1, -1000000000LL);
    std::vector<int> prev_pos(N + 1, -1);
    std::vector<std::vector<std::string>> chosen_chars(N + 1);
    dp[0] = 0;

    for (size_t i = 0; i < N; ++i) {
        if (dp[i] == -1000000000LL) continue;

        // 轉移 1：單字節點（基準分數 0；若有使用者記憶則大幅加分）
        {
            long long step_score = 0;
            if (nodes_[i].type == NodeType::CHINESE_SYLLABLE && nodes_[i].is_committed_syllable) {
                std::string ck = nodes_[i].getCanonicalKeys();
                step_score += static_cast<long long>(getUserScore(ck, nodes_[i].display_text)) * 5000LL;
                if (nodes_[i].is_locked) step_score += 2000000LL;
            }
            if (dp[i] + step_score > dp[i + 1]) {
                dp[i + 1] = dp[i] + step_score;
                prev_pos[i + 1] = static_cast<int>(i);
                chosen_chars[i + 1] = { nodes_[i].display_text };
            }
        }

        // 轉移 2：嘗試 2~4 字中文詞組
        for (int len = 2; len <= 4 && i + len <= N; ++len) {
            bool all_zh = true;
            std::string key_seq;
            for (int k = 0; k < len; ++k) {
                const auto& cnode = nodes_[i + k];
                if (cnode.type != NodeType::CHINESE_SYLLABLE || !cnode.is_committed_syllable) {
                    all_zh = false;
                    break;
                }
                if (k > 0) key_seq += "|";
                key_seq += cnode.getCanonicalKeys();
            }
            if (!all_zh) continue;

            auto pit = phrase_dict_.find(key_seq);
            if (pit == phrase_dict_.end() || pit->second.empty()) continue;

            auto sorted_phrases = getSortedWords(key_seq, pit->second);
            for (const auto& cand_phrase : sorted_phrases) {
                auto chars = splitUtf8Chars(cand_phrase);
                if (chars.size() != static_cast<size_t>(len)) continue;

                bool compatible = true;
                for (int k = 0; k < len; ++k) {
                    if (nodes_[i + k].is_locked && nodes_[i + k].display_text != chars[k]) {
                        compatible = false;
                        break;
                    }
                }
                if (!compatible) continue;

                // 詞組基礎分數：詞長加成 + 詞典頻率 + 使用者記憶權重
                long long base_freq = 1000;
                auto sit = phrase_scores_.find(key_seq);
                if (sit != phrase_scores_.end() && sit->second.count(cand_phrase)) {
                    base_freq = sit->second.at(cand_phrase);
                }
                long long user_bonus = static_cast<long long>(getUserScore(key_seq, cand_phrase)) * 50000LL;
                long long len_bonus = static_cast<long long>(len) * 35000LL;
                long long total_score = dp[i] + len_bonus + base_freq + user_bonus;

                if (total_score > dp[i + len]) {
                    dp[i + len] = total_score;
                    prev_pos[i + len] = static_cast<int>(i);
                    chosen_chars[i + len] = chars;
                }
            }
        }
    }

    // 回溯最佳路徑，寫回未鎖定節點的顯示文字
    size_t cur = N;
    while (cur > 0 && prev_pos[cur] >= 0) {
        size_t start = static_cast<size_t>(prev_pos[cur]);
        const auto& chars = chosen_chars[cur];
        for (size_t k = 0; k < chars.size() && start + k < N; ++k) {
            if (!nodes_[start + k].is_locked) {
                nodes_[start + k].display_text = chars[k];
            }
        }
        cur = start;
    }
}

void HybridBopomofoEngine::updateNodeDisplay(CompositionNode& node) {
    if (node.type == NodeType::ENGLISH_WORD) {
        node.display_text = node.raw_keys;
        return;
    }

    std::string canonical_keys = node.getCanonicalKeys();
    if (node.tone != 0) {
        node.is_committed_syllable = true;
        auto it = zh_dict_.find(canonical_keys);
        if (it != zh_dict_.end() && !it->second.empty()) {
            auto sorted = getSortedWords(canonical_keys, it->second);
            node.display_text = sorted[0];
        } else {
            node.display_text = (node.tone == ' ' || node.tone == '\0')
                ? node.raw_keys
                : (node.raw_keys + std::string(1, node.tone));
        }
    } else {
        node.is_committed_syllable = false;
        node.display_text = node.raw_keys;
    }
}

bool HybridBopomofoEngine::processKey(char key, bool is_backspace, bool is_enter, bool is_left, bool is_right, bool is_down) {
    if (is_left) {
        candidates_.clear();
        if (cursor_index_ > 0) cursor_index_--;
        return !nodes_.empty();
    }
    if (is_right) {
        candidates_.clear();
        if (cursor_index_ == nodes_.size() && !nodes_.empty()) {
            std::string en_sug = getEnglishSuggestion();
            if (!en_sug.empty()) {
                CompositionNode& target = nodes_.back();
                target.raw_keys = en_sug;
                target.display_text = en_sug;
                target.type = NodeType::ENGLISH_WORD;
                target.initial = 0;
                target.medial = 0;
                target.rime = 0;
                target.tone = 0;
                target.is_committed_syllable = false;
                return true;
            }
        }
        if (cursor_index_ < nodes_.size()) cursor_index_++;
        return !nodes_.empty();
    }
    if (is_down) {
        buildCandidatesAtCursor();
        return !candidates_.empty();
    }
    if (is_enter) {
        if (nodes_.empty()) return false;
        commitAll();
        return true;
    }
    if (is_backspace) {
        if (nodes_.empty()) return false;
        candidates_.clear();
        size_t target_idx = (cursor_index_ > 0) ? (cursor_index_ - 1) : 0;
        CompositionNode& target = nodes_[target_idx];

        if (!target.is_committed_syllable && target.raw_keys.size() > 1) {
            target.raw_keys.pop_back();
            target.initial = target.medial = target.rime = 0;
            for (char c : target.raw_keys) {
                int s = getKeySlot(c);
                if (s == 1) target.initial = c;
                else if (s == 2) target.medial = c;
                else if (s == 3) target.rime = c;
            }
            target.type = (target.initial || target.medial || target.rime) ? NodeType::CHINESE_SYLLABLE : NodeType::ENGLISH_WORD;
            updateNodeDisplay(target);
            return true;
        }

        if (cursor_index_ > 0) {
            nodes_.erase(nodes_.begin() + (cursor_index_ - 1));
            cursor_index_--;
        } else {
            nodes_.erase(nodes_.begin());
        }
        recomputeAllPhrases();

// 同步組字區預設顯示為候選字列表排序的第 1 位（長詞優先 + user_freq_ 排序）
if (!nodes_.empty()) {
    size_t focus_idx = (cursor_index_ > 0 && cursor_index_ <= nodes_.size()) ? (cursor_index_ - 1) : (nodes_.size() - 1);
    bool applied_phrase = false;
    for (int len = 4; len >= 2 && !applied_phrase; --len) {
        for (int offset = 0; offset < len && !applied_phrase; ++offset) {
            if (focus_idx < static_cast<size_t>(offset)) continue;
            size_t start_idx = focus_idx - offset;
            size_t end_idx = start_idx + len - 1;
            if (end_idx >= nodes_.size()) continue;

            bool all_zh = true;
            bool any_locked = false;
            std::string key_seq;
            for (size_t i = start_idx; i <= end_idx; ++i) {
                if (nodes_[i].type != NodeType::CHINESE_SYLLABLE || !nodes_[i].is_committed_syllable) {
                    all_zh = false;
                    break;
                }
                if (nodes_[i].is_locked) {
                    any_locked = true;
                }
                if (i > start_idx) key_seq += "|";
                key_seq += nodes_[i].getCanonicalKeys();
            }
            if (!all_zh || any_locked) continue;

            auto pit = phrase_dict_.find(key_seq);
            if (pit != phrase_dict_.end() && !pit->second.empty()) {
                auto sorted_phrases = getSortedWords(key_seq, pit->second);
                if (!sorted_phrases.empty()) {
                    auto chars = splitUtf8Chars(sorted_phrases[0]);
                    if (chars.size() == static_cast<size_t>(len)) {
                        for (size_t k = 0; k < chars.size(); ++k) {
                            nodes_[start_idx + k].display_text = chars[k];
                        }
                        applied_phrase = true;
                    }
                }
            }
        }
    }
}
        return true;
    }

    candidates_.clear();

    // 若組字區為空時單獨輸入空白鍵，直接輸出半形空白，不建立組字節點也不顯示底線
    if (key == ' ' && nodes_.empty()) {
        committed_output_ += " ";
        return true;
    }

    int slot = getKeySlot(key);
    CompositionNode* target_node = nullptr;
    if (cursor_index_ > 0) target_node = &nodes_[cursor_index_ - 1];
    else if (!nodes_.empty()) target_node = &nodes_[0];

    // 若游標前一個節點已完成定案，且輸入的不是聲調鍵（slot != 4），則插入新節點避免改壞已完成的字
    if (target_node && target_node->is_committed_syllable && slot != 4) {
        CompositionNode new_node;
        size_t insert_pos = (cursor_index_ <= nodes_.size()) ? cursor_index_ : nodes_.size();
        nodes_.insert(nodes_.begin() + static_cast<std::ptrdiff_t>(insert_pos), new_node);
        cursor_index_ = insert_pos + 1;
        target_node = &nodes_[cursor_index_ - 1];
    }

    // 標點符號預設一律輸出半形英文符號（按 ↓ 可選全形）
    std::string full_punct = mapPunctuation(key);
    if (!full_punct.empty()) {
        if (target_node && !target_node->is_committed_syllable) {
            bool all_digits = !target_node->raw_keys.empty() &&
                std::all_of(target_node->raw_keys.begin(), target_node->raw_keys.end(), [](unsigned char c) {
                    return std::isdigit(c);
                });
            bool has_alpha = std::any_of(target_node->raw_keys.begin(), target_node->raw_keys.end(), [](unsigned char c) {
                return std::isalpha(c);
            });
            std::string lower_k = target_node->raw_keys;
            std::transform(lower_k.begin(), lower_k.end(), lower_k.begin(), ::tolower);
            bool not_zh = (zh_dict_.count(lower_k) == 0 && zh_dict_.count(lower_k + " ") == 0);
            if (all_digits || (has_alpha && not_zh && lower_k.size() >= 2)) {
                target_node->type = NodeType::ENGLISH_WORD;
                target_node->tone = 0;
                target_node->initial = 0;
                target_node->medial = 0;
                target_node->rime = 0;
            }
            target_node->is_committed_syllable = true;
            updateNodeDisplay(*target_node);
        }
        CompositionNode punct_node;
        punct_node.type = NodeType::ENGLISH_WORD;
        punct_node.raw_keys = std::string(1, key);
        punct_node.display_text = std::string(1, key); // 預設半形
        punct_node.is_committed_syllable = true;
        nodes_.insert(nodes_.begin() + cursor_index_, punct_node);
        cursor_index_++;
        return true;
    }

    // 若游標停在已定案的中文音節上：
    // 1. 僅聲調鍵 (6/3/4/7) 可修改該字聲調，空白鍵(平聲)不修改已定案音節
    // 2. 若游標不在句尾（回頭編輯前面的字），按聲母/介音/韻母 (slot 1~3) 亦直接覆寫該字對應槽位
    if (target_node && target_node->is_committed_syllable &&
        target_node->type == NodeType::CHINESE_SYLLABLE) {
        if (slot == 4) {
            bool is_digit_key = (key >= '0' && key <= '9');
            bool prev_is_digits = false;
            if (cursor_index_ >= 2) {
                const auto& prev = nodes_[cursor_index_ - 2];
                if (prev.type == NodeType::ENGLISH_WORD && !prev.raw_keys.empty() &&
                    std::all_of(prev.raw_keys.begin(), prev.raw_keys.end(), [](unsigned char c) { return std::isdigit(c); })) {
                    prev_is_digits = true;
                }
            }
            std::string cur_canon = target_node->getCanonicalKeys();
            bool not_in_zh = (zh_dict_.count(cur_canon) == 0);

            if (key == ' ' && (not_in_zh || prev_is_digits)) {
                if (target_node->tone != 0 && target_node->tone != ' ') {
                    target_node->raw_keys += target_node->tone;
                }
                target_node->tone = 0;
                target_node->initial = 0;
                target_node->medial = 0;
                target_node->rime = 0;
                target_node->type = NodeType::ENGLISH_WORD;
                target_node->is_committed_syllable = true;
                updateNodeDisplay(*target_node);

                CompositionNode space_node;
                space_node.type = NodeType::ENGLISH_WORD;
                space_node.raw_keys = " ";
                space_node.display_text = " ";
                space_node.is_committed_syllable = true;
                nodes_.insert(nodes_.begin() + cursor_index_, space_node);
                cursor_index_++;
                return true;
            }
            bool cur_all_digits = !target_node->raw_keys.empty() &&
                std::all_of(target_node->raw_keys.begin(), target_node->raw_keys.end(),
                            [](unsigned char c) { return std::isdigit(c); });
            if (is_digit_key && (not_in_zh || prev_is_digits || cur_all_digits)) {
                if (target_node->tone != 0 && target_node->tone != ' ') {
                    target_node->raw_keys += target_node->tone;
                }
                target_node->raw_keys += key;
                target_node->tone = 0;
                target_node->initial = 0;
                target_node->medial = 0;
                target_node->rime = 0;
                target_node->type = NodeType::ENGLISH_WORD;
                target_node->is_committed_syllable = false;
                updateNodeDisplay(*target_node);
                return true;
            }
            if (key == ' ') {
                CompositionNode space_node;
                space_node.type = NodeType::ENGLISH_WORD;
                space_node.raw_keys = " ";
                space_node.display_text = " ";
                space_node.is_committed_syllable = true;
                nodes_.insert(nodes_.begin() + cursor_index_, space_node);
                cursor_index_++;
                return true;
            }
            if (key == '3' || key == '4' || key == '6' || key == '7') {
                target_node->tone = key;
                updateNodeDisplay(*target_node);
                return true;
            }
            return false;
        }
        if (slot >= 1 && slot <= 3 && cursor_index_ < nodes_.size()) {
            if (slot == 1) target_node->initial = key;
            if (slot == 2) target_node->medial  = key;
            if (slot == 3) target_node->rime    = key;
            target_node->raw_keys = "";
            if (target_node->initial != 0) target_node->raw_keys += target_node->initial;
            if (target_node->medial  != 0) target_node->raw_keys += target_node->medial;
            if (target_node->rime    != 0) target_node->raw_keys += target_node->rime;
            if (target_node->tone != 0 && target_node->tone != ' ') target_node->raw_keys += target_node->tone;
            updateNodeDisplay(*target_node);
            return true;
        }
    }

    if (target_node && !target_node->is_committed_syllable) {
        if (slot >= 1 && slot <= 3 && target_node->type == NodeType::CHINESE_SYLLABLE) {
            if (slot == 1) target_node->initial = key;
            if (slot == 2) target_node->medial  = key;
            if (slot == 3) target_node->rime    = key;
            target_node->raw_keys += key;
            updateNodeDisplay(*target_node);
            return true;
        }

        if (slot == 4) {
            if (target_node->type == NodeType::ENGLISH_WORD && key != ' ') {
                target_node->raw_keys += key;
                updateNodeDisplay(*target_node);
                return true;
            }
            std::string lower_raw = target_node->raw_keys;
            std::transform(lower_raw.begin(), lower_raw.end(), lower_raw.begin(), ::tolower);

            // 若尾端帶有半形逗號或句號（如 barked,），剝離尾端標點後再判定是否為英文單字
            std::string base_word = lower_raw;
            std::string trailing_punct;
            while (!base_word.empty() && (base_word.back() == ',' || base_word.back() == '.')) {
                trailing_punct = base_word.back() + trailing_punct;
                base_word.pop_back();
            }

            bool all_alpha = !base_word.empty() && std::all_of(base_word.begin(), base_word.end(), [](unsigned char c) {
                return std::isalpha(c);
            });
            bool all_digits = !base_word.empty() && std::all_of(base_word.begin(), base_word.end(), [](unsigned char c) {
                return std::isdigit(c);
            });
            bool is_3key_zh = ((base_word.size() == 1 || base_word.size() == 2) && zh_dict_.count(base_word + key) > 0);
            if (all_digits && std::isdigit(static_cast<unsigned char>(key)) && !is_3key_zh) {
                target_node->type = NodeType::ENGLISH_WORD;
                target_node->tone = 0;
                target_node->initial = 0;
                target_node->medial = 0;
                target_node->rime = 0;
                target_node->raw_keys += key;
                target_node->is_committed_syllable = false;
                updateNodeDisplay(*target_node);
                return true;
            }
            bool has_alpha = std::any_of(base_word.begin(), base_word.end(), [](unsigned char c) { return std::isalpha(c); });
            bool has_digit = std::any_of(base_word.begin(), base_word.end(), [](unsigned char c) { return std::isdigit(c); });
            bool has_symbol = std::any_of(base_word.begin(), base_word.end(), [](unsigned char c) { return !std::isalnum(c); });
            std::string canon_with_key;
            if (target_node->initial != 0) canon_with_key += target_node->initial;
            if (target_node->medial  != 0) canon_with_key += target_node->medial;
            if (target_node->rime    != 0) canon_with_key += target_node->rime;
            canon_with_key += key;
            bool in_en_dict = (en_dict_.count(base_word) > 0);
            bool in_zh_canon = !in_en_dict && !(has_alpha && has_digit) && !canon_with_key.empty() && (zh_dict_.count(canon_with_key) > 0);
            bool in_zh_with_key = (zh_dict_.count(base_word + key) > 0) || in_zh_canon;
            bool is_bopo_punct = (key == ';' || key == ',' || key == '.' || key == '/' || key == '-');
            bool has_non_bopo_symbol = std::any_of(base_word.begin(), base_word.end(), [](unsigned char c) {
                return !std::isalnum(c) && c != ';' && c != ',' && c != '.' && c != '/' && c != '-';
            });
            bool is_mixed_token = !in_zh_with_key && (
                (has_alpha && has_digit && base_word.size() >= 3) ||
                (!is_bopo_punct && (
                    has_non_bopo_symbol ||
                    (has_symbol && base_word.size() >= 4 && !in_zh_canon)
                ))
            );
            if (is_mixed_token && key != ' ') {
                target_node->type = NodeType::ENGLISH_WORD;
                target_node->tone = 0;
                target_node->initial = 0;
                target_node->medial = 0;
                target_node->rime = 0;
                target_node->raw_keys += key;
                target_node->is_committed_syllable = false;
                updateNodeDisplay(*target_node);
                return true;
            }
            bool is_single_punct = (base_word.empty() && !trailing_punct.empty());
            bool prev_is_en_word = false;
            if (key == ' ' && cursor_index_ >= 2) {
                for (int i = static_cast<int>(cursor_index_) - 2; i >= 0; --i) {
                    const auto& prev = nodes_[i];
                    if (prev.raw_keys == " " || (prev.raw_keys.size() == 1 && !std::isalnum(static_cast<unsigned char>(prev.raw_keys[0])))) continue;
                    if (prev.type == NodeType::ENGLISH_WORD &&
                        std::any_of(prev.raw_keys.begin(), prev.raw_keys.end(), [](unsigned char c) { return std::isalpha(c); })) {
                        prev_is_en_word = true;
                    }
                    break;
                }
            }
            bool is_english_word = (target_node->type == NodeType::ENGLISH_WORD) ||
                                   (key == ' ' && is_mixed_token) ||
                                   (key == ' ' && all_digits && zh_dict_.count(base_word + " ") == 0) ||
                                   (key == ' ' && is_single_punct) ||
                                   (key == ' ' && all_alpha && prev_is_en_word && base_word.size() >= 2 && en_dict_.count(base_word) > 0) ||
                                   (key == ' ' && all_alpha && (zh_dict_.count(base_word) == 0 && zh_dict_.count(base_word + " ") == 0) && ((base_word.size() >= 2 && en_dict_.count(base_word) > 0) || base_word.size() >= 4));
            if (is_english_word) {
                target_node->type = NodeType::ENGLISH_WORD;
                target_node->is_committed_syllable = true;
                updateNodeDisplay(*target_node);

                CompositionNode space_node;
                space_node.type = NodeType::ENGLISH_WORD;
                space_node.raw_keys = " ";
                space_node.display_text = " ";
                space_node.is_committed_syllable = true;
                nodes_.insert(nodes_.begin() + cursor_index_, space_node);
                cursor_index_++;
                return true;
            }

            target_node->type = NodeType::CHINESE_SYLLABLE;
            target_node->tone = key;
            target_node->is_locked = false;
            updateNodeDisplay(*target_node);
            recomputeAllPhrases();
            return true;
        }

        // 大寫字母或其他符號：直接切到純英文模式
        target_node->type = NodeType::ENGLISH_WORD;
        target_node->initial = target_node->medial = target_node->rime = 0;
        target_node->raw_keys += key;
        updateNodeDisplay(*target_node);
        return true;
    }

    CompositionNode new_node;
    new_node.raw_keys = std::string(1, key);
    if (slot >= 1 && slot <= 3) {
        new_node.type = NodeType::CHINESE_SYLLABLE;
        if (slot == 1) new_node.initial = key;
        if (slot == 2) new_node.medial = key;
        if (slot == 3) new_node.rime = key;
    } else {
        new_node.type = NodeType::ENGLISH_WORD;
        if (key == ' ') new_node.is_committed_syllable = true;
    }
    updateNodeDisplay(new_node);
    nodes_.insert(nodes_.begin() + cursor_index_, new_node);
    cursor_index_++;
    return true;
}

void HybridBopomofoEngine::buildCandidatesAtCursor() {
    candidates_.clear();
    if (nodes_.empty()) return;

    size_t focus_idx = (cursor_index_ > 0) ? (cursor_index_ - 1) : 0;
    const CompositionNode& focus_node = nodes_[focus_idx];

    // 1. 若停在「英文節點」或「半形標點符號」按 ↓，提供切換選項
    if (focus_node.type == NodeType::ENGLISH_WORD) {
        if (focus_node.raw_keys.size() == 1) {
            std::string fp = mapPunctuation(focus_node.raw_keys[0]);
            if (!fp.empty()) {
                candidates_.push_back({focus_node.raw_keys, -1, true}); // 第1位：半形
                candidates_.push_back({fp, -1, false});                 // 第2位：全形
                return;
            }
        }

        // 英文單字候選：第1位保留原英文，接著嘗試以小寫查對應的中文一聲字（如 I -> 喔、up -> 音）
        candidates_.push_back({focus_node.raw_keys, -1, true});
        std::string lower_k = focus_node.raw_keys;
        std::transform(lower_k.begin(), lower_k.end(), lower_k.begin(), ::tolower);
        std::string try_zh = lower_k + " ";
        auto it = zh_dict_.find(try_zh);
        if (it != zh_dict_.end()) {
            auto sorted_words = getSortedWords(try_zh, it->second);
            for (const auto& w : sorted_words) {
                candidates_.push_back({w, -1, false});
            }
        }
        if (lower_k.size() >= 3 && en_dict_.count(lower_k) == 0) {
            int added = 0;
            for (const auto& dict_word : en_dict_order_) {
                if (editDistanceAtMostOne(lower_k, dict_word) == 1) {
                    candidates_.insert(candidates_.begin() + 1 + added, {dict_word, -1, true});
                    if (++added >= 10) break;
                }
            }
        }
        return;
    }

    // 2. 中文音節選字（含 2~4 字詞組、單字、純注音與英文切換）
    if (focus_node.type == NodeType::CHINESE_SYLLABLE && focus_node.is_committed_syllable) {
        std::unordered_set<std::string> seen_phrases;

        for (int len = 4; len >= 2; --len) {
            for (int offset = 0; offset < len; ++offset) {
                if (focus_idx < static_cast<size_t>(offset)) continue;
                size_t start_idx = focus_idx - offset;
                size_t end_idx = start_idx + len - 1;
                if (end_idx >= nodes_.size()) continue;

                bool all_zh = true;
                std::string key_seq;
                for (size_t i = start_idx; i <= end_idx; ++i) {
                    if (nodes_[i].type != NodeType::CHINESE_SYLLABLE || !nodes_[i].is_committed_syllable) {
                        all_zh = false;
                        break;
                    }
                    if (i > start_idx) key_seq += "|";
                    key_seq += nodes_[i].getCanonicalKeys();
                }
                if (all_zh) {
                    auto pit = phrase_dict_.find(key_seq);
                    if (pit != phrase_dict_.end()) {
                        auto sorted_phrases = getSortedWords(key_seq, pit->second);
                        for (const auto& phrase : sorted_phrases) {
                            if (!seen_phrases.count(phrase)) {
                                seen_phrases.insert(phrase);
                                candidates_.push_back({phrase, static_cast<int>(start_idx * 100 + len), false});
                            }
                        }
                    }
                }
            }
        }

        std::string canonical_keys = focus_node.getCanonicalKeys();
        auto it = zh_dict_.find(canonical_keys);
        if (it != zh_dict_.end()) {
            auto sorted_words = getSortedWords(canonical_keys, it->second);
            for (const auto& word : sorted_words) {
                candidates_.push_back({word, -1, false});
            }
        }

        std::string bopomofo_literal = keysToBopomofoDisplay(focus_node);
        if (!bopomofo_literal.empty()) {
            candidates_.push_back({bopomofo_literal, -1, false});
        }

        std::string raw_en = (focus_node.tone == ' ' || focus_node.tone == '\0') ? focus_node.raw_keys : (focus_node.raw_keys + std::string(1, focus_node.tone));
        std::string lower_en = raw_en;
        std::transform(lower_en.begin(), lower_en.end(), lower_en.begin(), ::tolower);

        if (en_dict_.count(lower_en) > 0) {
            if (!candidates_.empty()) {
                candidates_.insert(candidates_.begin() + 1, {raw_en, -1, true});
            } else {
                candidates_.push_back({raw_en, -1, true});
            }
        } else {
            size_t insert_pos = candidates_.empty() ? 0 : 1;
            candidates_.insert(candidates_.begin() + insert_pos, {raw_en, -1, true});
            if (lower_en.size() >= 3) {
                int added = 0;
                for (const auto& dict_word : en_dict_order_) {
                    if (editDistanceAtMostOne(lower_en, dict_word) == 1) {
                        candidates_.insert(candidates_.begin() + insert_pos + 1 + added, {dict_word, -1, true});
                        if (++added >= 10) break;
                    }
                }
            }
        }
    }

    // 3. 未定案的輸入（例如剛打完 aple 尚未按空白鍵）按 ↓，提供原英文與拼字校正建議
    if (!focus_node.is_committed_syllable && !focus_node.raw_keys.empty()) {
        std::string raw_en = focus_node.raw_keys;
        std::string lower_en = raw_en;
        std::transform(lower_en.begin(), lower_en.end(), lower_en.begin(), ::tolower);
        candidates_.push_back({raw_en, -1, true});
        if (lower_en.size() >= 3 && en_dict_.count(lower_en) == 0) {
            int added = 0;
            for (const auto& dict_word : en_dict_order_) {
                if (editDistanceAtMostOne(lower_en, dict_word) == 1) {
                    candidates_.push_back({dict_word, -1, true});
                    if (++added >= 10) break;
                }
            }
        }
    }
}

void HybridBopomofoEngine::selectCandidate(size_t index) {
    if (index >= candidates_.size() || nodes_.empty()) return;
    const auto& chosen = candidates_[index];
    size_t target_idx = (cursor_index_ > 0) ? (cursor_index_ - 1) : 0;

    if (chosen.replace_length > 0) {
        size_t start_idx = chosen.replace_length / 100;
        size_t len = chosen.replace_length % 100;
        auto chars = splitUtf8Chars(chosen.text);
        if (start_idx + len <= nodes_.size() && chars.size() == len) {
            std::string key_seq;
            for (size_t i = 0; i < len; ++i) {
                nodes_[start_idx + i].display_text = chars[i];
                nodes_[start_idx + i].is_locked = true;
                if (i > 0) key_seq += "|";
                key_seq += nodes_[start_idx + i].getCanonicalKeys();
            }
            recordUserChoice(key_seq, chosen.text);
        }
    } else {
        CompositionNode& target = nodes_[target_idx];
        target.display_text = chosen.text;
        target.is_locked = true;
        if (chosen.is_english) {
            target.type = NodeType::ENGLISH_WORD;
        } else {
            recordUserChoice(target.getCanonicalKeys(), chosen.text);
        }
    }
    candidates_.clear();
    recomputeAllPhrases();
}

std::string HybridBopomofoEngine::getCompositionText() const {
    std::string result;
    for (size_t i = 0; i < nodes_.size(); ++i) {
        if (i == cursor_index_) result += "\x1e";
        result += nodes_[i].display_text;
    }
    if (cursor_index_ == nodes_.size()) result += "\x1e";
    return result;
}

std::string HybridBopomofoEngine::getRawCompositionText() const {
    std::string result;
    for (const auto& node : nodes_) {
        result += node.display_text;
    }
    return result;
}

size_t HybridBopomofoEngine::getCursorCharOffset() const {
    size_t offset = 0;
    for (size_t i = 0; i < cursor_index_ && i < nodes_.size(); ++i) {
        const std::string& s = nodes_[i].display_text;
        for (size_t j = 0; j < s.size();) {
            unsigned char c = s[j];
            if ((c & 0xF8) == 0xF0) { offset += 2; j += 4; }
            else if ((c & 0xF0) == 0xE0) { offset += 1; j += 3; }
            else if ((c & 0xE0) == 0xC0) { offset += 1; j += 2; }
            else { offset += 1; j += 1; }
        }
    }
    return offset;
}

void HybridBopomofoEngine::commitAll() {
    for (const auto& node : nodes_) {
        committed_output_ += node.display_text;
        recent_committed_.push_back(node);
    }
    while (recent_committed_.size() > 8) {
        recent_committed_.erase(recent_committed_.begin());
    }
    nodes_.clear();
    cursor_index_ = 0;
    candidates_.clear();
}

std::string HybridBopomofoEngine::popCommittedText() {
    std::string out = committed_output_;
    committed_output_.clear();
    return out;
}
