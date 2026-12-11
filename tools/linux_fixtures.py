#!/usr/bin/env python3
"""Build aether for Linux in a local Docker image and run tests/run.sh there.

The landing gates run on macOS. A bug that only shows under glibc passed all of
them for about 50 pushes (2026-12-10 to 2026-12-11) while main's Linux CI
failed: `snprintf(x, n, "%s", x)` keeps the text on macOS and empties it on
Linux, and no sanitizer reports it. This is that check, before the push:
tests/run.sh, which ends with every fixture in tests/fx.

It never downloads anything. The image (AETHER_LINUX_IMAGE, default gcc:latest)
has to be there already, with gcc, make, python3 and the curl and sqlite
headers; it needs no cmake, because the source list and flags come from a
configure on the host. Without Docker, the image or one of those, it says why
and exits 77, which CTest shows as Skipped. The sources are mounted read-only
and the container has no network.

    python3 tools/linux_fixtures.py                     # objects in build/linux-fixtures
    python3 tools/linux_fixtures.py --core DIR --rea DIR --work DIR   # candidate engines

Exit status: 0 passed, 1 the build or a test failed, 77 skipped.
"""
import argparse
import json
import os
import shlex
import shutil
import subprocess
import sys

SKIP = 77
ROOT = os.path.realpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
TARGETS = ("/aether.dir/", "/pscal_core_static.dir/")
# what CMakeLists.txt adds on Linux
LINUX_DEFS = ["-D_GNU_SOURCE", "-D_POSIX_C_SOURCE=200809L"]
LIBS = "-lcurl -lsqlite3 -lm -lpthread -ldl"
PROBE = ("command -v gcc make python3 >/dev/null && "
         "echo '#include <curl/curl.h>\n#include <sqlite3.h>' | gcc -E - >/dev/null 2>&1")


def skip(why):
    print("linux fixtures: SKIPPED, " + why)
    sys.exit(SKIP)


def find_docker():
    extra = os.pathsep.join(["/usr/local/bin", "/opt/homebrew/bin"])
    return shutil.which("docker", path=os.environ.get("PATH", "") + os.pathsep + extra)


def quiet(cmd, seconds=60):
    try:
        return subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                              stdin=subprocess.DEVNULL, timeout=seconds).returncode == 0
    except subprocess.TimeoutExpired:
        return False


def configure(work, core, rea):
    """A default configure of its own, so the caller's build options do not matter."""
    conf = os.path.join(work, "configure")
    cmd = ["cmake", "-S", ROOT, "-B", conf, "-DCMAKE_BUILD_TYPE=Release",
           "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON"]
    if core:
        cmd.append("-DFETCHCONTENT_SOURCE_DIR_PSCAL_CORE=" + core)
    if rea:
        cmd.append("-DFETCHCONTENT_SOURCE_DIR_REA=" + rea)
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode:
        print(r.stdout[-3000:])
        print("linux fixtures: FAILED, cmake could not configure")
        sys.exit(1)
    with open(os.path.join(conf, "compile_commands.json")) as f:
        return json.load(f)


def makefile(entries, out):
    """One rule per source, with the host's -I, -D and -std flags."""
    rules, objects = [], []
    for e in entries:
        args = shlex.split(e["command"]) if "command" in e else e["arguments"]
        obj = e.get("output") or args[args.index("-o") + 1]
        if not any(t in "/" + obj for t in TARGETS):
            continue
        flags, i = [], 1
        while i < len(args):
            if args[i] in ("-I", "-isystem", "-D"):
                flags += args[i:i + 2]
                i += 1
            elif args[i].startswith(("-I", "-D", "-std=")):
                flags.append(args[i])
            i += 1
        src = os.path.realpath(os.path.join(e["directory"], e["file"]))
        name = "%s/%03d_%s.o" % (out, len(objects), os.path.basename(src))
        cmd = ["gcc", "-w", "-O2", "-MMD", "-MP"] + LINUX_DEFS + flags + ["-c", src, "-o", name]
        objects.append(name)
        # the objects depend on this file too, so a changed flag rebuilds them
        rules.append("%s: %s %s/Makefile\n\t%s\n"
                     % (name, src, out, " ".join(shlex.quote(a) for a in cmd).replace("$", "$$")))
    if not objects:
        print("linux fixtures: FAILED, no sources in compile_commands.json")
        sys.exit(1)
    exe = out + "/aether"
    return "%s: %s\n\tgcc -o $@ $^ %s\n\n%s\n-include %s/*.d\n" % (
        exe, " ".join(objects), LIBS, "\n".join(rules), out)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--work", default=os.path.join(ROOT, "build", "linux-fixtures"),
                    help="scratch directory, kept for the next run (default build/linux-fixtures)")
    ap.add_argument("--core", help="pscal-core sources to build instead of external/pscal-core")
    ap.add_argument("--rea", help="rea sources to build instead of external/rea")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--image", default=os.environ.get("AETHER_LINUX_IMAGE", "gcc:latest"))
    a = ap.parse_args()

    docker = find_docker()
    if not docker:
        skip("no docker here")
    if not quiet([docker, "info"], 30):
        skip("the docker daemon does not answer")
    if not quiet([docker, "image", "inspect", a.image]):
        skip("the image %s is not here, and this never pulls one" % a.image)
    if not quiet([docker, "run", "--rm", "--network", "none", a.image, "sh", "-c", PROBE], 120):
        skip("the image %s lacks gcc, make, python3 or the curl and sqlite headers" % a.image)

    work = os.path.realpath(a.work)
    out = os.path.join(work, "out")
    os.makedirs(out, exist_ok=True)
    core, rea = (os.path.realpath(p) if p else None for p in (a.core, a.rea))
    text = makefile(configure(work, core, rea), out)
    mk = os.path.join(out, "Makefile")
    if not os.path.exists(mk) or open(mk).read() != text:
        with open(mk, "w") as f:
            f.write(text)

    # every directory keeps its host path inside, so the host's flags work as they are
    mounts = []
    for d in [ROOT] + [p for p in (core, rea) if p]:
        mounts += ["-v", "%s:%s:ro" % (d, d)]
    mounts += ["-v", "%s:%s" % (work, work)]
    script = ("make -s -j%d -f %s/Makefile >%s/make.log 2>&1 || "
              "{ grep -E 'error|undefined|\\*\\*\\*' %s/make.log | head -20; "
              "echo 'linux fixtures: FAILED to build'; exit 1; }\n"
              "cd %s && AETHER_BIN=%s/aether bash tests/run.sh >%s/run.log 2>&1\n"
              "rc=$?\n"
              "if [ $rc -ne 0 ]; then grep -m 40 -E '^FAIL' %s/run.log || tail -15 %s/run.log; fi\n"
              "exit $rc" % ((a.jobs,) + tuple(shlex.quote(x) for x in
                            (out, out, out, ROOT, out, out, out, out))))
    rc = subprocess.run([docker, "run", "--rm", "--init", "--network", "none",
                         "--user", "%d:%d" % (os.getuid(), os.getgid()),
                         "-e", "HOME=/tmp"] + mounts + [a.image, "sh", "-c", script],
                        stdin=subprocess.DEVNULL).returncode
    if rc == 0:
        with open(os.path.join(out, "run.log"), errors="replace") as f:
            counts = [l.strip() for l in f if l.startswith("fixtures: ")]
        print("linux fixtures: passed on %s; %s" % (a.image, counts[-1] if counts else "tests/run.sh ok"))
        return 0
    print("linux fixtures: FAILED on %s (logs in %s)" % (a.image, out))
    return 1


if __name__ == "__main__":
    sys.exit(main())
