#!/usr/bin/env python3
"""Turns the desktop leader (leader_tree.c) into data for the on-screen key hints.

    key_hints.py              check everything, print nothing (run_tests.sh does this)
    key_hints.py --out FILE   check, then write FILE as JSON (left alone when nothing changed)

Nothing is listed here. Labels are the comments beside the rows, places come from _QWERTY in
keymap.c and the layout in keyboard.json, letters and numbers of keys from QMK's own tables and
custom_keycodes.h, times from config.h. What cannot be read is an error, never an empty box.
"""
import argparse
import json
import os
import re
import sys
import tempfile
from pathlib import Path

import hjson  # a dependency of qmk itself

HERE = Path(__file__).resolve().parent
MAX_LABEL = 40  # longer than this does not fit a key on screen
TIMES = ("LEADER_TREE_CHILD_TIMEOUT", "WINDOW_MODE_FIRST_TURN", "WINDOW_MODE_TIMEOUT")


class HintError(Exception):
    pass


def split_comments(text):
    """The code with comments and the insides of strings blanked (same length, same lines), and
    the // comment of every line that has one."""
    code, notes, i = list(text), {}, 0
    pattern = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', re.S)
    for m in pattern.finditer(text):
        s = m.group()
        if s.startswith("//"):
            notes[text.count("\n", 0, m.start())] = s[2:].strip()
        keep = 1 if s[0] in "\"'" else 0
        for i in range(m.start() + keep, m.end() - keep):
            if code[i] != "\n":
                code[i] = " "
    return "".join(code), notes


def closing(code, at):
    """Where the bracket at `at` closes."""
    depth = 0
    for i in range(at, len(code)):
        depth += (code[i] in "([{") - (code[i] in ")]}")
        if depth == 0:
            return i
    raise HintError("a bracket is never closed")


def arguments(code, start, end):
    """The (start, end) of each comma-separated piece between two places, blanks trimmed."""
    out, depth, at = [], 0, start
    for i in range(start, end + 1):
        if i < end:
            depth += (code[i] in "([{") - (code[i] in ")]}")
        if i == end or (code[i] == "," and depth == 0):
            a, b = at, i
            while a < b and code[a].isspace():
                a += 1
            while b > a and code[b - 1].isspace():
                b -= 1
            if a < b:
                out.append((a, b))
            at = i + 1
    return out


def find_call(code, name, what):
    m = re.search(name + r"\s*\(", code)
    if not m:
        raise HintError(f"{what} not found")
    return m.end(), closing(code, m.end() - 1)


def qmk_keycodes(folder, custom_header):
    """name -> (number, legend), from QMK's tables and this keymap's enum."""
    keys = {}
    for path in sorted(folder.glob("keycodes_*_basic.hjson")) + sorted(folder.glob("keycodes_*_kb.hjson")):
        for number, info in (hjson.loads(path.read_text()).get("keycodes") or {}).items():
            if isinstance(info, dict) and "key" in info:
                for name in [info["key"], *info.get("aliases", [])]:
                    keys[name] = (int(number, 16), info.get("label", ""))
    code, _ = split_comments(custom_header.read_text())
    m = re.search(r"enum\s+custom_keycodes\s*\{(.*?)\}", code, re.S)
    if not m or "KC_A" not in keys:
        raise HintError("could not read the keycodes (QMK's tables, or enum custom_keycodes)")
    number = None
    for item in filter(None, (s.strip() for s in m.group(1).split(","))):
        name, _, value = (s.strip() for s in item.partition("="))
        if value:
            if value not in keys:
                raise HintError(f"custom_keycodes.h: {name} = {value}: do not know that number")
            number = keys[value][0]
        keys[name] = (number, name.lower().replace("_", " "))
        number += 1
    return keys


