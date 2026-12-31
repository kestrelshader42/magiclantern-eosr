#!/usr/bin/env python3
"""Runs only the PC tests that a change needs, and says in plain words what ran, what did not, and why.

    make -C modules/cine/tests delta BASE=origin/main      what the branch has changed since it left origin/main, with what is not committed yet
    delta.py --base COMMIT [--build FOLDER] [--list]        the same; --list only says what would run, and whether the camera's program and the module
                                                            have to be built. --answers FILE writes that down too, for the workflow: base=COMMIT, tests=yes, build=no

How it decides about the tests. The compiler itself says which files each test is made of, headers too (make files):
- A test runs when one of its files has changed. A file of one camera belongs only to the tests for that camera.
- A changed test brings the other tests of the same sources with it: only all of them together show how much of these sources is still reached.
- Everything runs when the test tools or the workflow have changed, when a file of the module Cine is in no test or is gone, or when the change is not known.
- Text files need no test, and C files of which only comments have changed. Where a file or its headers ask for the number of a line (__LINE__), the lines
  must have kept their places too.
Then coverage.py looks at the changed sources: each file as a whole, and its changed lines by themselves.

The build is needed for each change but those that NOT_BUILT or a text explains. So a new folder that nobody has thought of is built."""
import argparse
import glob
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.dirname(HERE)
TOP = os.path.dirname(os.path.dirname(os.path.dirname(TESTS)))
TOOLS = "modules/cine/tests/"
WORKFLOW = ".github/workflows/cine-tests.yml"
OURS = re.compile(r"modules/cine/")        # also its Makefile, which no test reads: then everything runs
TEST_TOOLS = {TOOLS + name for name in ("Makefile", "scripts/coverage.py", "scripts/coverage.txt", "scripts/delta.py")} | {WORKFLOW}

# What neither the program of a camera (without its zip file) nor the module Cine is made of: its tests, and all modules and cameras but ours
NOT_BUILT = re.compile(r"(developer_guide|doc|docs|doxygen|features|icons|installer|minimal|scripts|tools|modules/(?!cine/)[^/]+|modules/cine/tests|platform/[^/]+)/")


def run(*command, **more):
    # Without the settings of the make that has called us: with "make -j" the inner make would add lines of its own to its answer
    surroundings = {name: value for name, value in os.environ.items() if name not in ("MAKEFLAGS", "MFLAGS", "MAKELEVEL")}
    return subprocess.run(command, cwd=TOP, capture_output=True, text=True, errors="replace", env=surroundings, **more)


def changed_files(base):
    """(the commit that the change starts from, {file: True when it is there no more}), or (None, reason)"""
    if not base:
        return None, "no commit to compare with was given"
    there = lambda name: re.fullmatch(r"[0-9A-Za-z_][0-9A-Za-z_./@{}~^-]*", name) and not run("git", "cat-file", "-e", name + "^{commit}").returncode
    base = next(filter(there, (base, "origin/" + base)), None)      # GitHub's copy knows a branch only by its second name
    if not base:
        return None, "the commit to compare with is not known"
    start = run("git", "merge-base", base, "HEAD").stdout.strip()
    if not start:
        return None, "the branch has no commit in common with the one to compare with"
    changed = run("git", "diff", "--name-only", "--no-renames", "--no-ext-diff", "-z", start, "--", check=True).stdout.split("\0")
    new = run("git", "ls-files", "--others", "--exclude-standard", "-z", check=True).stdout.split("\0")
    return start, {name: not os.path.exists(os.path.join(TOP, name)) for name in filter(None, changed + new)}


def only_comments(start, name, files):
    """The same program text before and after, as the compiler sees it. A test names its sources in a comment, so that line counts too.
    files: this one, and those that it is compiled with"""
    if not name.endswith((".c", ".h", ".cc")):
        return False
    before = run("git", "show", start + ":" + name)
    if before.returncode:
        return False
    with open(os.path.join(TOP, name), encoding="utf-8", errors="replace") as text:
        both = [before.stdout, text.read()]
    places = [] if any(asks_for_line_numbers(f) for f in files) else ["-P"]
    stripped = [run(os.environ.get("CC", "gcc"), "-fpreprocessed", "-dD", "-E", *places, "-w", "-x", "c", "-", input=text) for text in both]
    if any(s.returncode for s in stripped):
        return False
    return stripped[0].stdout == stripped[1].stdout and re.findall("FROM:.*", both[0]) == re.findall("FROM:.*", both[1])


def compiled_with(name, files):
    """This file and the headers that it includes, of these files. A header can use what stands in front of it, so for a header it is all of them"""
    headers = {n for n in files if n.endswith(".h") and not n.startswith("..")}
    if name.endswith(".h"):
        return {name} | headers
    found, new = set(), [name]
    while new:
        found.add(new[0])
        with open(os.path.join(TOP, new.pop(0)), encoding="utf-8", errors="replace") as text:
            asked = {os.path.basename(h) for h in re.findall(r'^[ \t]*#[ \t]*include[ \t]*[<"]([^>"]+)', text.read(), re.M)}
        new += sorted({h for h in headers if os.path.basename(h) in asked} - found - set(new))
    return found


def asks_for_line_numbers(name):
    with open(os.path.join(TOP, name), encoding="utf-8", errors="replace") as text:
        return "__LINE__" in text.read()


