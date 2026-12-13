#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

#include "EngineCore.h"
#include <cctype>
#include <fstream>
#include <string>
#include <vector>

struct UiScaleConfig {
    float hintFontSize = 18.0f;
    float candFontSize = 20.0f;
};

static std::string getConfigFilePath() {
    const char* home = getenv("USERPROFILE");
    if (!home) home = getenv("APPDATA");
    if (!home) return "ui_config.txt";
    return std::string(home) + "/.config/HybridBopomofo/ui_config.txt";
}

static UiScaleConfig loadUiScaleConfig() {
    UiScaleConfig cfg;
    std::ifstream ifs(getConfigFilePath());
    std::string line;
    bool firstLine = true;
    while (std::getline(ifs, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ')) {
            line.pop_back();
        }
        if (line.empty()) continue;
        if (line.rfind("hint_font_size=", 0) == 0) {
            try {
                float v = std::stof(line.substr(15));
                if (v >= 10.0f && v <= 72.0f) cfg.hintFontSize = v;
            } catch (...) {}
        } else if (line.rfind("cand_font_size=", 0) == 0) {
            try {
                float v = std::stof(line.substr(15));
                if (v >= 10.0f && v <= 72.0f) cfg.candFontSize = v;
            } catch (...) {}
        } else if (firstLine) {
            try {
                float v = std::stof(line);
                if (v >= 10.0f && v <= 72.0f) {
                    cfg.hintFontSize = v;
                    cfg.candFontSize = v;
                }
            } catch (...) {}
        }
        firstLine = false;
    }
    return cfg;
}

static std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (len <= 0) return L"";
    std::wstring ws(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &ws[0], len);
    return ws;
}

static void sendUnicodeText(const std::string& utf8Text) {
    std::wstring wtext = utf8ToWide(utf8Text);
    if (wtext.empty()) return;

    std::vector<INPUT> inputs;
    inputs.reserve(wtext.size() * 2);
    for (wchar_t wc : wtext) {
        INPUT down = {};
        down.type = INPUT_KEYBOARD;
        down.ki.wScan = wc;
        down.ki.dwFlags = KEYEVENTF_UNICODE;
        inputs.push_back(down);

        INPUT up = down;
        up.ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
        inputs.push_back(up);
    }
    SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
}