class Tree:
    def __init__(self, path, keycodes, on_board):
        self.path, self.keycodes, self.on_board = path, keycodes, on_board
        self.code, self.notes = split_comments(path.read_text())

    def fail(self, at, why):
        raise HintError(f"{self.path.name}:{self.line(at) + 1}: {why}")

    def line(self, at):
        return self.code.count("\n", 0, at)

    def label(self, at, name, body):
        if re.search(r"\bL_PW\b", body):
            return "password"  # never what is typed, nor what it is for
        text = re.sub(r"\([^()]*\)", " ", self.notes.get(self.line(at), ""))
        text = " ".join(text.split()).strip(" .,;:")
        if not re.search(r"[A-Za-z]", text):
            self.fail(at, f"{name} has no label: put a comment beside it that says what it does")
        if re.search(r"[()]", text):
            self.fail(at, f"{name}: brackets in its comment do not match: {text!r}")
        if len(text) > MAX_LABEL:
            self.fail(at, f"{name}: label too long for a key ({len(text)}, at most {MAX_LABEL}): {text!r}")
        return text

    def rows(self, start, end, parent_line=None):
        out = []
        for a, b in arguments(self.code, start, end):
            m = re.match(r"(L_\w+)\s*\(", self.code[a:b])
            if not m or closing(self.code, a + m.end() - 1) != b - 1:
                self.fail(a, f"cannot read this row: {self.code[a:b].split(chr(10))[0]!r}")
            if m.group(1) not in ("L_CHORD", "L_ROLL", "L_WINDOW", "L_STR", "L_KEY", "L_FN", "L_UNI"):
                self.fail(a, f"{m.group(1)} is not supported on the screen yet")
            args = arguments(self.code, a + m.end(), b - 1)
            keys = self.code[slice(*args[0])].strip("() \t\n") if args else ""
            if not re.fullmatch(r"\w+", keys) or len(args) not in (2, 3):
                self.fail(a, "expected one key, what it does, and maybe a (list of children)")
            if keys not in self.keycodes:
                self.fail(a, f"unknown key {keys}")
            if keys not in self.on_board:
                self.fail(a, f"{keys} is not on _QWERTY in keymap.c")
            if self.line(a) == parent_line:
                self.fail(a, "a row and the row it belongs to need a line, and a comment, each")
            number, legend = self.keycodes[keys]
            does = self.code[slice(*args[1])]
            row = {"code": f"{number:04X}", "legend": legend, "label": self.label(a, f"{m.group(1)}(({keys}))", does)}
            if m.group(1) == "L_WINDOW":
                row["mode"] = does.removeprefix("WIN_")
            if len(args) == 3:
                c, d = args[2]
                if self.code[c] != "(":
                    self.fail(a, "expected a (list of children)")
                row["rows"] = self.rows(c + 1, d - 1, self.line(a))
            if any(r["code"] == row["code"] for r in out):
                self.fail(a, f"{keys} is there twice")
            out.append(row)
        return out

    def leader(self, name):
        start, end = find_call(self.code, "LEADER_NAMESPACE", f"{self.path.name}: LEADER_NAMESPACE({name}")
        first = arguments(self.code, start, end)[0]
        if self.code[slice(*first)] != name:
            raise HintError(f"{self.path.name}: LEADER_NAMESPACE({name} not found")
        return self.rows(self.code.index(",", first[1]) + 1, end)

    def modes(self, rows):
        """The "WIN_X  left knob: ...  right knob: ..." lines. Every mode a knob can be in has one."""
        modes = {}
        for number, note in self.notes.items():
            m = re.fullmatch(r"WIN_(\w+)\s+left knob: (.+?)\s{2,}right knob: (.+)", note)
            if m and m.group(1) in modes:
                raise HintError(f"{self.path.name}:{number + 1}: WIN_{m.group(1)} is described twice")
            if m:
                modes[m.group(1)] = {"left": m.group(2).strip(), "right": m.group(3).strip()}
        once = {"SPLIT", "EVEN"}  # done at the press; window_mode_start never stays in them
        for mode in ["RESIZE"] + [r["mode"] for r in rows if "mode" in r and r["mode"] not in once]:
            if mode not in modes:
                raise HintError(f'{self.path.name}: no "WIN_{mode}  left knob: ...  right knob: ..." line')
            named = [r["label"] for r in rows if r.get("mode") == mode]
            modes[mode]["label"] = named[0] if named else mode.lower().replace("_", " ")
        for mode, m in modes.items():
            if "label" not in m:
                raise HintError(f"{self.path.name}: WIN_{mode} is described, but no L_WINDOW row picks it")
        return modes


def board(keymap, keyboard, keycodes):
    """Every _QWERTY key: its name and where it sits."""
    code, _ = split_comments(keymap.read_text())
    start, end = find_call(code, r"\[_QWERTY\]\s*=\s*LAYOUT_5x7_1", "keymap.c: [_QWERTY] = LAYOUT_5x7_1(")
    names = [code[a:b] for a, b in arguments(code, start, end)]
    places = keyboard["layouts"]["LAYOUT_5x7_1"]["layout"]
    if len(names) != len(places):
        raise HintError(f"keymap.c: _QWERTY has {len(names)} keys, keyboard.json has {len(places)}")
    out = {"keys": [], "names": set()}
    for name, place in zip(names, places):
        tap = re.fullmatch(r"\w+_T\((\w+)\)", name)  # a tap/hold key counts as what it taps
        name = tap.group(1) if tap else name
        out["names"].add(name)
        number, legend = keycodes.get(name, (0, ""))
        x, y = place["x"], place["y"]
        out["keys"].append({
            "code": f"{number:04X}", "legend": legend, "x": x, "y": y, "hand": "left" if x < 8.5 else "right",
            "thumb": y >= 5 or 7 <= x <= 9,  # not one of the finger columns
        })
    return out


def number(config, name):
    m = re.search(rf"^#define {name}\s+(\d+)\b", config.read_text(), re.M)
    if not m:
        raise HintError(f"config.h: {name} is not a plain number")
    return int(m.group(1))


def generate(here=HERE):
    root = here.parents[5]  # qmk_firmware
    keyboard = hjson.loads((here.parents[1] / "keyboard.json").read_text())
    keycodes = qmk_keycodes(root / "data/constants/keycodes", here / "custom_keycodes.h")
    keys = board(here / "keymap.c", keyboard, keycodes)
    tree = Tree(here / "leader_tree.c", keycodes, keys["names"])
    rows = tree.leader("desktop")
    return {
        "usb": {"vid": keyboard["usb"]["vid"], "pid": keyboard["usb"]["pid"]},
        "times": {name: number(here / "config.h", name) for name in TIMES},
        "keys": keys["keys"],
        "leaders": {"desktop": rows},
        "modes": tree.modes(rows),
    }


def write(path, data):
    text = json.dumps(data, indent=1, ensure_ascii=False) + "\n"
    if path.exists() and path.read_text() == text:
        return
    with tempfile.NamedTemporaryFile("w", dir=path.parent, prefix=f".{path.name}.", delete=False) as f:
        f.write(text)
    os.chmod(f.name, 0o644)
    os.replace(f.name, path)  # a reader sees the old file or the new one, never half


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("--out", type=Path)
    args = p.parse_args()
    try:
        data = generate()
    except (HintError, OSError, ValueError, KeyError) as e:
        sys.exit(f"key hints: {e}")
    if args.out:
        write(args.out, data)


if __name__ == "__main__":
    main()
