#!/usr/bin/env python3
"""Check the agent skill as it is installed (skills/aether, roadmap item T4).

    python3 tools/check_skill.py --aether build/aether --build-dir build

It runs `cmake --install` into a temporary directory and checks the folder an agent would be given:

  * the front matter has the name and description that skill loaders need;
  * the card, the guides and VERSION beside it are the files of this checkout, byte for byte;
  * every `references/...` path the skill names is there, and so is every repository path;
  * every `aether --flag` it names is in `aether --help`, and its commands run on a program;
  * every builtin it tells the reader to search for is found by that search.

The skill's program and its printed output are checked by aether_skill_snippets
(tools/verify_guide_snippets.py --run-outputs).
"""

from __future__ import annotations

import argparse
import pathlib
import re
import subprocess
import sys
import tempfile

REPO = pathlib.Path(__file__).resolve().parent.parent
SKILL = REPO / "skills" / "aether" / "SKILL.md"
# What is installed beside SKILL.md, and the file of this checkout it must equal.
INSTALLED = {
    "SKILL.md": "skills/aether/SKILL.md",
    "VERSION": "VERSION",
    "references/card.md": "docs/aether_card.md",
    "references/guide.md": "docs/aether_for_llms_medium_contexts.md",
    "references/full_guide.md": "docs/aether_for_llms_and_others.md",
}
PROGRAM = 'fn main() -> Void {\n    fx { println("ok"); }\n    ret;\n}\n'


def front_matter(text: str) -> dict[str, str]:
    m = re.match(r"---\n(.*?)\n---\n", text, re.S)
    if not m:
        return {}
    return dict(re.findall(r"^([a-z-]+):[ \t]*(.+)$", m.group(1), re.M))


def commands(text: str) -> list[str]:
    """The lines of the skill's ```sh blocks."""
    lines: list[str] = []
    for block in re.findall(r"^```sh\n(.*?)^```", text, re.S | re.M):
        lines += [line for line in block.splitlines() if line.strip()]
    return lines


def check(aether: pathlib.Path, build_dir: pathlib.Path) -> list[str]:
    bad: list[str] = []
    text = SKILL.read_text(encoding="utf-8")

    meta = front_matter(text)
    if meta.get("name") != SKILL.parent.name:
        bad.append(f"front matter: name is {meta.get('name')!r}, not the folder's {SKILL.parent.name!r}")
    if not 0 < len(meta.get("description", "")) <= 1024:
        bad.append("front matter: description must have 1 to 1,024 characters")

    for rel in sorted(set(re.findall(r"`((?:docs|skills|tools)/[\w./-]+)`", text))):
        if not (REPO / rel).exists():
            bad.append(f"names {rel}, which is not in the repository")

    helped = subprocess.run([str(aether), "--help"], capture_output=True, text=True, timeout=60)
    known = set(re.findall(r"--[a-z][a-z-]*", helped.stdout + helped.stderr)) | {"--help"}
    for flag in sorted(set(re.findall(r"--[a-z][a-z-]*", text)) - known):
        bad.append(f"names {flag}, which `aether --help` does not list")

    with tempfile.TemporaryDirectory(prefix="aether-skill-") as tmp:
        prefix = pathlib.Path(tmp) / "prefix"
        put = subprocess.run(["cmake", "--install", str(build_dir), "--prefix", str(prefix)],
                             capture_output=True, text=True, timeout=300)
        if put.returncode != 0:
            return bad + [f"cmake --install failed: {put.stderr.strip()[-400:]}"]
        folder = prefix / "share" / "aether" / "skills" / "aether"
        there = {p.relative_to(folder).as_posix() for p in folder.rglob("*") if p.is_file()}
        if there != set(INSTALLED):
            bad.append(f"installed files are {sorted(there)}, expected {sorted(INSTALLED)}")
        for rel in sorted(there & set(INSTALLED)):
            if (folder / rel).read_bytes() != (REPO / INSTALLED[rel]).read_bytes():
                bad.append(f"installed {rel} differs from {INSTALLED[rel]}")
        for rel in sorted(set(re.findall(r"references/[\w.-]*\w", text)) - there):
            bad.append(f"names {rel}, which is not installed beside it")

        work = pathlib.Path(tmp) / "work"
        work.mkdir()
        (work / "prog.aether").write_text(PROGRAM, encoding="utf-8")
        (work / "references").symlink_to(folder / "references")
        for line in commands(text):
            words = line.replace("'", "").split()
            if words[0] == "aether":
                words[0] = str(aether.resolve())
            ran = subprocess.run(words, cwd=work, capture_output=True, text=True, timeout=60)
            expected = "" if "--no-run" in line else "ok\n"
            if ran.returncode != 0 or ran.stderr or (words[0] != "grep" and ran.stdout != expected):
                bad.append(f"`{line}` gave exit {ran.returncode}: {(ran.stderr or ran.stdout).strip()[:300]}")
    return bad


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    ap.add_argument("--aether", type=pathlib.Path, default=REPO / "build" / "aether")
    ap.add_argument("--build-dir", type=pathlib.Path, default=REPO / "build")
    args = ap.parse_args()
    bad = check(args.aether, args.build_dir)
    for line in bad:
        print(f"skill: {line}", file=sys.stderr)
    if not bad:
        print(f"skill: {len(INSTALLED)} installed files, all current")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