static void drawRoundedDarkCard(Gdiplus::Graphics& g, float w, float h, float radius) {
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::GraphicsPath path;
    float d = radius * 2.0f;
    path.AddArc(0.0f, 0.0f, d, d, 180.0f, 90.0f);
    path.AddArc(w - d, 0.0f, d, d, 270.0f, 90.0f);
    path.AddArc(w - d, h - d, d, d, 0.0f, 90.0f);
    path.AddArc(0.0f, h - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();

    Gdiplus::SolidBrush bgBrush(Gdiplus::Color(235, 30, 32, 38));
    Gdiplus::Pen borderPen(Gdiplus::Color(110, 255, 255, 255), 1.0f);
    g.FillPath(&bgBrush, &path);
    g.DrawPath(&borderPen, &path);
}

static HWND g_hintWnd = nullptr;
static HWND g_candWnd = nullptr;
static HHOOK g_kbdHook = nullptr;
static bool g_imeEnabled = true;
static bool g_candOpen = false;
static size_t g_candHighlight = 0;
static std::wstring g_hintText;
static std::vector<std::wstring> g_candItems;
static HybridBopomofoEngine g_engine;

static void hideOverlays() {
    if (g_hintWnd) ShowWindow(g_hintWnd, SW_HIDE);
    if (g_candWnd) ShowWindow(g_candWnd, SW_HIDE);
    g_candOpen = false;
    g_candHighlight = 0;
}

static void resetEngineState() {
    while (!g_engine.getRawCompositionText().empty()) {
        size_t beforeLen = g_engine.getRawCompositionText().size();
        g_engine.processKey(0, true, false, false, false, false);
        if (g_engine.getRawCompositionText().size() >= beforeLen) break;
    }
    hideOverlays();
}

static void refreshOverlays() {
    if (!g_imeEnabled) {
        hideOverlays();
        return;
    }
    POINT pt;
    GetCursorPos(&pt);
    UiScaleConfig cfg = loadUiScaleConfig();

    std::string hint = g_engine.getPhoneticHintText();
    std::string comp = g_engine.getRawCompositionText();
    std::string displayHint = !hint.empty() ? hint : comp;
    const auto& cands = g_engine.getCandidates();

    if (!displayHint.empty()) {
        g_hintText = utf8ToWide(displayHint);
        int padX = static_cast<int>(cfg.hintFontSize * 0.9f);
        int padY = static_cast<int>(cfg.hintFontSize * 0.45f);
        int w = std::max(static_cast<int>(cfg.hintFontSize * 2.8f),
                         static_cast<int>(g_hintText.size() * cfg.hintFontSize * 1.3f) + padX * 2);
        int h = static_cast<int>(cfg.hintFontSize * 1.5f) + padY * 2;
        SetWindowPos(g_hintWnd, HWND_TOPMOST, pt.x + 14, pt.y + 14, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(g_hintWnd, nullptr, TRUE);
    } else {
        ShowWindow(g_hintWnd, SW_HIDE);
    }

    if (g_candOpen && !cands.empty()) {
        g_candItems.clear();
        for (size_t i = 0; i < cands.size() && i < 9; ++i) {
            g_candItems.push_back(std::to_wstring(i + 1) + L". " + utf8ToWide(cands[i].text));
        }
        if (g_candHighlight >= g_candItems.size()) g_candHighlight = 0;
        int rowH = static_cast<int>(cfg.candFontSize * 1.65f);
        int pad = static_cast<int>(cfg.candFontSize * 0.6f);
        int w = std::max(180, static_cast<int>(cfg.candFontSize * 9.0f));
        int h = static_cast<int>(g_candItems.size()) * rowH + pad * 2;
        SetWindowPos(g_candWnd, HWND_TOPMOST, pt.x + 14, pt.y + 44, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(g_candWnd, nullptr, TRUE);
    } else {
        ShowWindow(g_candWnd, SW_HIDE);
    }
}

static void commitCurrentText() {
    std::string text = g_engine.getRawCompositionText();
    if (!text.empty()) {
        sendUnicodeText(text);
    }
    resetEngineState();
}

static bool g_shiftPending = false;

static LRESULT CALLBACK LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION) {
        const KBDLLHOOKSTRUCT* kbdShift = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);
        if ((kbdShift->flags & LLKHF_INJECTED) == 0) {
            bool isShiftVk = (kbdShift->vkCode == VK_LSHIFT || kbdShift->vkCode == VK_RSHIFT || kbdShift->vkCode == VK_SHIFT);
            bool ctrlNow = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
            bool altNow = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;

            if (isShiftVk) {
                if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
                    if (!ctrlNow && !altNow) g_shiftPending = true;
                    else g_shiftPending = false;
                } else if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) {
                    if (g_shiftPending && !ctrlNow && !altNow) {
                        g_shiftPending = false;
                        if (g_imeEnabled) {
                            g_engine.toggleEnglishMode();
                            if (g_engine.isEnglishMode()) {
                                resetEngineState();
                            } else {
                                refreshOverlays();
                            }
                        }
                    }
                }
            } else if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
                g_shiftPending = false;
            }
        }
    }

    if (nCode == HC_ACTION && (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)) {
        const KBDLLHOOKSTRUCT* kbd = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);
        if ((kbd->flags & LLKHF_INJECTED) != 0) {
            return CallNextHookEx(g_kbdHook, nCode, wParam, lParam);
        }

        bool ctrlDown = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
        bool altDown = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
        bool shiftDown = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;

        if (ctrlDown && altDown && kbd->vkCode == 'H') {
            g_imeEnabled = !g_imeEnabled;
            if (!g_imeEnabled) {
                resetEngineState();
            } else {
                refreshOverlays();
            }
            return 1;
        }

        if (!g_imeEnabled || g_engine.isEnglishMode() || ctrlDown || altDown) {
            return CallNextHookEx(g_kbdHook, nCode, wParam, lParam);
        }

        const auto& cands = g_engine.getCandidates();
        std::string currentComp = g_engine.getRawCompositionText();

        if (g_candOpen && !cands.empty()) {
            if (kbd->vkCode >= '1' && kbd->vkCode <= '9') {
                size_t idx = static_cast<size_t>(kbd->vkCode - '1');
                if (idx < cands.size()) {
                    g_engine.selectCandidate(idx);
                    g_candOpen = false;
                    g_candHighlight = 0;
                    refreshOverlays();
                    return 1;
                }
            }
            if (kbd->vkCode == VK_DOWN) {
                g_candHighlight = (g_candHighlight + 1) % std::min<size_t>(cands.size(), 9);
                refreshOverlays();
                return 1;
            }
            if (kbd->vkCode == VK_UP) {
                size_t limit = std::min<size_t>(cands.size(), 9);
                g_candHighlight = (g_candHighlight + limit - 1) % limit;
                refreshOverlays();
                return 1;
            }
            if (kbd->vkCode == VK_RETURN || kbd->vkCode == VK_SPACE) {
                g_engine.selectCandidate(g_candHighlight);
                g_candOpen = false;
                g_candHighlight = 0;
                refreshOverlays();
                return 1;
            }
            if (kbd->vkCode == VK_ESCAPE) {
                g_candOpen = false;
                g_candHighlight = 0;
                refreshOverlays();
                return 1;
            }
        }

        if (!currentComp.empty()) {
            if (kbd->vkCode == VK_RETURN) {
                commitCurrentText();
                return 1;
            }
            if (kbd->vkCode == VK_ESCAPE) {
                resetEngineState();
                return 1;
            }
            if (kbd->vkCode == VK_BACK) {
                g_engine.processKey(0, true, false, false, false, false);
                refreshOverlays();
                return 1;
            }
            if (kbd->vkCode == VK_LEFT) {
                g_engine.processKey(0, false, false, true, false, false);
                refreshOverlays();
                return 1;
            }
            if (kbd->vkCode == VK_RIGHT) {
                g_engine.processKey(0, false, false, false, true, false);
                refreshOverlays();
                return 1;
            }
            if (kbd->vkCode == VK_DOWN && !cands.empty()) {
                g_candOpen = true;
                g_candHighlight = 0;
                refreshOverlays();
                return 1;
            }
        }

        char mappedChar = 0;
        if (kbd->vkCode == VK_SPACE) {
            mappedChar = ' ';
        } else if (kbd->vkCode >= 'A' && kbd->vkCode <= 'Z') {
            char ch = static_cast<char>(kbd->vkCode);
            mappedChar = shiftDown ? ch : static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        } else {
            BYTE keyState[256] = {};
            if (shiftDown) keyState[VK_SHIFT] = 0x80;
            WCHAR wbuf[4] = {};
            int r = ToUnicode(kbd->vkCode, kbd->scanCode, keyState, wbuf, 4, 0);
            if (r > 0 && wbuf[0] > 0 && wbuf[0] < 128) {
                mappedChar = static_cast<char>(wbuf[0]);
            }
        }

        if (mappedChar != 0) {
            bool consumed = g_engine.processKey(mappedChar, false, false, false, false, false);
            if (consumed) {
                refreshOverlays();
                return 1;
            }
        }
    }
    return CallNextHookEx(g_kbdHook, nCode, wParam, lParam);
}

