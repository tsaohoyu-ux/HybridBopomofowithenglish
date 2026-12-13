import ctypes
import os
import sys

# 載入 PIME 基礎類別
from textService import TextService, VK_BACK, VK_RETURN, VK_LEFT, VK_RIGHT, VK_DOWN, VK_SHIFT, VK_ESCAPE, VK_SPACE

CURRENT_DIR = os.path.dirname(os.path.abspath(__file__))
DLL_PATH = os.path.join(CURRENT_DIR, "HybridBopomofoCore.dll")


class HybridBopomofoCore:
    def __init__(self):
        # 確保 C++ 核心載入時能找到同資料夾內的 phrase_dict_weighted.txt
        self._dll = ctypes.CDLL(DLL_PATH)

        self._dll.hb_init.restype = None
        self._dll.hb_destroy.restype = None
        self._dll.hb_reset.restype = None

        self._dll.hb_process_key.argtypes = [
            ctypes.c_char,
            ctypes.c_int,
            ctypes.c_int,
            ctypes.c_int,
            ctypes.c_int,
            ctypes.c_int,
        ]
        self._dll.hb_process_key.restype = ctypes.c_int

        self._dll.hb_toggle_english_mode.restype = None
        self._dll.hb_set_english_mode.argtypes = [ctypes.c_int]
        self._dll.hb_is_english_mode.restype = ctypes.c_int

        self._dll.hb_select_candidate.argtypes = [ctypes.c_size_t]
        self._dll.hb_get_composition_text.restype = ctypes.c_char_p
        self._dll.hb_pop_committed_text.restype = ctypes.c_char_p
        self._dll.hb_get_cursor_char_offset.restype = ctypes.c_size_t
        self._dll.hb_is_candidate_window_open.restype = ctypes.c_int
        self._dll.hb_get_candidate_count.restype = ctypes.c_size_t
        self._dll.hb_get_candidate_text.argtypes = [ctypes.c_size_t]
        self._dll.hb_get_candidate_text.restype = ctypes.c_char_p

        prev_cwd = os.getcwd()
        try:
            os.chdir(CURRENT_DIR)
            self._dll.hb_init()
        finally:
            os.chdir(prev_cwd)

    def reset(self):
        prev_cwd = os.getcwd()
        try:
            os.chdir(CURRENT_DIR)
            self._dll.hb_reset()
        finally:
            os.chdir(prev_cwd)

    def process_key(self, ch, is_backspace=False, is_enter=False, is_left=False, is_right=False, is_down=False):
        key_byte = ch.encode("ascii", errors="ignore")[:1] if ch else b"\x00"
        if not key_byte:
            key_byte = b"\x00"
        return bool(
            self._dll.hb_process_key(
                key_byte,
                int(is_backspace),
                int(is_enter),
                int(is_left),
                int(is_right),
                int(is_down),
            )
        )

    def toggle_english_mode(self):
        self._dll.hb_toggle_english_mode()

    def is_english_mode(self):
        return bool(self._dll.hb_is_english_mode())

    def select_candidate(self, index):
        self._dll.hb_select_candidate(index)

    def get_composition_text(self):
        raw = self._dll.hb_get_composition_text()
        return raw.decode("utf-8", errors="replace") if raw else ""

    def pop_committed_text(self):
        raw = self._dll.hb_pop_committed_text()
        return raw.decode("utf-8", errors="replace") if raw else ""

    def get_cursor_char_offset(self):
        return int(self._dll.hb_get_cursor_char_offset())

    def is_candidate_window_open(self):
        return bool(self._dll.hb_is_candidate_window_open())

    def get_candidates(self):
        count = int(self._dll.hb_get_candidate_count())
        result = []
        for i in range(count):
            raw = self._dll.hb_get_candidate_text(i)
            result.append(raw.decode("utf-8", errors="replace") if raw else "")
        return result


class HybridBopomofoTextService(TextService):
    def __init__(self, client):
        super().__init__(client)
        self.engine = HybridBopomofoCore()
        self._last_key_was_shift = False

    def onActivate(self):
        super().onActivate()
        self.setSelKeys("123456789")
        self.engine.reset()

    def onDeactivate(self):
        self.engine.reset()
        super().onDeactivate()

    def onCompositionTerminated(self, forced):
        super().onCompositionTerminated(forced)
        self.engine.reset()

    def filterKeyDown(self, keyEvent):
        vk = keyEvent.keyCode
        # 偵測 Shift 單按切換中英混打
        if vk == VK_SHIFT:
            self._last_key_was_shift = True
            return False
        self._last_key_was_shift = False

        # 若目前正在組字或候選窗開啟，攔截常用控制鍵
        comp = self.engine.get_composition_text()
        if comp or self.engine.is_candidate_window_open():
            if vk in (VK_BACK, VK_RETURN, VK_LEFT, VK_RIGHT, VK_DOWN, VK_SPACE, VK_ESCAPE):
                return True

        # 可見 ASCII 字元交給 onKeyDown 處理
        if 32 <= keyEvent.charCode <= 126:
            return True
        return False

    def filterKeyUp(self, keyEvent):
        if keyEvent.keyCode == VK_SHIFT and self._last_key_was_shift:
            self._last_key_was_shift = False
            self.engine.toggle_english_mode()
            return True
        return False

    def onKeyDown(self, keyEvent):
        vk = keyEvent.keyCode

        if vk == VK_ESCAPE:
            self.engine.reset()
            self._sync_ui()
            return True

        # 候選視窗開啟時，數字鍵 1~9 直接選字
        if self.engine.is_candidate_window_open():
            if ord("1") <= keyEvent.charCode <= ord("9"):
                idx = keyEvent.charCode - ord("1")
                self.engine.select_candidate(idx)
                self._sync_ui()
                return True

        ch = chr(keyEvent.charCode) if 32 <= keyEvent.charCode <= 126 else ""
        handled = self.engine.process_key(
            ch,
            is_backspace=(vk == VK_BACK),
            is_enter=(vk == VK_RETURN),
            is_left=(vk == VK_LEFT),
            is_right=(vk == VK_RIGHT),
            is_down=(vk == VK_DOWN),
        )
        self._sync_ui()
        return handled

    def _sync_ui(self):
        committed = self.engine.pop_committed_text()
        if committed:
            self.setCommitString(committed)

        comp = self.engine.get_composition_text()
        self.setCompositionString(comp)
        if comp:
            self.setCompositionCursor(self.engine.get_cursor_char_offset())

        if self.engine.is_candidate_window_open():
            cands = self.engine.get_candidates()
            self.setCandidateList(cands[:9])
            self.setShowCandidates(True)
        else:
            self.setShowCandidates(False)
