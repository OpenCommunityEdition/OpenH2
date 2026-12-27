import struct
import tempfile
import unittest
from unittest.mock import patch
from pathlib import Path
from types import SimpleNamespace

import mcc_unwind as unwind


class TestUnwind(unittest.TestCase):
    def test_padded_handler(self):
        data = bytearray(112)
        struct.pack_into("<4B", data, 0, 0x11, 2, 3, 0)
        struct.pack_into("<II", data, 12, 0x888, 24)
        struct.pack_into("<III", data, 24, 0x19930522, 2, 64)
        struct.pack_into("<iIiI", data, 64, -1, 0x120, 0, 0x130)
        image = SimpleNamespace(data=data, base=0x1000, offset=lambda x: x)
        self.assertEqual(unwind.actions(image, 0x1000), [(-1, 0x1120), (0, 0x1130)])
        data[24] ^= 1
        with self.assertRaises(ValueError):
            unwind.actions(image, 0x1000)

    def test_cleanup_slot_is_not_the_function_number(self):
        states = [(-1, 0x1000), (0, 0x1010)]
        emitted = [(-1, "?dtor$2@A"), (0, "?dtor$0@A")]
        self.assertEqual(unwind.verify_state(states, emitted, 1, 0x1010), "?dtor$0@A")
        with self.assertRaises(ValueError):
            unwind.verify_state(states, emitted, 0, 0x1010)
        with self.assertRaises(ValueError):
            unwind.verify_state(states, emitted[:-1], 0, 0x1000)
        with self.assertRaises(ValueError):
            unwind.verify_state(states, [(-1, "?dtor$0@A"), (-1, "?dtor$1@A")], 0, 0x1000)

    def test_cleanup_addresses(self):
        original = [(-1, 0x1000), (0, 0x1010), (1, None)]
        emitted = [(-1, "?dtor$2@A"), (0, "?dtor$0@A"), (1, 0)]
        self.assertEqual(unwind.cleanup_addresses(original, emitted),
                         {"?dtor$2@A": 0x1000, "?dtor$0@A": 0x1010})
        with self.assertRaises(ValueError):
            unwind.cleanup_addresses(original, emitted[:-1])
        with self.assertRaises(ValueError):
            unwind.cleanup_addresses(original, [emitted[0], emitted[0], emitted[2]])
        with self.assertRaises(ValueError):
            unwind.cleanup_addresses(original, [emitted[0], emitted[1], emitted[0]])

    def test_adjacent_vcall(self):
        owner = "??0c_menu@@QEAA@XZ"
        thunk = "??_9c_menu@@$BNA@AA"
        vcall = bytes.fromhex("48 8b 01 ff a0 d0 00 00 00")
        code = bytes.fromhex("48 8d 05 00 00 00 00")
        objects = {owner: (code, [(3, 4, thunk, None)]), thunk: (vcall, [])}
        image = SimpleNamespace(base=0, offset=lambda x: x, data=bytes(9) + b"\xcc" * 3 + vcall)
        ranges = SimpleNamespace(image=image, boundary=lambda a, size: a == 0 and size == 21)

        def functions(_, names):
            for name in names:
                yield name, *objects[name]

        def check(address=12):
            return unwind.adjacent_vcall(ranges, None, {thunk: address}, owner, 0, 9)

        with patch.object(unwind.mcc, "object_functions", functions):
            self.assertTrue(check())
            self.assertFalse(check(16))
            image.data = bytes(12) + vcall
            self.assertFalse(check())
            image.data = bytes(9) + b"\xcc" * 3 + bytes(len(vcall))
            self.assertFalse(check())
            image.data = bytes(9) + b"\xcc" * 3 + vcall
            objects[owner] = code, []
            self.assertFalse(check())

    def test_notes(self):
        line = "# 120 ~c_slot2<c_list> by owner 200 unwind 300 state 12 cleanup 400\n"
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "map.txt"
            path.write_text(line)
            self.assertEqual(list(unwind.notes(path)), [(0x120, "~c_slot2<c_list>", 0x200, 0x300, 12, 0x400)])
            path.write_text(line * 2)
            with self.assertRaises(ValueError):
                list(unwind.notes(path))
            path.write_text("")
            with self.assertRaises(ValueError):
                list(unwind.notes(path))

    def test_reject_generated_symbols(self):
        for name in ("??_Gc_list@@", "?dtor$2", "??0c_list@@"):
            with self.assertRaises(ValueError):
                unwind.destructor_label(name)
        label = unwind.destructor_label("??1?$c_slot2@Vc_list@@PEAUs_event_record@@J@@QEAA@XZ")
        self.assertEqual(label, "~c_slot2<c_list>")


if __name__ == "__main__":
    unittest.main()
