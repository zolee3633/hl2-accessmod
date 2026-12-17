#!/usr/bin/env python3
"""A küldetéslépés-fájlok formátumának ellenőrzése (ugyanaz a tokenizálás,
mint a mission_guide.cpp-ben). Futtatás: python3 tests/test_mission_format.py"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
MISSIONS = ROOT / "mod" / "resource" / "accessmod" / "missions"

REQUIRED = {"id", "title", "instruction", "hint1", "hint2", "hint3", "action"}
ACTIONS = {"wait", "follow", "goto", "use", "combat", "puzzle"}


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


def parse_steps(path: pathlib.Path):
    tok = tokenize(path.read_text(encoding="utf-8"))
    steps = []
    i = 0
    while i < len(tok):
        if tok[i] != "step":
            i += 1
            continue
        step, j = {}, i + 1
        if j < len(tok) and tok[j] == "{":
            j += 1
        while j + 1 < len(tok) and tok[j] != "}":
            step[tok[j]] = tok[j + 1]
            j += 2
        steps.append(step)
        i = j + 1
    return steps


CAMPAIGN_PREFIXES = {
    "hl2": ("d1_", "d2_", "d3_"),
    "ep1": ("ep1_",),
    "ep2": ("ep2_",),
}


def main() -> int:
    # Kampányonkénti szerkezet: missions/<hl2|ep1|ep2>/<pályanév>.txt
    for campaign in CAMPAIGN_PREFIXES:
        assert (MISSIONS / campaign).is_dir(), f"hiányzó kampánymappa: {campaign}"
    files = sorted(MISSIONS.glob("*/*.txt"))
    assert files, "nincs küldetéslépés-fájl"
    for path in files:
        campaign = path.parent.name
        assert campaign in CAMPAIGN_PREFIXES, f"{path}: ismeretlen kampánymappa"
        assert path.name.startswith(CAMPAIGN_PREFIXES[campaign]), \
            f"{path}: a pályanév előtagja nem illik a {campaign} kampányhoz"
        steps = parse_steps(path)
        assert steps, f"{path.name}: nincs lépés"
        ids = set()
        for step in steps:
            missing = REQUIRED - step.keys()
            assert not missing, f"{path.name}/{step.get('id')}: hiányzó mező: {missing}"
            assert step["action"] in ACTIONS, f"{path.name}: ismeretlen action: {step['action']}"
            assert step["id"] not in ids, f"{path.name}: duplikált id: {step['id']}"
            ids.add(step["id"])
            if "target_pos" in step:
                assert re.fullmatch(r"-?[\d.]+ -?[\d.]+ -?[\d.]+", step["target_pos"]), \
                    f"{path.name}/{step['id']}: hibás target_pos"
            if "combat" in step:
                assert step["combat"] in {"0", "1", "true", "false"}
        print(f"{path.name}: {len(steps)} lépés OK")
    print("test_mission_format: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
