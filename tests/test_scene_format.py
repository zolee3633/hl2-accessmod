#!/usr/bin/env python3
"""A jelenetleírás-fájlok formátumának ellenőrzése (ugyanaz a
tokenizálás, mint a scene_guide.cpp-ben).
Futtatás: python3 tests/test_scene_format.py"""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SCENES = ROOT / "mod" / "resource" / "accessmod" / "scenes"

REQUIRED = {"id", "title", "description", "speakers", "player_action"}
MATCH_FIELDS = {"match_entity", "match_scene_file", "match_scene_contains"}
CAMPAIGN_PREFIXES = {
    "hl2": ("d1_", "d2_", "d3_"),
    "ep1": ("ep1_",),
    "ep2": ("ep2_",),
}


def tokenize(content: str):
    tokens, i = [], 0
    while i < len(content):
        c = content[i]
        if content.startswith("//", i):
            while i < len(content) and content[i] != "\n":
                i += 1
        elif c == '"':
            tok, i = "", i + 1
            while i < len(content) and content[i] != '"':
                if content[i] == "\\" and i + 1 < len(content):
                    i += 1
                tok += content[i]
                i += 1
            i += 1
            tokens.append(tok)
        elif c in "{}":
            tokens.append(c)
            i += 1
        else:
            i += 1
    return tokens


def parse_scenes(path: pathlib.Path):
    tok = tokenize(path.read_text(encoding="utf-8"))
    scenes = []
    i = 0
    while i < len(tok):
        if tok[i] != "scene":
            i += 1
            continue
        scene, j = {}, i + 1
        if j < len(tok) and tok[j] == "{":
            j += 1
        while j + 1 < len(tok) and tok[j] != "}":
            scene[tok[j]] = tok[j + 1]
            j += 2
        scenes.append(scene)
        i = j + 1
    return scenes


def main() -> int:
    for campaign in CAMPAIGN_PREFIXES:
        assert (SCENES / campaign).is_dir(), f"hiányzó kampánymappa: {campaign}"
    files = sorted(SCENES.glob("*/*.txt"))
    assert files, "nincs jelenetleírás-fájl"
    # Az annotálás a HL2 elejével indul: a minta megléte kötelező.
    assert (SCENES / "hl2" / "d1_trainstation_01.txt").is_file(), \
        "hiányzik a HL2 nyitóminta: scenes/hl2/d1_trainstation_01.txt"
    for path in files:
        campaign = path.parent.name
        assert campaign in CAMPAIGN_PREFIXES, f"{path}: ismeretlen kampánymappa"
        assert path.name.startswith(CAMPAIGN_PREFIXES[campaign]), \
            f"{path}: a pályanév előtagja nem illik a {campaign} kampányhoz"
        scenes = parse_scenes(path)
        assert scenes, f"{path.name}: nincs jelenet"
        ids = set()
        for scene in scenes:
            missing = REQUIRED - scene.keys()
            assert not missing, f"{path.name}/{scene.get('id')}: hiányzó mező: {missing}"
            assert MATCH_FIELDS & scene.keys(), \
                f"{path.name}/{scene['id']}: nincs illesztőmező (match_*)"
            assert scene["id"] not in ids, f"{path.name}: duplikált id: {scene['id']}"
            ids.add(scene["id"])
            if "major" in scene:
                assert scene["major"] in {"0", "1", "true", "false"}
        print(f"{path.name}: {len(scenes)} jelenet OK")
    print("test_scene_format: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
