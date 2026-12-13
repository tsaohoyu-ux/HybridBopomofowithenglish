#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <cstdint>

enum class NodeType {
    CHINESE_SYLLABLE,
    ENGLISH_WORD
};

struct CompositionNode {
    NodeType type = NodeType::CHINESE_SYLLABLE;
    char initial = 0;
    char medial = 0;
    char rime = 0;
    char tone = 0;
    std::string raw_keys;
    std::string display_text;
    bool is_committed_syllable = false;
    bool is_locked = false;

    std::string getCanonicalKeys() const {
        std::string k;
        if (initial) k += initial;
        if (medial)  k += medial;
        if (rime)    k += rime;
        if (tone)    k += tone;
        return k;
    }
};

struct CandidateItem {
    std::string text;
    int replace_length;
    bool is_english;
};

class HybridBopomofoEngine {
public:
    HybridBopomofoEngine();
    bool processKey(char key, bool is_backspace, bool is_enter, bool is_left, bool is_right, bool is_down);
    void toggleEnglishMode() { english_mode_ = !english_mode_; }
    void setEnglishMode(bool enabled) { english_mode_ = enabled; }
    bool isEnglishMode() const { return english_mode_; }
    void selectCandidate(size_t index);
    std::string getCompositionText() const;
    std::string getRawCompositionText() const;
    std::string getPhoneticHintText() const;
    std::string getEnglishSuggestion() const;
    std::string popCommittedText();
    size_t getCursorIndex() const { return cursor_index_; }
    size_t getCursorCharOffset() const;
    const std::vector<CandidateItem>& getCandidates() const { return candidates_; }
    bool isCandidateWindowOpen() const { return !candidates_.empty(); }

private:
    std::vector<CompositionNode> nodes_;
    std::vector<CompositionNode> recent_committed_;
    size_t cursor_index_ = 0;
    bool english_mode_ = false;
    std::string committed_output_;
    std::vector<CandidateItem> candidates_;

    std::unordered_map<std::string, std::vector<std::string>> zh_dict_;
    std::unordered_map<std::string, std::vector<std::string>> phrase_dict_;
    std::unordered_map<std::string, std::unordered_map<std::string, int>> phrase_scores_;
    std::unordered_set<std::string> en_dict_;
    std::vector<std::string> en_dict_order_;

    // 使用者詞頻記憶：key = 注音鍵碼(如 "y4" 或 "t;6|283")，value = { 字詞 -> 次數 }
    std::unordered_map<std::string, std::unordered_map<std::string, int>> user_freq_;
    std::string user_freq_path_;

    void initSampleDictionaries();
    void loadUserFrequency();
    void saveUserFrequency() const;
    void recordUserChoice(const std::string& key_seq, const std::string& text);
    int getUserScore(const std::string& key_seq, const std::string& text) const;
    std::vector<std::string> getSortedWords(const std::string& keys, const std::vector<std::string>& base_list) const;

    int getKeySlot(char key) const;
    bool isValidBopomofoSequence(const std::string& keys) const;
    std::string keysToBopomofoDisplay(const CompositionNode& node) const;
    void updateNodeDisplay(CompositionNode& node);
    void recomputeAllPhrases();
    void buildCandidatesAtCursor();
    void commitAll();
};
