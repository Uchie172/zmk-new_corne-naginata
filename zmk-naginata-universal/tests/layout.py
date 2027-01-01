import hashlib
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from generate import compile_layout


class LayoutTest(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.layout = Path(work.name) / "test"
        shutil.copytree(ROOT / "layouts/sadie", self.layout)

    def change(self, name, old, new):
        path = self.layout / (name+".yaml")
        before = path.read_text()
        self.assertIn(old,before)
        path.write_text(before.replace(old,new,1))

    def test_stable(self):
        data = compile_layout(self.layout)
        for path, content in data.items():
            self.assertEqual(content,(ROOT/"generated"/path).read_text())
        # v0.1.1 dictionary, excluding formatting and comments.
        table = data["ng_layout.inc"].strip().replace('" "', '"<SP>"').replace(" ", "")
        self.assertEqual(len(table.splitlines()),232)
        self.assertEqual(hashlib.sha256(table.encode()).hexdigest(),
                         "06f3008f95f4cf01c397ef3e31a50cd1973aceeb492c14624a3395e0e7ee8f6f")

    def test_remap(self):
        self.change("edit","Y: HOME","Y: COPY")
        self.change("kana",'W: "ki"','W: "te"')
        self.change("universal","shift: true","shift: false")
        self.change("settings","min_overlap_ms: 50","min_overlap_ms: 35")
        data = compile_layout(self.layout)
        self.assertIn("S_DF, B_Y, ACT_COPY",data["ng_layout.inc"])
        self.assertIn('S_NONE, B_W, "te"',data["ng_layout.inc"])
        self.assertIn('{{"Copy",',data["edit_data.h"])
        self.assertIn('["コピー",',data["OverlayLayout.js"])
        self.assertIn('"W": "て"',data["OverlayLayout.js"])
        self.assertIn("UNIVERSAL_MODS=0xdd",data["sadie.conf"])
        self.assertIn("MIN_OVERLAP_MS=35",data["sadie.conf"])
        self.assertIn("| Y | コピー |",data["KEYMAP.md"])

    def test_grid(self):
        self.change("edit","Q: EOF","Q: SAVE")
        data=compile_layout(self.layout)
        self.assertIn('NG_JK_GLYPHS {{1022,',data["edit_data.h"])
        self.change("edit","Q: SAVE","Q: COPY")
        self.assertIn("NG_JK_GRID 0",compile_layout(self.layout)["edit_data.h"])

    def test_invalid(self):
        for name,old,new in [
            ("edit","Q: EOF","Q: BAD"), ("edit","Q: EOF","E: EOF"),
            ("edit","Q: EOF","Q: EOF\n    Q: SAVE"),
            ("kana",'W: "ki"','W: "abcdef"'), ("kana",'W: "ki"','W: "あ"'),
            ("symbols","G+F:","J+H:"), ("shift","W:","W+E+R:"),
            ("settings","50","-1"),("universal","true","1"),
        ]:
            path=self.layout/(name+".yaml")
            with self.subTest(new=new):
                self.change(name,old,new)
                with self.assertRaises(ValueError):
                    compile_layout(self.layout)
            shutil.copy(ROOT/"layouts/sadie"/path.name,path)


if __name__=="__main__":
    unittest.main()
