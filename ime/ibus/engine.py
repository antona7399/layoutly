#!/usr/bin/env python3

import ctypes
import ctypes.util

import gi
gi.require_version("IBus", "1.0")
gi.require_version("Gdk", "4.0")
from gi.repository import Gdk, GLib, GObject, IBus


library_path = ctypes.util.find_library("layoutly_core")
if not library_path:
    raise RuntimeError("liblayoutly_core is not installed")
core = ctypes.CDLL(library_path)
core.layoutly_correct_word.argtypes = (
    ctypes.c_char_p,
    ctypes.c_char_p,
    ctypes.c_size_t,
)
core.layoutly_correct_word.restype = ctypes.c_int
core.layoutly_is_enabled.restype = ctypes.c_int
core.layoutly_is_undo_enabled.restype = ctypes.c_int
core.layoutly_is_spell_autocorrect_enabled.restype = ctypes.c_int
core.layoutly_set_spell_autocorrect.argtypes = (ctypes.c_int,)
core.layoutly_set_spell_autocorrect.restype = ctypes.c_int
core.layoutly_get_dictionary_pair.argtypes = (
    ctypes.c_char_p,
    ctypes.c_size_t,
    ctypes.c_char_p,
    ctypes.c_size_t,
)
core.layoutly_get_dictionary_pair.restype = ctypes.c_int
core.layoutly_get_hotkey.argtypes = (
    ctypes.c_char_p,
    ctypes.c_size_t,
    ctypes.POINTER(ctypes.c_int),
)
core.layoutly_get_hotkey.restype = ctypes.c_int
core.layoutly_spellcheck_text.argtypes = (
    ctypes.c_char_p,
    ctypes.c_char_p,
    ctypes.c_char_p,
    ctypes.c_int,
    ctypes.c_char_p,
    ctypes.c_size_t,
)
core.layoutly_spellcheck_text.restype = ctypes.c_int


def correct_word(word):
    source = word.encode("utf-8")
    output = ctypes.create_string_buffer(1024)
    if not core.layoutly_correct_word(source, output, len(output)):
        raise RuntimeError("layout correction failed")
    return output.value.decode("utf-8")


