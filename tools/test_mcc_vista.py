"""Check the opt-in Vista header overlay without a compiler or game files."""

import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import mcc_vista


class VistaHeadersTest(unittest.TestCase):
    def test_headers_are_private_and_transitive(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            vista = root / "legacy"
            version = root / "mcc"
            build = root / "build"
            source = root / "example.cpp"
            source.write_text('#include "outer.h"\n')
            self.assertEqual(mcc_vista.include_options(source, build, version), [])
            self.assertFalse(build.exists())
            source.write_text(mcc_vista.MARKER + '\n#include "outer.h"\n')
            (version / "include").mkdir(parents=True)
            (version / "include/outer.h").write_text('#include "nested.h"\n')
            (vista / "tag_files").mkdir(parents=True)
            (vista / "outer.h").write_text('#include "wrong.h"\n')
            original = '#include "outer.h"\n#include "tag_files/string_ids.h"\n__asm int 3;\nint id = _string_id_used;\n'
            (vista / "nested.h").write_text(original)
            (vista / mcc_vista.ID_FILE).write_text('enum {\n_string_id_unused = 2,\n_string_id_used = 5,\n};\n')
            with patch.object(mcc_vista, "VISTA", vista):
                options = mcc_vista.include_options(source, build, version)
            generated = build / "vista"
            self.assertEqual(options, [f"/I{path}" for path in (version / "include", generated, vista)])
            self.assertEqual((vista / "nested.h").read_text(), original)
            self.assertIn("__debugbreak();", (generated / "nested.h").read_text())
            ids = (generated / mcc_vista.ID_FILE).read_text()
            self.assertIn("_string_id_used = 5", ids)
            self.assertNotIn("_string_id_unused", ids)

    def test_assertion_path(self):
        for base in (r'e:\\h2v\\main\\source', '..'):
            line = '#define FILE "' + base + r'\\ai\\actor.cpp"'
            converted = mcc_vista.assert_paths(line)
            self.assertEqual(converted, '#define FILE "' + mcc_vista.ASSERT_ROOT + r'\\ai\\actor.cpp"')


if __name__ == "__main__":
    unittest.main()
