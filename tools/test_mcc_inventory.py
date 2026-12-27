"""Native tests for discovery heuristics. No game binaries or compiler required."""
import unittest
from collections import Counter

import capstone

import mcc_inventory as inventory


class LeafTests(unittest.TestCase):
    @staticmethod
    def decode(hex_code, targets=(), padding=0xcc):
        code = bytes.fromhex(hex_code)
        code += bytes([padding]) * (-len(code) % 16)
        decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
        return inventory.leaf_end(decoder, code, 0x1000, 0x1100, set(targets))

    def test_returns(self):
        self.assertEqual(self.decode("85 c9 74 02 33 c0 c3"), (0x1007, "ret"))
        self.assertEqual(self.decode("85 c9 74 03 33 c0 c3 8b c1 c3"), (0x100a, "ret"))
        self.assertEqual(self.decode("c2 00 00"), (0x1003, "ret"))
        self.assertEqual(self.decode("ff e0"), (0x1002, "jump"))
        self.assertEqual(self.decode("e9 fb 00 00 00"), (0x1005, "jump"))

    def test_incomplete(self):
        for example in ("c2 04 00", "c3 90", "cc 33 c0 c3", "50 58 c3", "48 83 ec 20 c3",
                        "e8 00 00 00 00 c3", "74 01 33 c0 c3", "33 c0 75 fd c3", "74 10 c3"):
            with self.subTest(example=example):
                self.assertIsNone(self.decode(example))
        self.assertIsNone(self.decode("c3", padding=0))

    def test_gap_boundaries(self):
        class Image:
            base = 0x1000
            data = b"\xc3" + b"\xcc" * 15 + b"\xcc" * 16 + b"\x33\xc0\xc3" + b"\xcc" * 13 + b"\xc3" * 16

            @staticmethod
            def section(name):
                return name, 0, 64, 64, 0

        self.assertEqual(inventory.leaf_bounds(Image(), {0x1030: 0x1040}, {0x1020: Counter(call=1)}),
                         {0x1000: (0x1001, "aligned", "ret"), 0x1020: (0x1023, "direct", "ret")})


class OwnerTests(unittest.TestCase):
    def test_interpolation(self):
        f = inventory.ORIGINAL + "a.cpp"
        bounds = {i: i + 1 for i in range(10)}
        homes = {1: f, 3: f, 6: "anniversary/a.cpp", 9: f}
        identified, guesses, held = inventory.bounded_owners(bounds, homes)
        self.assertEqual(identified, {1: "a.cpp", 3: "a.cpp", 9: "a.cpp"})
        self.assertEqual(guesses, {2: "a.cpp"})
        self.assertEqual(held, Counter({False: 1}))
        self.assertFalse(inventory.bounded_owners(bounds, homes, max_functions=0)[1])
        self.assertFalse(inventory.bounded_owners(bounds, homes, max_bytes=0)[1])

    def test_repeated_assertions(self):
        owners = {i: "a.cpp" for i in range(1, 5)}
        symbols = {i + 10: ("a.cpp", str(i)) for i in range(1, 6)}
        current = {i: {("a.cpp", 100 + i, str(i))} for i in owners}
        vista = {i + 10: {("a.cpp", 90 + i, str(i))} for i in owners}
        vista[15] = {("a.cpp", 104, "4")}
        # A different, more frequent shift in a distant block must not win here.
        for i in range(6, 11):
            owners[i] = "a.cpp"
            symbols[i + 10] = ("a.cpp", str(i))
            current[i] = {("a.cpp", 1000 + i, str(i))}
            vista[i + 10] = {("a.cpp", 1000 + i, str(i))}
        names, labels = inventory.assertion_hints(owners, current, symbols, vista)
        self.assertEqual(names[4], 14)
        self.assertEqual(labels[4], "line")

    def test_graph_votes(self):
        edges = [(1, 1, "call", 3), (2, 2, "jmp", 3), (1, 1, "lea", 4)]
        graph = inventory.call_graph(edges, {1, 2, 3, 4})
        self.assertEqual(graph[1], {3: {1, 2}})
        seeds = {1: 1, 2: 2}
        symbols = {i: ("a.cpp", str(i)) for i in range(1, 5)}
        _, labels = inventory.propagate({3: "a.cpp"}, symbols, seeds, graph, graph)
        self.assertEqual(labels, {3: "graph2"})
        _, labels = inventory.propagate({3: "b.cpp"}, symbols, seeds, graph, graph)
        self.assertFalse(labels)

    def test_ambiguity(self):
        self.assertEqual(inventory.mutual_best({(1, 5): 2, (1, 6): 2, (2, 7): 3,
                                                (3, 7): 3, (4, 8): 1}, 0.2, 0.8), {4: 8})


if __name__ == "__main__":
    unittest.main()
