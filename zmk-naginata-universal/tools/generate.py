"""Compile a layout into plain C initializers and matching Sadie guide data."""
import argparse
import json
import re
from pathlib import Path
import yaml

ROOT = Path(__file__).resolve().parents[1]
LEFT = list("QWERTASDFGZXCVB")
RIGHT = "Y U I O P H J K L SEMI N M COMMA DOT SLASH".split()
CAP = dict(zip(RIGHT, "YUIOPHJKL-NM,./"))
MODES = {"DF": "DF", "CV": "CV", "JK": "JK", "MC": "M,"}
FILES = ("kana", "shift", "dakuon", "youon", "symbols")
SPECIAL = {"DELETE": "\x7f", "DOT_JP": "/"}


class StrictLoader(yaml.SafeLoader):
    def construct_mapping(self, node, deep=False):
        obj = super().construct_mapping(node, deep)
        if len(obj) != len(node.value):
            raise ValueError(f"Duplicate key near {node.start_mark}")
        return obj


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def js(value):
    return json.dumps(value, ensure_ascii=False)


def compile_layout(layout):
    def read(name):
        path = layout / (name + ".yaml")
        obj = yaml.load(path.read_text(encoding="utf-8"), Loader=StrictLoader)
        require(isinstance(obj, dict), path)
        return obj

    settings, mods = read("settings"), read("universal")
    require(set(mods) == {"ctrl", "shift", "alt", "gui"}, "universal.yaml keys")
    require(set(settings) == {"min_overlap_ms", "guide_delay_ms", "romaji_symbols",
                              "pair_brackets", "confirm_pairs"}, "settings.yaml keys")
    for key, val in {**mods, **settings}.items():
        if key.endswith("_ms"):
            require(type(val) is int and 0 <= val <= 1000, key)
        else:
            require(type(val) is bool, key)
    require(not settings["confirm_pairs"] or settings["pair_brackets"], "confirm_pairs needs pair_brackets")
    mask = sum(0x11 << i for i, key in enumerate(("ctrl", "shift", "alt", "gui")) if mods[key])
    config = {"UNIVERSAL_MODS": hex(mask)}
    for key, val in settings.items():
        if key != "guide_delay_ms":
            config[key.upper()] = ("y" if val else "n") if type(val) is bool else str(val)
    conf = "".join(f"CONFIG_NAGINATA_{k}={v}\n" for k,v in config.items())

    valid = set(re.findall(r"case ACT_(\w+):", (ROOT/"src/naginata_func.c").read_text())) - {"KANA"}
    legends, actions, edit = read("legends"), read("actions"), read("edit")
    if not settings["pair_brackets"]:
        for action in ("PAREN","KAGI","DOUBLE_KAGI","SUMI"):
            if action in actions:
                item = actions[action]
                item["label"] = item["label"].split("▏")[0]
                item["display"] = "Open"
                if "glyph" in item:
                    item["glyph"] = [row & 0x7e0 for row in item["glyph"]]
    if settings["romaji_symbols"]:
        for action, symbol in (("ANGLE_L","《"),("ANGLE_R","》"),("CIRCLE","○")):
            if action in actions:
                actions[action]["label"] = symbol
        if "CIRCLE" in actions:
            actions["CIRCLE"]["display"] = "Circle"
    require(set(edit) == set(MODES), "edit.yaml needs DF/CV/JK/MC")
    table, seen, base = [], set(), {}
    docs = ["# Sadie 薙刀式", "", "自動生成。設定の変更後に再生成してください。"]

    def emit(prefix, keys, value):
        require(isinstance(value, str) and value, f"{keys}: quote the value")
        chord = (prefix, frozenset(keys))
        require(len(set(keys)) == len(keys) and chord not in seen, f"Duplicate chord {keys}")
        seen.add(chord)
        bits = "|".join("B_"+k for k in keys)
        if value.startswith("@"):
            require(value[1:] in valid, f"Unknown action {value}")
            line = f"NG_ACT(S_{prefix}, {bits}, ACT_{value[1:]}),"
        else:
            require(re.fullmatch(r"[a-z0-9 ,./\x08\n\x7f-]{1,5}", value), f"Invalid romaji {value!r}")
            literal = js(value).replace("\x7f", r"\x7f")
            line = f"NG_KANA(S_{prefix}, {bits}, {literal}),"
        table.append(line)

    def heading(title):
        docs.extend(["", "## "+title, "", "| キー | 出力 |", "|---|---|"])

    for name in FILES:
        heading(name)
        for chord, value in read(name).items():
            shifted = name == "shift" or chord.startswith("SPACE>")
            keys = chord.removeprefix("SPACE>").split("+")
            require(set(keys) <= set(LEFT+RIGHT+["SPACE"]) and len(keys)+shifted <= 3,
                    f"{name}: {chord}")
            require("SPACE" not in keys or (len(keys)==1 and not shifted), chord)
            emit("SHFT" if shifted else "NONE", keys, value)
            label = legends.get(value, value)
            require(isinstance(label,str) and label.isprintable(), f"Missing legend {value!r}")
            if not shifted and len(keys)==1 and chord!="SPACE":
                base[CAP.get(chord,chord)] = label
            docs.append(f"| {'Space + ' if shifted else ''}{'+'.join(keys)} | {label} |")

    # Preserve the original search order independently of the display protocol IDs.
    for mode in ("DF","JK","CV","MC"):
        group = edit[mode]
        require(isinstance(group.get("title"),str) and group["title"].strip(),mode)
        require(isinstance(group.get("keys"),dict),mode)
        require(set(group)=={"keys","rgb","color","title"}, mode)
        for color in ("rgb","color"):
            require(re.fullmatch("#[0-9a-fA-F]{6}",group[color]), mode+" "+color)
        require(group["rgb"]!="#000000", "RGB zero is reserved for base")
        for key, action in group["keys"].items():
            require(key in (RIGHT if mode in ("DF","CV") else LEFT), f"{mode}: {key}")
            require(action in actions, f"Missing guide for {action}")
            emit(mode, [key], SPECIAL.get(action, "@"+action))

    # A kana triple may include a prefix (J+E+K = dhi). Only a matching
    # assigned editing action would make this input ambiguous.
    for mode, pair in MODES.items():
        held = set(pair) if mode != "MC" else {"M","COMMA"}
        for k in edit[mode]["keys"]:
            require(("NONE",frozenset(held | {k})) not in seen, f"Kana conflict: {mode} + {k}")

    guides, rows, glyphs, colors = [], [], [], ["0"]
    grid = True
    for mode, pair in MODES.items():
        group = edit[mode]
        heading(pair+" "+group["title"])
        labels, small = [], []
        for key in RIGHT if mode in ("DF","CV") else LEFT:
            action = group["keys"].get(key)
            item = actions[action] if action else {}
            label = item["label"] if action else ""
            short = item["display"] if action else ""
            require(isinstance(label,str) and isinstance(short,str), key)
            require(not action or (label.strip() and short.strip()), key)
            require(len(label.splitlines())<=2 and all(len(line)<=9 for line in label.splitlines()), key)
            require(re.fullmatch("[A-Za-z0-9 .:+/-]*",short) and len(short)<=13, short)
            labels.append(label)
            small.append(short)
            if mode=="JK":
                if action and "glyph" not in item:
                    grid = False
                pixels = item.get("glyph", [0])
                require(1<=len(pixels)<=9 and all(type(v) is int and 0<=v<2048 for v in pixels), key)
                glyphs.append("{"+",".join(map(str,pixels))+"}")
            if action:
                docs.append(f"| {CAP.get(key,key)} | {label.replace(chr(10),' ')} |")
        colors.append("0x"+group["rgb"][1:])
        guides.append([pair, group["title"], group["color"], labels])
        rows.append("{"+",".join(map(js,small))+"}")

    if grid:
        rows[2] = "{0}"
    header = ("// Generated by tools/generate.py\n#pragma once\n"
              + f"#define NG_JK_GRID {int(grid)}\n"
              + "#define NG_EDIT_ROWS {"+", ".join(rows)+"}\n"
              + "#define NG_JK_GLYPHS {"+",".join(glyphs)+"}\n"
              + "#define NG_EDIT_COLORS {"+",".join(colors)+"}\n"
              + f'#define NG_GUIDE_DELAY {settings["guide_delay_ms"]}\n')
    overlay = "const editGuides="+js(guides)+"\nconst naginataBase="+js(base)+"\n"
    # Companion embeds the data in a WebKit script element.
    overlay = overlay.replace("</", r"<\/")
    return {"ng_layout.inc":"\n".join(table)+"\n", "edit_data.h":header,
            "OverlayLayout.js":overlay, "sadie.conf":conf, "KEYMAP.md":"\n".join(docs)+"\n"}


def save(path, content, check):
    if path.exists() and path.read_text()==content:
        return
    require(not check, f"Stale output: {path}")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content)


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--layout",type=Path,default=ROOT/"layouts/sadie")
    parser.add_argument("--out",type=Path,default=ROOT/"generated")
    parser.add_argument("--sync",type=Path,help="Sadie user-config directory")
    parser.add_argument("--check",action="store_true")
    args=parser.parse_args()
    files=compile_layout(args.layout)
    for name,content in files.items():
        save(args.out/name,content,args.check)
    if args.sync:
        save(args.sync/"cycle/edit_data.h",files["edit_data.h"],args.check)
        save(args.sync/"companion/OverlayLayout.js",files["OverlayLayout.js"],args.check)
        config=args.sync/"config/eyelash_corne.conf"
        start="# BEGIN generated Naginata settings\n"
        end="# END generated Naginata settings\n"
        original=config.read_text()
        before, block=original.split(start)
        _, after=block.split(end)
        save(config,before+start+files["sadie.conf"]+end+after,args.check)
