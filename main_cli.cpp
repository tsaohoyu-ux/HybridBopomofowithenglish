#include <iostream>
#include <algorithm>
#include <termios.h>
#include <unistd.h>
#include "EngineCore.h"

struct TerminalRawMode {
    termios orig_termios;
    TerminalRawMode() {
        tcgetattr(STDIN_FILENO, &orig_termios);
        termios raw = orig_termios;
        raw.c_lflag &= ~(ECHO | ICANON);
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
    }
    ~TerminalRawMode() {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios);
    }
};

void renderScreen(HybridBopomofoEngine& engine, const std::string& history, size_t cand_page) {
    std::cout << "\033[2J\033[H";
    std::cout << "=== 即時中英混打引擎測試 (請確認 Mac 系統輸入法為 ABC) ===\n";
    std::cout << "操作：直接打字 | 左右鍵移動 | 下鍵選字(再按上下鍵或 -/= 翻頁) | Enter上屏 | Ctrl+C 離開\n";
    std::cout << "--------------------------------------------------------------------------\n";
    std::cout << "已上屏內容: " << history << "\n";
    std::cout << "組字編輯區: " << engine.getCompositionText() << "\n";

    if (engine.isCandidateWindowOpen()) {
        const auto& cands = engine.getCandidates();
        const size_t page_size = 9;
        size_t total_pages = (cands.size() + page_size - 1) / page_size;
        size_t start_idx = cand_page * page_size;
        size_t end_idx = std::min(start_idx + page_size, cands.size());

        std::cout << "候選字視窗 (第 " << (cand_page + 1) << "/" << total_pages << " 頁): ";
        for (size_t i = start_idx; i < end_idx; ++i) {
            std::cout << "[" << (i - start_idx + 1) << "]" << cands[i].text << "  ";
        }
        std::cout << "\n";
    }
    std::cout << std::flush;
}

int main() {
    TerminalRawMode raw_mode;
    HybridBopomofoEngine engine;
    std::string history;
    size_t cand_page = 0;

    renderScreen(engine, history, cand_page);

    char c;
    while (read(STDIN_FILENO, &c, 1) == 1) {
        if (c == 3) break;

        if (c == 27) {
            char seq[2];
            if (read(STDIN_FILENO, &seq[0], 1) == 1 && read(STDIN_FILENO, &seq[1], 1) == 1) {
                if (seq[0] == '[') {
                    if (seq[1] == 'A') { // 上方向鍵：候選窗開啟時往上一頁
                        if (engine.isCandidateWindowOpen() && cand_page > 0) cand_page--;
                    } else if (seq[1] == 'B') { // 下方向鍵：開啟候選窗，或往下一頁
                        if (!engine.isCandidateWindowOpen()) {
                            engine.processKey(0, false, false, false, false, true);
                            cand_page = 0;
                        } else {
                            size_t total_pages = (engine.getCandidates().size() + 8) / 9;
                            if (cand_page + 1 < total_pages) cand_page++;
                        }
                    } else if (seq[1] == 'C') {
                        cand_page = 0;
                        engine.processKey(0, false, false, false, true, false);
                    } else if (seq[1] == 'D') {
                        cand_page = 0;
                        engine.processKey(0, false, false, true, false, false);
                    }
                }
            }
        } else if (engine.isCandidateWindowOpen()) {
            const auto& cands = engine.getCandidates();
            size_t total_pages = (cands.size() + 8) / 9;

            if (c >= '1' && c <= '9') {
                size_t target_idx = cand_page * 9 + (c - '1');
                if (target_idx < cands.size()) {
                    engine.selectCandidate(target_idx);
                    cand_page = 0;
                }
            } else if (c == '=' || c == ']') { // 下一頁
                if (cand_page + 1 < total_pages) cand_page++;
            } else if (c == '-' || c == '[') { // 上一頁
                if (cand_page > 0) cand_page--;
            } else if (c == 127 || c == 8) {
                cand_page = 0;
                engine.processKey(0, true, false, false, false, false);
            } else if (c == '\r' || c == '\n') {
                cand_page = 0;
                engine.processKey(0, false, true, false, false, false);
                history += engine.popCommittedText();
            } else if (c >= 32 && c <= 126) {
                cand_page = 0;
                engine.processKey(c, false, false, false, false, false);
            }
        } else {
            cand_page = 0;
            if (c == 127 || c == 8) {
                engine.processKey(0, true, false, false, false, false);
            } else if (c == '\r' || c == '\n') {
                engine.processKey(0, false, true, false, false, false);
                history += engine.popCommittedText();
            } else if (c >= 32 && c <= 126) {
                engine.processKey(c, false, false, false, false, false);
            }
        }

        renderScreen(engine, history, cand_page);
    }
    return 0;
}
