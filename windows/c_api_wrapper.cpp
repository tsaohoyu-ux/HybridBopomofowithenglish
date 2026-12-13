#include "EngineCore.h"
#include <string>
#include <vector>
#include <cstdint>

#ifdef _WIN32
#define HB_EXPORT extern "C" __declspec(dllexport)
#else
#define HB_EXPORT extern "C"
#endif

static HybridBopomofoEngine* g_engine = nullptr;
static std::string g_last_str;

HB_EXPORT void hb_init() {
    if (!g_engine) {
        g_engine = new HybridBopomofoEngine();
    }
}

HB_EXPORT void hb_destroy() {
    delete g_engine;
    g_engine = nullptr;
}

HB_EXPORT void hb_reset() {
    if (g_engine) {
        delete g_engine;
        g_engine = new HybridBopomofoEngine();
    }
}

HB_EXPORT int hb_process_key(
    char key,
    int is_backspace,
    int is_enter,
    int is_left,
    int is_right,
    int is_down
) {
    if (!g_engine) hb_init();
    return g_engine->processKey(
        key,
        is_backspace != 0,
        is_enter != 0,
        is_left != 0,
        is_right != 0,
        is_down != 0
    ) ? 1 : 0;
}

HB_EXPORT void hb_toggle_english_mode() {
    if (!g_engine) hb_init();
    g_engine->toggleEnglishMode();
}

HB_EXPORT void hb_set_english_mode(int enabled) {
    if (!g_engine) hb_init();
    g_engine->setEnglishMode(enabled != 0);
}

HB_EXPORT int hb_is_english_mode() {
    if (!g_engine) hb_init();
    return g_engine->isEnglishMode() ? 1 : 0;
}

HB_EXPORT void hb_select_candidate(size_t index) {
    if (!g_engine) hb_init();
    g_engine->selectCandidate(index);
}

HB_EXPORT const char* hb_get_composition_text() {
    if (!g_engine) return "";
    g_last_str = g_engine->getCompositionText();
    return g_last_str.c_str();
}

HB_EXPORT const char* hb_pop_committed_text() {
    if (!g_engine) return "";
    g_last_str = g_engine->popCommittedText();
    return g_last_str.c_str();
}

HB_EXPORT size_t hb_get_cursor_char_offset() {
    if (!g_engine) return 0;
    return g_engine->getCursorCharOffset();
}

HB_EXPORT int hb_is_candidate_window_open() {
    if (!g_engine) return 0;
    return g_engine->isCandidateWindowOpen() ? 1 : 0;
}

HB_EXPORT size_t hb_get_candidate_count() {
    if (!g_engine) return 0;
    return g_engine->getCandidates().size();
}

HB_EXPORT const char* hb_get_candidate_text(size_t index) {
    if (!g_engine) return "";
    const auto& cands = g_engine->getCandidates();
    if (index >= cands.size()) return "";
    g_last_str = cands[index].text;
    return g_last_str.c_str();
}