class LayoutlyEngine(IBus.Engine):
    __gtype_name__ = "LayoutlyEngine"

    def __init__(self):
        super().__init__()
        self.buffer = ""
        self.sensitive = False
        self.surrounding_text = ""
        self.surrounding_cursor = 0
        self.surrounding_anchor = 0
        self.surrounding_valid = False
        self.undo_original = ""
        self.undo_suffix = ""

    def update_preedit(self):
        text = IBus.Text.new_from_string(self.buffer)
        if self.buffer:
            attributes = IBus.AttrList()
            attributes.append(
                IBus.Attribute.new(
                    IBus.AttrType.UNDERLINE,
                    IBus.AttrUnderline.SINGLE,
                    0,
                    len(self.buffer),
                )
            )
            text.set_attributes(attributes)
        self.update_preedit_text(text, len(self.buffer), bool(self.buffer))

    def flush(self, delimiter=""):
        if self.buffer:
            original = self.buffer
            corrected = correct_word(original)
            self.commit_text(IBus.Text.new_from_string(corrected + delimiter))
            if (
                corrected != original
                and core.layoutly_is_undo_enabled()
                and self.surrounding_valid
            ):
                self.undo_original = original + delimiter
                self.undo_suffix = corrected + delimiter
            else:
                self.clear_undo()
            self.buffer = ""
            self.update_preedit()
            return True
        return False

    def clear_undo(self):
        self.undo_original = ""
        self.undo_suffix = ""

    def correct_spelling_at_cursor(self):
        if (
            not self.surrounding_valid
            or self.surrounding_cursor != self.surrounding_anchor
        ):
            return False
        before_cursor = self.surrounding_text[: self.surrounding_cursor]
        start = len(before_cursor)
        while start and before_cursor[start - 1].isalpha():
            start -= 1
        word = before_cursor[start:]
        if not word:
            return False

        first = ctypes.create_string_buffer(128)
        second = ctypes.create_string_buffer(128)
        corrected = ctypes.create_string_buffer(1024)
        if not core.layoutly_get_dictionary_pair(
            first, len(first), second, len(second)
        ):
            return False
        if not core.layoutly_spellcheck_text(
            word.encode("utf-8"),
            first.value,
            second.value,
            1,
            corrected,
            len(corrected),
        ):
            return False
        replacement = corrected.value.decode("utf-8")
        if replacement == word:
            return False

        self.delete_surrounding_text(-len(word), len(word))
        self.commit_text(IBus.Text.new_from_string(replacement))
        self.undo_original = word
        self.undo_suffix = replacement
        return True

    def handle_hotkey(self, keyval, state):
        if keyval != Gdk.KEY_space:
            return False
        shortcut = ctypes.create_string_buffer(128)
        action = ctypes.c_int()
        if not core.layoutly_get_hotkey(shortcut, len(shortcut), ctypes.byref(action)):
            return False
        ctrl = bool(state & IBus.ModifierType.CONTROL_MASK)
        shift = bool(state & IBus.ModifierType.SHIFT_MASK)
        alt = bool(state & IBus.ModifierType.MOD1_MASK)
        configured = shortcut.value.decode("utf-8")
        matches = (
            (configured == "Ctrl+Shift+Space" and ctrl and shift and not alt)
            or (configured == "Ctrl+Alt+Space" and ctrl and alt and not shift)
            or (configured == "Alt+Shift+Space" and alt and shift and not ctrl)
        )
        if not matches:
            return False

        self.clear_undo()
        if action.value == 0:
            core.layoutly_set_spell_autocorrect(
                int(not core.layoutly_is_spell_autocorrect_enabled())
            )
        elif action.value == 1:
            self.correct_spelling_at_cursor()
        return True

    def undo(self):
        if (
            not core.layoutly_is_undo_enabled()
            or not self.undo_original
            or not self.undo_suffix
            or self.buffer
            or not self.surrounding_valid
            or self.surrounding_cursor != self.surrounding_anchor
        ):
            return False

        before_cursor = self.surrounding_text[: self.surrounding_cursor]
        if not before_cursor.endswith(self.undo_suffix):
            return False

        count = len(self.undo_suffix)
        self.delete_surrounding_text(-count, count)
        self.commit_text(IBus.Text.new_from_string(self.undo_original))
        self.clear_undo()
        return True

    def discard(self):
        self.buffer = ""
        self.clear_undo()
        self.update_preedit()

    def do_process_key_event(self, keyval, keycode, state):
        if state & IBus.ModifierType.RELEASE_MASK:
            return False

        if self.sensitive:
            self.discard()
            return False

        if (
            keyval in (Gdk.KEY_z, Gdk.KEY_Z)
            and state & IBus.ModifierType.CONTROL_MASK
            and not state & IBus.ModifierType.SHIFT_MASK
            and self.undo()
        ):
            return True

        if self.handle_hotkey(keyval, state):
            return True

        if state & (
            IBus.ModifierType.CONTROL_MASK
            | IBus.ModifierType.MOD1_MASK
            | IBus.ModifierType.SUPER_MASK
        ):
            self.clear_undo()
            self.flush()
            return False

        if not core.layoutly_is_enabled():
            self.clear_undo()
            self.flush()
            return False

        if keyval == IBus.BackSpace:
            self.clear_undo()
            if self.buffer:
                self.buffer = self.buffer[:-1]
                self.update_preedit()
                return True
            return False

        codepoint = Gdk.keyval_to_unicode(keyval)
        character = chr(codepoint) if codepoint else ""
        if character.isalpha():
            self.clear_undo()
            if len(self.buffer) >= 128:
                self.flush()
            self.buffer += character
            self.update_preedit()
            return True

        self.clear_undo()
        if character and self.buffer:
            self.flush(character)
            return True

        self.flush()
        return False

    def do_focus_out(self):
        self.flush()
        self.clear_undo()

    def do_set_surrounding_text(self, text, cursor_pos, anchor_pos):
        self.surrounding_text = text.get_text()
        self.surrounding_cursor = cursor_pos
        self.surrounding_anchor = anchor_pos
        self.surrounding_valid = True

    def do_set_content_type(self, purpose, hints):
        self.sensitive = purpose in (
            IBus.InputPurpose.PASSWORD,
            IBus.InputPurpose.PIN,
        )
        if self.sensitive:
            self.discard()

    def do_reset(self):
        self.flush()
        self.clear_undo()


class LayoutlyApplication:
    def __init__(self):
        self.loop = GLib.MainLoop()
        self.bus = IBus.Bus()
        self.bus.connect("disconnected", self.on_disconnected)
        self.factory = IBus.Factory.new(self.bus.get_connection())
        self.factory.add_engine("layoutly", GObject.type_from_name("LayoutlyEngine"))
        self.bus.request_name("org.freedesktop.IBus.Layoutly", 0)

    def on_disconnected(self, bus):
        self.loop.quit()

    def run(self):
        self.loop.run()


def main():
    IBus.init()
    LayoutlyApplication().run()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