def tests_and_files():
    """{(camera, test): its files}, and the reason when the compiler could not say it for all"""
    out = run("make", "--no-print-directory", "-s", "-C", os.path.join(TOP, TOOLS), "files")
    tests = {}
    for line in out.stdout.splitlines():
        found = re.match(r"(\S+) (test_\S+): (.*)", line)
        if found:
            names = [n for n in found[3].split() if not n.endswith(":")]
            tests[(found[1], found[2])] = {os.path.relpath(os.path.join(TOP, n), TOP).replace(os.sep, "/") if n != "UNKNOWN" else n for n in names}
    if out.returncode or not tests:     # part of the list would look like a change that needs less
        sys.exit("make files does not work:\n" + out.stdout[-2000:] + out.stderr)
    unknown = sorted({test for (_, test), files in tests.items() if "UNKNOWN" in files})
    return tests, "the compiler cannot say what belongs to " + ", ".join(unknown) if unknown else ""


def why_build(changed):
    """Which change needs a new build, or "" when none does"""
    cameras = run("make", "--no-print-directory", "-s", "-C", os.path.join(TOP, TOOLS), "cameras", check=True).stdout.splitlines()
    ours = tuple("platform/%s.%s/" % tuple(line.split()[1:]) for line in cameras) + (TOOLS + "Makefile", TOOLS + "scripts/compiled.py")       # the build uses both
    for name in sorted(changed):
        text = name.endswith((".md", ".txt", ".rst")) and name != "modules/cine/README.rst"         # that one becomes the module's help
        if not text and (name.startswith(ours) or not NOT_BUILT.match(name)):
            return name + " has changed"
    return ""


def choose(start, changed, tests, unknown):
    """What the change needs: {(camera, test): reason}, the sources to judge (None: all), and what needs no test {file: reason}"""
    needs, judged, nothing = {}, set(), {}
    everything = unknown
    for name in sorted(changed):
        users = [t for t, files in tests.items() if name in files]
        if name.endswith((".md", ".rst", ".txt")) and name not in TEST_TOOLS:
            nothing[name] = "a text"
        elif name in TEST_TOOLS:
            everything = everything or name + " belongs to the test tools"
        elif changed[name]:
            if OURS.match(name):
                everything = everything or name + " is gone"
            else:
                nothing[name] = "is gone, and no test asks for it"
        elif not users:
            if OURS.match(name):
                everything = everything or name + " is in no test"
            else:
                nothing[name] = "is in no test"
        elif only_comments(start, name, compiled_with(name, set().union(*(tests[t] for t in users)))):
            nothing[name] = "only comments have changed"
        else:
            for t in users:
                needs.setdefault(t, name + " has changed")
            if not name.startswith(TOOLS):
                judged.add(name)
            else:       # a test, or a stand-in that tests have in common: the sources behind it are judged again
                judged.update(n for t in users for n in tests[t] if re.match(r"modules/cine/src/(?:\w+/)?\w+\.c$", n))
    if everything:
        return {t: everything for t in tests}, None, nothing
    for t, files in tests.items():
        both = sorted(files & judged)
        if both and t not in needs:
            needs[t] = "it tests " + both[0] + " too, whose coverage is judged"
    return needs, judged, nothing


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--base", required=True)
    parser.add_argument("--build", default=os.environ.get("OUT") or os.path.join(TESTS, "build"))
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--answers")
    options = parser.parse_args()

    tests, unknown = tests_and_files()
    start, changed = changed_files(options.base)
    if start:
        print("Changed since %s: %d files" % (start[:12], len(changed)))
        needs, judged, nothing = choose(start, changed, tests, unknown)
        build = why_build(changed)
    else:
        needs, judged, nothing = {t: changed for t in tests}, None, {}
        build = changed
    for reason in sorted(set(nothing.values())):
        names = sorted(n for n in nothing if nothing[n] == reason)
        print("  needs no test, %s: %s%s" % (reason, ", ".join(names[:10]), " and %d more" % (len(names) - 10) if len(names) > 10 else ""))
    for camera in sorted({c for c, _ in tests}):
        mine = sorted(t for c, t in tests if c == camera)
        chosen = [t for t in mine if (camera, t) in needs]
        print("%s: %d of %d tests run" % (camera, len(chosen), len(mine)))
        for reason in sorted({needs[(camera, t)] for t in chosen}):
            print("  run: %s\n       because %s" % (", ".join(t for t in chosen if needs[(camera, t)] == reason), reason))
        if chosen and len(chosen) < len(mine):
            print("  not run: %s\n       because nothing that they are made of has changed" % ", ".join(t for t in mine if t not in chosen))
    if not needs:
        print("Nothing to test")
    if options.list:
        print("Build of the program and the module: " + ("yes, because " + build if build else "no, because nothing that they are made of has changed"))
    if options.answers:
        with open(options.answers, "a", encoding="utf-8") as answers:
            answers.write("base=%s\ntests=%s\nbuild=%s\n" % (start or "", "yes" if needs else "no", "yes" if build else "no"))
    if not needs or options.list:
        return 0
    sys.stdout.flush()

    folder, wrong = os.path.join(os.path.abspath(options.build), "coverage"), False
    for found in glob.glob(os.path.join(folder, "**", "*.gcda"), recursive=True):
        os.remove(found)
    for camera in sorted({c for c, _ in needs}):
        chosen = " ".join(sorted(t for c, t in needs if c == camera))
        wrong |= subprocess.run(["make", "--no-print-directory", "-s", "-j%d" % (os.cpu_count() or 1), "-C", TESTS, "test", "COVERAGE=1",
                                 "CAMERA=" + camera, "TESTS=" + chosen, "OUT=" + os.path.dirname(folder) + "/coverage"]).returncode != 0
    if wrong:
        print("Coverage is not judged, because not all tests are good")
        return 1
    command = [sys.executable, os.path.join(HERE, "coverage.py"), folder]
    if start:
        command += ["--base", start]
    if judged is not None:
        command += ["--only"] + sorted(judged)
    return subprocess.run(command).returncode


if __name__ == "__main__":
    sys.exit(main())
