"""VC7.1 handler, unwind map and two destructor actions in an asset-free image."""

import struct
import tempfile
import unittest
from pathlib import Path

from check_unwind import check_handler
from coff import Section, Symbol
from split import DIR32, REL32
from test_split import RDATA, TEXT, write_xbe
from test_verify_matches import compiled, word
from verify_matches import Addresses
from xbe import Xbe

ACTION = TEXT + 0x20
THUNK = ACTION + 9
INFO = RDATA + 24
FRAME = TEXT + 0x12
DESTROY = TEXT + 0x18
PROLOG = TEXT + 0x1C
LOAD_PREVIOUS = bytes.fromhex("64 a1 00 00 00 00")
PUBLISH_RECORD = bytes.fromhex("64 89 25 00 00 00 00")
FINISH_REGISTRATION = LOAD_PREVIOUS + b"\x50" + PUBLISH_RECORD


class UnwindTest(unittest.TestCase):
    def setUp(self):
        self.path = Path(self.enterContext(tempfile.TemporaryDirectory())) / "example.xbe"
        self.symbols = [
            Symbol("caller", 0, 1, 0x20, 2),
            Symbol("__ehhandler$caller", 9, 2, 0x20, 3),
            Symbol("__ehfuncinfo$caller", 24, 3, 0, 3),
            Symbol("$T1", 0, 3, 0, 3),
            Symbol("$L1", 0, 2, 0, 3),
            Symbol("$L2", 8, 2, 0, 3),
            Symbol("___CxxFrameHandler", 0, 0, 0x20, 2),
            Symbol("destroy", 0, 0, 0x20, 2),
            Symbol("__EH_prolog", 0, 0, 0x20, 2),
        ]
        self.names = [{"name": self.symbols[i].name, "addr": a, "public": i >= 6}
                      for i, a in ((1, THUNK), (2, INFO), (6, FRAME), (7, DESTROY), (8, PROLOG))]
        self.local = {"caller": {"address": TEXT, "size": 10, "scope": "global"},
                      "__ehhandler$caller": {"address": THUNK, "size": 10, "scope": "static"}}
        self.aliases = {}
        self.parent = b"\xb8" + word(THUNK) + b"\xe8" + word(PROLOG - TEXT - 10)
        self.cleanup = b"\x8d\x4d\xe8\xe9" + word(DESTROY - ACTION - 8) + b"\xc3"
        self.handler = b"\xb8" + word(INFO) + b"\xe9" + word(FRAME - THUNK - 10)
        self.table = struct.pack("<iIiIiI", -1, ACTION, 0, 0, 1, ACTION + 8)
        self.info = struct.pack("<7I", 0x19930520, 3, RDATA, 0, 0, 0, 0)
        code = b"\x8d\x4d\xe8\xe9" + bytes(4) + b"\xc3\xb8" + bytes(4) + b"\xe9" + bytes(4)
        data = struct.pack("<iIiIiI", -1, 0, 0, 0, 1, 0) + self.info[:8] + bytes(20)
        self.sections = [
            Section(".text", b"\xb8" + bytes(4) + b"\xe8" + bytes(4), [(1, 1, DIR32), (6, 8, REL32)], 10, 0),
            Section(".text", code, [(4, 7, REL32), (10, 2, DIR32), (15, 6, REL32)], len(code), 0),
            Section(".xdata$x", data, [(4, 4, DIR32), (20, 5, DIR32), (32, 3, DIR32)], len(data), 0),
        ]

    def check(self, base_names=None):
        write_xbe(self.path, text=self.parent.ljust(32, b"\xcc") + self.cleanup + self.handler,
                  rdata=self.table + self.info)
        obj = compiled(self.symbols, self.sections)
        addresses = Addresses(self.names, {"sample.obj": self.local}, self.aliases)
        mappings = {base: target for target, base in (base_names or {}).items()}
        return check_handler(Xbe(self.path), obj, {s.name: s for s in obj.functions()}, "__ehhandler$caller",
                             self.local, addresses, mappings, addresses.folded_locals(obj, self.local), base_names)

    def set_inline_parent(self, prefix, suffix):
        operand = len(prefix)
        code = prefix + bytes(4) + suffix
        self.sections[0] = Section(".text", code, [(operand, 1, DIR32)], len(code), 0)
        self.local["caller"]["size"] = len(code)
        self.parent = prefix + word(THUNK) + suffix

    def test_all_cleanup_bytes_and_relocations(self):
        self.assertEqual(self.check(), (2, 9, 1))
        self.cleanup = self.cleanup[:2] + b"\xc8" + self.cleanup[3:]
        with self.assertRaisesRegex(ValueError, r"instruction bytes differ at \+0x2"):
            self.check()

    def test_mapped_handler_and_parent_use_the_original_addresses(self):
        self.symbols[0] = self.symbols[0]._replace(name="compiled_caller")
        self.symbols[1] = self.symbols[1]._replace(name="__ehhandler$compiled_caller")
        self.symbols[2] = self.symbols[2]._replace(name="__ehfuncinfo$compiled_caller")
        base_names = {"caller": self.symbols[0].name, "__ehhandler$caller": self.symbols[1].name,
                      "__ehfuncinfo$caller": self.symbols[2].name}
        self.assertEqual(self.check(base_names), (2, 9, 1))

    def test_destructor_call_cannot_refer_to_a_private_namesake(self):
        next(n for n in self.names if n["name"] == "destroy")["public"] = False
        with self.assertRaisesRegex(ValueError, "cannot resolve destroy"):
            self.check()

    def test_inline_installation_and_prologue_call(self):
        self.parent = self.parent[:6] + word(PROLOG - TEXT - 11)
        with self.assertRaisesRegex(ValueError, "different prologue"):
            self.check()
        prefix = bytes.fromhex("55 8b ec 6a ff 68")  # frame, push -1, push handler
        self.set_inline_parent(prefix, FINISH_REGISTRATION)
        self.assertEqual(self.check(), (2, 9, 1))
        self.parent = prefix + word(THUNK + 1) + FINISH_REGISTRATION
        with self.assertRaisesRegex(ValueError, "different handler"):
            self.check()

    def test_inline_installation_allows_scheduled_instructions(self):
        # The COFF and linked parents need not otherwise match. Either can
        # load fs:[0] before or after pushing the handler.
        prefix = LOAD_PREVIOUS + bytes.fromhex("6a ff 68")
        self.set_inline_parent(prefix, bytes.fromhex("50 8b 45 08 85 c0") + PUBLISH_RECORD)
        self.parent = bytes.fromhex("55 8b ec 83 e4 f0 6a ff 68") + word(THUNK) + \
            FINISH_REGISTRATION
        self.local["caller"]["size"] = len(self.parent)
        self.assertEqual(self.check(), (2, 9, 1))

    def test_jump_can_skip_the_entire_handler_push(self):
        self.set_inline_parent(b"\x6a\xff\x68", FINISH_REGISTRATION)
        self.parent = b"\xeb\x05\x68" + word(THUNK) + b"\xc3"
        with self.assertRaisesRegex(ValueError, "linked parent.*handler installation"):
            self.check()

    def test_inline_installation_requires_a_straight_line_registration(self):
        prefix = bytes.fromhex("6a ff 68")
        for label, bad_prefix, bad_suffix in (
            ("branch before push", b"\x74\x07\x6a\xff\x68", FINISH_REGISTRATION),
            ("call after push", prefix, b"\xe8\0\0\0\0" + FINISH_REGISTRATION),
            ("return after push", prefix, b"\xc3" + FINISH_REGISTRATION),
            ("branch before publish", prefix, LOAD_PREVIOUS + b"\x50\xeb\x07" + PUBLISH_RECORD),
            ("truncated before publish", prefix, LOAD_PREVIOUS + b"\x50"),
            ("wrong state", b"\x6a\0\x68", FINISH_REGISTRATION),
            ("wrong link register", prefix, LOAD_PREVIOUS + b"\x51" + PUBLISH_RECORD),
            ("clobbered link register", prefix, LOAD_PREVIOUS + b"\x30\xc0\x50" + PUBLISH_RECORD),
            ("changed stack pointer", prefix, LOAD_PREVIOUS + b"\x50\x83\xc4\x04" + PUBLISH_RECORD),
            ("overwritten handler", prefix, LOAD_PREVIOUS + b"\x50\x89\x44\x24\x04" + PUBLISH_RECORD),
            ("wrong publish destination", prefix, FINISH_REGISTRATION[:-4] + word(4)),
        ):
            for linked in (False, True):
                with self.subTest(label=label, linked=linked):
                    good_prefix = b"\x90" * (len(bad_prefix) - len(prefix)) + prefix
                    if linked:
                        self.set_inline_parent(good_prefix, FINISH_REGISTRATION)
                        self.parent = bad_prefix + word(THUNK) + bad_suffix
                    else:
                        self.set_inline_parent(bad_prefix, bad_suffix)
                        self.parent = good_prefix + word(THUNK) + FINISH_REGISTRATION
                    self.local["caller"]["size"] = len(self.parent)
                    parent = "linked" if linked else "compiled"
                    with self.assertRaisesRegex(ValueError, rf"{parent} parent.*handler installation"):
                        self.check()

    def test_mov_displacement_is_not_an_inline_push(self):
        push = bytes.fromhex("6a ff 90 90 68")
        mov = bytes.fromhex("6a ff c7 45 68")
        for compiled_prefix, linked_prefix in ((push, mov), (mov, push)):
            self.set_inline_parent(compiled_prefix, FINISH_REGISTRATION)
            self.parent = linked_prefix + word(THUNK) + FINISH_REGISTRATION
            with self.subTest(prefix=linked_prefix), self.assertRaisesRegex(ValueError, "handler installation"):
                self.check()

    def test_each_state_and_the_linked_table_are_checked(self):
        saved = self.table
        for at in (0, 4, 8, 12, 16, 20):
            self.table = saved[:at] + word(123) + saved[at + 4:]
            with self.subTest(offset=at), self.assertRaisesRegex(ValueError, "unwind states differ"):
                self.check()
        self.table = saved
        self.info = self.info[:8] + word(INFO) + self.info[12:]
        with self.assertRaisesRegex(ValueError, "unwind states differ"):
            self.check()

    def test_unknown_layout_cannot_match_only_a_prefix(self):
        section = self.sections[2]
        for at, value in ((8, 1), (24, 0), (28, 4), (36, 1), (44, 1)):
            self.sections[2] = section._replace(data=section.data[:at] + word(value) + section.data[at + 4:])
            with self.subTest(offset=at), self.assertRaisesRegex(ValueError, "predecessor|unwind map"):
                self.check()

    def test_wrong_action_label_or_relocation(self):
        section = self.sections[2]
        for at, index, kind in ((4, 4, DIR32), (0, 4, DIR32), (12, 4, REL32), (12, 10, DIR32)):
            self.sections[2] = section._replace(relocations=section.relocations + [(at, index, kind)])
            with self.subTest(field=(at, index, kind)), self.assertRaises(ValueError):
                self.check()
        self.sections[2] = section
        self.symbols[5] = self.symbols[5]._replace(value=9)
        with self.assertRaisesRegex(ValueError, "cleanup label"):
            self.check()

    def test_folded_references_still_use_the_owning_objects_table(self):
        for index, address in ((1, THUNK), (2, INFO)):
            alias = self.symbols[index].name.replace("caller", "alias")
            self.aliases[self.symbols[index].name] = alias
            self.names[index - 1].update(name=alias, addr=address)
            self.symbols.append(Symbol(alias, 0, 0, 0x20, 2))
        self.sections[0].relocations[0] = (1, 9, DIR32)
        self.sections[1].relocations[1] = (10, 10, DIR32)
        self.assertEqual(self.check(), (2, 9, 1))
        section = self.sections[2]
        self.sections[2] = section._replace(data=section.data[:16] + word(0) + section.data[20:])
        with self.assertRaisesRegex(ValueError, "unwind states differ"):
            self.check()


if __name__ == "__main__":
    unittest.main()
