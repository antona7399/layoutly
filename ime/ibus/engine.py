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
            self.commit_text(IBus.Text.new_from_string(correct_word(self.buffer) + delimiter))
            self.buffer = ""
            self.update_preedit()
            return True
        return False

    def discard(self):
        self.buffer = ""
        self.update_preedit()

    def do_process_key_event(self, keyval, keycode, state):
        if state & IBus.ModifierType.RELEASE_MASK:
            return False

        if self.sensitive:
            self.discard()
            return False

        if state & (
            IBus.ModifierType.CONTROL_MASK
            | IBus.ModifierType.MOD1_MASK
            | IBus.ModifierType.SUPER_MASK
        ):
            self.flush()
            return False

        if not core.layoutly_is_enabled():
            self.flush()
            return False

        if keyval == IBus.BackSpace:
            if self.buffer:
                self.buffer = self.buffer[:-1]
                self.update_preedit()
                return True
            return False

        codepoint = Gdk.keyval_to_unicode(keyval)
        character = chr(codepoint) if codepoint else ""
        if character.isalpha():
            if len(self.buffer) >= 128:
                self.flush()
            self.buffer += character
            self.update_preedit()
            return True

        if character and self.buffer:
            self.flush(character)
            return True

        self.flush()
        return False

    def do_focus_out(self):
        self.flush()

    def do_set_content_type(self, purpose, hints):
        self.sensitive = purpose in (
            IBus.InputPurpose.PASSWORD,
            IBus.InputPurpose.PIN,
        )
        if self.sensitive:
            self.discard()

    def do_reset(self):
        self.flush()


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
