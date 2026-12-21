#!/usr/bin/env python3
"""AccessMod csomagoló.

Két mód:
  1. Telepíthető (hordozható) zip a mod/ mappából:
       python3 tools/package.py --version 0.9.3 --require-binaries
     Eredmény: dist/hl2_accessmod_m0_<verzió>.zip
     A zipben: hl2_accessmod/ modmappa, README.md, SHA256SUMS.txt.
     --require-binaries esetén hibázik, ha hiányzik bármelyik DLL/licenc
     a mod/bin mappából (így nem készül véletlenül üres, nem működő csomag).

  2. Forráscsomag (buildelhető, CI workflow-val):
       python3 tools/package.py --source --version 0.9.3
     Eredmény: dist/hl2_accessmod_forras_m0_<verzió>.zip
     Nem tartalmaz játékfájlokat, SDK-t és előre fordított DLL-eket.
"""
import argparse
import hashlib
import pathlib
import sys
import zipfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
MOD_NAME = "hl2_accessmod"
REQUIRED_BINARIES = [
    "client.dll",
    "server.dll",
    "Tolk.dll",
    "nvdaControllerClient32.dll",
    "SAAPI32.dll",
    "dolapi32.dll",
    "LICENSE-Tolk.txt",
    "LICENSE-NVDA.txt",
]
SOURCE_EXCLUDE_DIRS = {".sdk-check", ".git", "dist", "build-work", "__pycache__"}
# A forráscsomagba nem kerülhet előre fordított bináris, napló vagy
# felhasználói adat (billentyűprofil, mentés) akkor sem, ha helyi
# build után a mod/bin vagy mod/cfg mappában ott maradtak:
SOURCE_EXCLUDE_SUFFIXES = {".zip", ".dll", ".exe", ".log", ".pyc"}

# Felhasználói adatok, amelyek soha nem kerülhetnek a kiadott csomagba,
# és frissítéskor (zip felülírásakor) meg kell őket őrizni:
# billentyűprofil, saját cfg, mentések, naplók, biztonsági másolatok.
USER_DATA_FILES = {
    "cfg/accessmod_keys.cfg",
    "cfg/config.cfg",
    "cfg/accessmod_latest_version.txt",
}
USER_DATA_DIRS = {"save", "backup"}

# A közzétett verziófájl helye: GitHub release asset
# (zolee3633/hl2-accessmod; a repót a felhasználó hozza létre).
LATEST_VERSION_URL = (
    "https://github.com/zolee3633/hl2-accessmod/releases/latest"
)


def is_user_data(rel: pathlib.PurePath) -> bool:
    if rel.as_posix() in USER_DATA_FILES:
        return True
    if rel.parts and rel.parts[0] in USER_DATA_DIRS:
        return True
    if rel.suffix == ".log":
        return True
    return False


def version_file_text(version: str) -> str:
    return (
        "# Half-Life 2 AccessMod - telepitett verzio.\n"
        "# A telepito frissiteskor ebbol olvassa ki a korabbi verzioszamot.\n"
        "# Ne szerkeszd kezzel.\n"
        f"version={version}\n"
    )


def latest_version_text(version: str) -> str:
    return (
        "# Half-Life 2 AccessMod - legfrissebb kozzetett verzio.\n"
        "# GitHub release assetkent jelenik meg; a mod ezt hasonlitja\n"
        "# ossze a telepitett verzioval, es csak ertesitest ad.\n"
        f"version={version}\n"
        f"url={LATEST_VERSION_URL}\n"
        "notes_hu=\n"
    )


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def add_file(zf: zipfile.ZipFile, src: pathlib.Path, arcname: str, sums: list) -> None:
    data = src.read_bytes()
    zf.writestr(arcname, data)
    sums.append(f"{sha256(data)}  {arcname}")


def package_mod(version: str, require_binaries: bool) -> pathlib.Path:
    mod = ROOT / "mod"
    if require_binaries:
        missing = [n for n in REQUIRED_BINARIES if not (mod / "bin" / n).is_file()]
        if missing:
            print("HIBA: hiányzó bináris/licenc a mod/bin mappából:", ", ".join(missing),
                  file=sys.stderr)
            print("Előbb futtasd a buildet (ci/build-windows.ps1 vagy GitHub Actions).",
                  file=sys.stderr)
            raise SystemExit(1)
    dist = ROOT / "dist"
    dist.mkdir(exist_ok=True)
    out = dist / f"{MOD_NAME}_m0_{version}.zip"
    sums: list = []
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as zf:
        for src in sorted(mod.rglob("*")):
            rel = src.relative_to(mod)
            if src.is_file() and src.name != "README.txt" and not is_user_data(rel):
                if rel.as_posix() == "accessmod_version.txt":
                    data = version_file_text(version).encode()
                    zf.writestr(f"{MOD_NAME}/accessmod_version.txt", data)
                    sums.append(f"{sha256(data)}  {MOD_NAME}/accessmod_version.txt")
                else:
                    add_file(zf, src, f"{MOD_NAME}/{rel.as_posix()}", sums)
        readme = ROOT / "README.md"
        if readme.is_file():
            add_file(zf, readme, "README.md", sums)
        zf.writestr("SHA256SUMS.txt", "\n".join(sums) + "\n")
    latest = dist / "accessmod_latest_version.txt"
    latest.write_text(latest_version_text(version), encoding="utf-8")
    print(f"Kész: {out} ({out.stat().st_size} bájt)")
    print(f"SHA-256: {sha256(out.read_bytes())}")
    print(f"Verziófájl GitHub release-hez: {latest}")
    return out


def package_source(version: str) -> pathlib.Path:
    dist = ROOT / "dist"
    dist.mkdir(exist_ok=True)
    out = dist / f"{MOD_NAME}_forras_m0_{version}.zip"
    sums: list = []
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as zf:
        for src in sorted(ROOT.rglob("*")):
            rel = src.relative_to(ROOT)
            if any(part in SOURCE_EXCLUDE_DIRS for part in rel.parts):
                continue
            if not src.is_file() or src.suffix.lower() in SOURCE_EXCLUDE_SUFFIXES:
                continue
            if rel.parts and rel.parts[0] == "mod" and is_user_data(
                    pathlib.PurePath(*rel.parts[1:])):
                continue
            add_file(zf, src, f"{MOD_NAME}-forras/{rel.as_posix()}", sums)
        zf.writestr(f"{MOD_NAME}-forras/SHA256SUMS.txt", "\n".join(sums) + "\n")
    print(f"Kész: {out} ({out.stat().st_size} bájt)")
    print(f"SHA-256: {sha256(out.read_bytes())}")
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--version", default="0.9.3")
    ap.add_argument("--require-binaries", action="store_true")
    ap.add_argument("--source", action="store_true")
    args = ap.parse_args()
    if args.source:
        package_source(args.version)
    else:
        package_mod(args.version, args.require_binaries)
    return 0


if __name__ == "__main__":
    sys.exit(main())
