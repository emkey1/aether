#!/usr/bin/env python3
"""Check that the manual names the current release, as RELEASE does.

Run by CTest as `aether_release_docs`. The manual's programs, the examples and
the guides' programs all run on every ctest, but nothing read the manual's
release prose, so the 1.2 tag shipped a manual whose subtitle still said 1.0.
This checks, against RELEASE:

 1. Which release the manual names: RELEASE itself on a release commit (and
    then docs/releases/<label>.md must exist), or, on a dev label such as
    `1.21-dev`, the newest release with notes in docs/releases/.
 2. The manual's subtitle: `*For people learning and using Aether <label>.*`.
 3. Its section "Release labels and versions": the list of releases ends with
    the label, the release-label bullet shows it, and every version line the
    section shows (the `--version` example, the date-version bullet, the
    `aether_version()` example) is that release's, `<date version> (<label>)`.
    The date version is VERSION on a release commit, otherwise VERSION at the
    release's tag, checked only when the tag is in this clone.

Fix a failure by editing docs/aether_manual.md; the release steps are in
docs/aether_doc_maintenance.md, "Cutting a release".
"""

import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MANUAL = os.path.join(ROOT, "docs", "aether_manual.md")
RELEASE_LABEL = re.compile(r"^(\d+)\.(\d+)$")


def label_key(label):
    """`1.1` is 1.10 and `1.01` is 1.01: a label reads as hundredths."""
    m = RELEASE_LABEL.match(label)
    return (int(m.group(1)), int(m.group(2).ljust(2, "0")))


def read(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


def tag_version(label):
    try:
        out = subprocess.run(["git", "-C", ROOT, "show", f"refs/tags/{label}:VERSION"],
                             capture_output=True, text=True, timeout=30)
    except (OSError, subprocess.SubprocessError):
        return None
    return out.stdout.strip() if out.returncode == 0 else None


def main():
    errors = []
    release = read(os.path.join(ROOT, "RELEASE")).strip()
    notes = os.path.join(ROOT, "docs", "releases")
    if release.endswith("-dev"):
        labels = [f[:-3] for f in os.listdir(notes) if f.endswith(".md") and RELEASE_LABEL.match(f[:-3])]
        if not labels:
            print(f"check_release_docs: RELEASE is {release} and docs/releases/ has no release notes")
            return 1
        label = max(labels, key=label_key)
        date = tag_version(label)
        where = f"the newest release with notes in docs/releases/ (RELEASE is {release})"
    else:
        label = release
        date = read(os.path.join(ROOT, "VERSION")).strip()
        where = "RELEASE"
        if not os.path.exists(os.path.join(notes, f"{label}.md")):
            errors.append(f"RELEASE is {label} but docs/releases/{label}.md does not exist")

    text = read(MANUAL)
    head = "\n".join(text.splitlines()[:8])
    m = re.search(r"^\*For people learning and using Aether ([^*\s]+?)\.\*$", head, re.M)
    if not m:
        errors.append("the manual has no subtitle `*For people learning and using Aether <label>.*` in its first lines")
    elif m.group(1) != label:
        errors.append(f"the manual's subtitle names Aether {m.group(1)}, not {label}")

    sec = re.search(r"^## (?:\d+\. )?Release labels and versions\n(.*?)(?=^## |\Z)", text, re.M | re.S)
    if not sec:
        errors.append("the manual has no section `Release labels and versions`")
    else:
        body = sec.group(1)
        listed = re.search(r"then\s+((?:`[^`]+`(?:,\s*|\s+and\s+)?)+)", body)
        names = re.findall(r"`([^`]+)`", listed.group(1)) if listed else []
        if not names or names[-1] != label:
            errors.append(f"its list of releases ends with {names[-1] if names else 'nothing'}, not `{label}`")
        bullet = re.search(r"\*\*The release label\*\* \(`([^`]+)`", body)
        if not bullet or bullet.group(1) != label:
            errors.append(f"its release-label bullet shows `{bullet.group(1) if bullet else '?'}`, not `{label}`")
        shown = re.findall(r"(\d{4}-\d{2}-\d{2}-\d+) \(([^)\s]+)\)", body)
        bullet_date = re.search(r"\*\*The date version\*\* \(`([^`]+)`", body)
        if not shown:
            errors.append("it shows no version line `<date version> (<label>)`")
        for d, lab in shown:
            if lab != label:
                errors.append(f"it shows the version line `{d} ({lab})`, not one of {label}")
            elif date and d != date:
                errors.append(f"it shows `{d} ({lab})`, but {label}'s date version is {date}")
        if shown and bullet_date and bullet_date.group(1) != shown[0][0]:
            errors.append(f"its date-version bullet shows `{bullet_date.group(1)}`, its example `{shown[0][0]}`")

    if errors:
        print(f"check_release_docs: the manual should name {label}, {where}:")
        for e in errors:
            print(f"  - {e}")
        return 1
    print(f"check_release_docs: the manual names {label}" + (f" ({date})" if date else " (its tag is not in this clone)"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
