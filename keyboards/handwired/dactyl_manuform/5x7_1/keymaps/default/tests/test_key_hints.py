"""../key_hints.py: the real files read correctly, and every way a row can lack a label is an error."""
import json
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

KEYMAP = Path(__file__).resolve().parents[1]
sys.dont_write_bytecode = True
sys.path.insert(0, str(KEYMAP))
import key_hints  # noqa: E402

FILES = ("keymap.c", "leader_tree.c", "custom_keycodes.h", "config.h", "key_hints.py")


class Real(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = key_hints.generate()
        cls.rows = {r["legend"]: r for r in cls.data["leaders"]["desktop"]}

    def test_rows_have_labels_places_and_children(self):
        places = {k["code"] for k in self.data["keys"]}

        def check(rows):
            for r in rows:
                self.assertTrue(r["label"] and r["legend"])
                self.assertIn(r["code"], places)
                check(r.get("rows", []))
        check(self.data["leaders"]["desktop"])
        self.assertGreater(len(self.rows), 30)
        self.assertEqual(self.rows["F"]["code"], "0009")
        self.assertTrue(self.rows["F"]["rows"])

    def test_as_many_rows_as_the_file_has(self):
        text = (KEYMAP / "leader_tree.c").read_text()
        code, _ = key_hints.split_comments(text[text.index("LEADER_NAMESPACE(desktop"):])
        count = lambda rows: sum(1 + count(r.get("rows", [])) for r in rows)  # noqa: E731
        self.assertEqual(count(self.data["leaders"]["desktop"]), len(key_hints.re.findall(r"\bL_[A-Z]+\s*\(", code)))

    def test_hands(self):
        keys = {(k["x"], k["y"]): k for k in self.data["keys"]}
        self.assertEqual(len(keys), 78)
        self.assertEqual([keys[x, 2]["legend"] for x in range(1, 6)], list("ASDFG"))
        self.assertEqual([keys[x, 2]["legend"] for x in range(11, 16)], list("HJKL;"))
        for k in self.data["keys"]:
            self.assertEqual(k["hand"], "left" if k["x"] < 9 else "right")
        self.assertEqual(sum(k["thumb"] for k in self.data["keys"]), 14)
        self.assertEqual(sum(k["code"] == "002C" for k in self.data["keys"]), 1)  # RCTL_T(KC_SPC) is the space key

    def test_modes(self):
        self.assertEqual(set(self.data["modes"]), {"RESIZE", "NUDGE", "SWAP", "CARRY", "FLIP", "FLIP_APP"})
        for m in self.data["modes"].values():
            self.assertTrue(m["label"] and m["left"] and m["right"])

    def test_nothing_that_is_sent_gets_out(self):
        self.assertNotIn("LGUI", json.dumps(self.data))


class Changed(unittest.TestCase):
    """The real files with one thing changed."""

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        self.dir = root / KEYMAP.relative_to(KEYMAP.parents[5])
        self.dir.mkdir(parents=True)
        (root / "data").symlink_to(KEYMAP.parents[5] / "data")
        shutil.copy(KEYMAP.parents[1] / "keyboard.json", self.dir.parents[1])
        for f in FILES:
            shutil.copy(KEYMAP / f, self.dir)

    def change(self, file, old, new):
        text = (self.dir / file).read_text()
        self.assertIn(old, text)
        (self.dir / file).write_text(text.replace(old, new, 1))

    def row(self, new):
        """Put rows in front of the desktop table."""
        self.change("leader_tree.c", "LEADER_NAMESPACE(desktop,", "LEADER_NAMESPACE(desktop,\n" + new)

    def refused(self, why):
        with self.assertRaisesRegex(key_hints.HintError, why):
            key_hints.generate(self.dir)

    def test_no_comment(self):
        self.row("    L_CHORD((KC_H), LGUI(KC_H)),\n")
        self.refused(r"leader_tree.c:\d+: L_CHORD\(\(KC_H\)\) has no label")

    def test_comments_that_say_nothing(self):
        for note in ("//", "// ...", "// (only for the reader)", "/* not beside it */"):
            with self.subTest(note):
                self.setUp()
                self.row(f"    L_CHORD((KC_H), LGUI(KC_H)), {note}\n")
                self.refused("has no label")

    def test_comment_above_is_not_a_label(self):
        self.row("    // help\n    L_CHORD((KC_H), LGUI(KC_H)),\n")
        self.refused("has no label")

    def test_child_without_a_comment(self):
        self.row("    L_ROLL((KC_H), LGUI(KC_H), ( // help\n        L_CHORD((KC_J), LGUI(KC_J)),\n    )),\n")
        self.refused(r"KC_J\)\) has no label")

    def test_child_on_its_parents_line(self):
        self.row("    L_ROLL((KC_H), LGUI(KC_H), (L_CHORD((KC_J), LGUI(KC_J)))), // help\n")
        self.refused("a line, and a comment, each")

    def test_too_long_and_bad_brackets(self):
        self.row("    L_CHORD((KC_H), LGUI(KC_H)), // " + "long " * 12 + "\n")
        self.refused("too long")
        self.setUp()
        self.row("    L_CHORD((KC_H), LGUI(KC_H)), // help (never closed\n")
        self.refused("brackets")

    def test_keys(self):
        self.row("    L_CHORD((KC_NOSUCH), LGUI(KC_H)), // help\n")
        self.refused("unknown key KC_NOSUCH")
        self.setUp()
        self.row("    L_CHORD((KC_F20), LGUI(KC_H)), // help\n")
        self.refused("KC_F20 is not on _QWERTY")
        self.setUp()
        self.row("    L_CHORD((KC_T), LGUI(KC_H)), // help\n")
        self.refused("KC_T is there twice")

    def test_rows_it_cannot_draw(self):
        self.row('    L_GRAFT((KC_H), "x", zsh_dir), // help\n')
        self.refused("L_GRAFT is not supported")
        self.setUp()
        self.row("    L_CHORD((KC_H, KC_J), LGUI(KC_H)), // help\n")
        self.refused("expected one key")

    def test_a_mode_without_its_knobs(self):
        self.change("leader_tree.c", "//   WIN_SWAP ", "//   ")
        self.refused("no \"WIN_SWAP")

    def test_layout_and_config(self):
        self.change("keymap.c", "KC_GRV,           KC_1,", "KC_1,")
        self.refused("77 keys")
        self.setUp()
        self.change("config.h", "#define WINDOW_MODE_TIMEOUT 850", "#define WINDOW_MODE_TIMEOUT SOON")
        self.refused("WINDOW_MODE_TIMEOUT")

    def test_a_password_is_only_called_that(self):
        self.row('    L_STR((KC_H), L_PW("hunter2")), // bank of nowhere\n')
        data = key_hints.generate(self.dir)
        self.assertEqual(data["leaders"]["desktop"][0]["label"], "password")
        self.assertNotIn("hunter2", json.dumps(data))
        self.assertNotIn("nowhere", json.dumps(data))

    def test_strings_and_block_comments_do_not_confuse_it(self):
        self.row('    /* L_CHORD((KC_J), x) */ L_STR((KC_H), "a, (b // c\\""), // help (yes)\n')
        self.assertEqual(key_hints.generate(self.dir)["leaders"]["desktop"][0]["label"], "help")

    def test_command(self):
        out = self.dir / "hints.json"
        run = lambda: subprocess.run([sys.executable, "-B", self.dir / "key_hints.py", "--out", out], capture_output=True, text=True)  # noqa: E731
        self.assertEqual(run().returncode, 0)
        before = (out.read_bytes(), out.stat().st_mtime_ns)
        self.assertEqual(run().returncode, 0)
        self.assertEqual((out.read_bytes(), out.stat().st_mtime_ns), before)  # unchanged: not touched
        self.row("    L_CHORD((KC_H), LGUI(KC_H)),\n")
        bad = run()
        self.assertEqual(bad.returncode, 1)
        self.assertIn("has no label", bad.stderr)
        self.assertEqual(out.read_bytes(), before[0])  # the last good one stays


if __name__ == "__main__":
    unittest.main()