static LRESULT CALLBACK HintWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        UiScaleConfig cfg = loadUiScaleConfig();
        Gdiplus::Graphics g(hdc);
        drawRoundedDarkCard(g, static_cast<float>(rc.right), static_cast<float>(rc.bottom), 8.0f);

        Gdiplus::FontFamily ff(L"Microsoft JhengHei UI");
        Gdiplus::Font font(&ff, cfg.hintFontSize, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush textBrush(Gdiplus::Color(255, 255, 255, 255));
        Gdiplus::StringFormat fmt;
        fmt.SetAlignment(Gdiplus::StringAlignmentCenter);
        fmt.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        Gdiplus::RectF box(0.0f, 0.0f, static_cast<float>(rc.right), static_cast<float>(rc.bottom));
        g.DrawString(g_hintText.c_str(), -1, &font, box, &fmt, &textBrush);
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

static LRESULT CALLBACK CandWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        UiScaleConfig cfg = loadUiScaleConfig();
        Gdiplus::Graphics g(hdc);
        drawRoundedDarkCard(g, static_cast<float>(rc.right), static_cast<float>(rc.bottom), 10.0f);

        Gdiplus::FontFamily ff(L"Microsoft JhengHei UI");
        Gdiplus::Font font(&ff, cfg.candFontSize, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        float rowH = cfg.candFontSize * 1.65f;
        float pad = cfg.candFontSize * 0.6f;

        for (size_t i = 0; i < g_candItems.size(); ++i) {
            float y = pad + static_cast<float>(i) * rowH;
            if (i == g_candHighlight) {
                Gdiplus::SolidBrush hiBrush(Gdiplus::Color(255, 10, 132, 255));
                Gdiplus::RectF hiRect(pad * 0.5f, y, static_cast<float>(rc.right) - pad, rowH);
                g.FillRectangle(&hiBrush, hiRect);
            }
            Gdiplus::SolidBrush textBrush(Gdiplus::Color(255, 245, 245, 247));
            Gdiplus::RectF rowRect(pad, y, static_cast<float>(rc.right) - pad * 2.0f, rowH);
            Gdiplus::StringFormat fmt;
            fmt.SetLineAlignment(Gdiplus::StringAlignmentCenter);
            g.DrawString(g_candItems[i].c_str(), -1, &font, rowRect, &fmt, &textBrush);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    Gdiplus::GdiplusStartupInput gdiStartup;
    ULONG_PTR gdiToken;
    Gdiplus::GdiplusStartup(&gdiToken, &gdiStartup, nullptr);

    WNDCLASSW wcHint = {};
    wcHint.lpfnWndProc = HintWndProc;
    wcHint.hInstance = hInst;
    wcHint.lpszClassName = L"HybridBopomofoHintClass";
    RegisterClassW(&wcHint);

    WNDCLASSW wcCand = {};
    wcCand.lpfnWndProc = CandWndProc;
    wcCand.hInstance = hInst;
    wcCand.lpszClassName = L"HybridBopomofoCandClass";
    RegisterClassW(&wcCand);

    DWORD exStyle = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    g_hintWnd = CreateWindowExW(exStyle, L"HybridBopomofoHintClass", L"", WS_POPUP, 0, 0, 140, 40, nullptr, nullptr, hInst, nullptr);
    g_candWnd = CreateWindowExW(exStyle, L"HybridBopomofoCandClass", L"", WS_POPUP, 0, 0, 220, 260, nullptr, nullptr, hInst, nullptr);

    g_kbdHook = SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKeyboardProc, hInst, 0);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_kbdHook) UnhookWindowsHookEx(g_kbdHook);
    Gdiplus::GdiplusShutdown(gdiToken);
    return 0;
}
#endif
