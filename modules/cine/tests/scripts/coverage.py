#!/usr/bin/env python3
"""How much of the module Cine do the PC tests reach? Reads what gcov has counted (make coverage) and says for each source file: functions, lines
and branches, and what is missing. Ends with 1 when a file is below its target.

    coverage.py BUILD_FOLDER [--base COMMIT] [--show FILE] [--only FILE ...]

--base   the changes since that commit are judged by themselves too. In Magic Lantern's own files only those that belong to the module Cine
--show   the numbers of the lines and branches that no test reaches, for this file
--only   judge only these files

The targets, what belongs to the module in Magic Lantern's own files, and what a PC cannot reach and why, stand in coverage.txt."""
import argparse
import collections
import glob
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.abspath(os.path.join(HERE, "../../../.."))
OURS = re.compile(r"modules/cine/src/(?:\w+/)?\w+\.[ch]$")


class File:
    def __init__(self):
        self.functions = {}     # name: [first line, last line, calls]
        self.lines = {}         # number: times
        self.branches = {}      # (line, function): [times]


def read_counts(folder, inlined):
    """Adds up what all programs have counted, a source file can be part of several"""
    files = collections.defaultdict(File)
    for found in glob.glob(os.path.join(folder, "**", "*.gcda"), recursive=True):
        out = subprocess.run([os.environ.get("GCOV", "gcov"), "-b", "--json-format", "--stdout", os.path.basename(found)],
                             cwd=os.path.dirname(found), capture_output=True, text=True, check=True).stdout
        for text in filter(str.strip, out.splitlines()):
            for f in json.loads(text)["files"]:
                name = os.path.normpath(f["file"])
                if not name.startswith(TOP + os.sep):
                    continue
                to = files[os.path.relpath(name, TOP).replace(os.sep, "/")]
                for x in f["functions"]:
                    to.functions.setdefault(x["name"], [x["start_line"], x["end_line"], 0])[2] += x["execution_count"]
                for x in f["lines"]:
                    number = x["line_number"]
                    to.lines[number] = to.lines.get(number, 0) + x["count"]
                    counts = [b["count"] for b in x["branches"]]
                    if counts:
                        old = to.branches.setdefault((number, found if name.endswith(".h") else x.get("function_name", "")), [0] * len(counts))
                        old += [0] * (len(counts) - len(old))
                        for i, count in enumerate(counts):
                            old[i] += count
    for name in [n for n in files if n.endswith(".h")]:
        files[name].branches = one_copy(name, files[name].branches, inlined)
    return files


def one_copy(name, branches, inlined):
    """A function of a header is copied into each function that calls it, once or more: all copies count as one. Several copies in one place
    are added up only for the functions that coverage.txt names. Else each number of outcomes counts by itself, so that nothing that no test takes gets lost"""
    folded, places = {}, functions_in(name)
    several = {n for function in inlined.get(name, ()) if function in places for n in range(places[function][0], places[function][1] + 1)}
    for number in {n for n, _ in branches}:
        copies = [counts for (n, _), counts in branches.items() if n == number]
        sizes = {len(counts) for counts in copies}
        same = number in several and all(size % min(sizes) == 0 for size in sizes)
        for size in [min(sizes)] if same else sizes:
            folded[(number, size)] = [sum(sum(counts[i::size]) for counts in copies if same or len(counts) == size) for i in range(size)]
    return folded


def functions_in(name):
    """{function: (first line, last line)} by the text of the file. The compiler leaves out a static function that nobody calls, so gcov does not know of it"""
    with open(os.path.join(TOP, name), encoding="utf-8", errors="replace") as source:
        text = source.read()
    empty = lambda found: re.sub(r"[^\n]", " ", found[0])
    text = re.sub(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', empty, text, flags=re.S)
    text = re.sub(r"^[ \t]*#(?:[^\n]*\\\n)*[^\n]*", empty, text, flags=re.M)
    found = {}
    text = re.sub(r"__attribute__\s*\(\([^;{}]*?\)\)", empty, text)
    head, at = re.compile(r"(?:^|(?<=\}))[ \t]*\w[^;{}()=]*?\b(\w+)\s*\([^;{}]*\)\s*\{", re.M), 0
    while start := head.search(text, at):       # from the end of one function on, so what stands inside of one is none
        deep, at = 1, start.end()
        while deep and at < len(text):
            deep += {"{": 1, "}": -1}.get(text[at], 0)
            at += 1
        found[start[1]] = (text.count("\n", 0, start.start()) + 1, text.count("\n", 0, at) + 1)
    return found


def read_targets():
    """coverage.txt: "target PATTERN lines branches", "ours FILE PATTERN", "inlined FILE FUNCTION", or "not FILE FUNCTION reason" for what a PC cannot reach"""
    targets, ours, inlined, left_out = [], {}, {}, {}
    with open(os.path.join(HERE, "coverage.txt"), encoding="utf-8") as text:
        for line in text:
            words = line.split(None, 3)
            if not words or words[0].startswith("#"):
                continue
            if words[0] == "target":
                targets.append((re.compile(words[1] + "$"), float(words[2]), float(words[3])))
            elif words[0] == "ours":
                ours[words[1]] = re.compile(line.split(None, 2)[2].strip())
            elif words[0] == "inlined":
                inlined.setdefault(words[1], set()).add(words[2].strip())
            elif words[0] == "not":
                left_out.setdefault(words[1], {})[words[2]] = words[3].strip()
            else:
                sys.exit("coverage.txt: " + line)
    return targets, ours, inlined, left_out


def changed_lines(base):
    """{file: numbers of its lines that are new or other ones since the commit}, for C files"""
    out = subprocess.run(["git", "diff", "--unified=0", "--no-color", "--no-ext-diff", base, "--", "modules/cine", "src", "platform"], cwd=TOP,
                         capture_output=True, text=True, check=True, errors="replace").stdout
    changed, name = {}, None
    for line in out.splitlines():
        if line.startswith("+++ "):
            name = line[6:] if line.startswith("+++ b/") and line.endswith((".c", ".h")) else None
        elif line.startswith("@@") and name:
            first, _, many = re.match(r"@@ -\S+ \+(\d+)(,(\d+))? @@", line).groups()
            changed.setdefault(name, set()).update(range(int(first), int(first) + int(many or 1)))
    return changed


def lines_of_the_module(name, pattern, files):
    """In a file of Magic Lantern's: the lines that belong to the module Cine, by what stands in them or by the name of their function. The rest is not ours to judge"""
    if not pattern:
        return set()
    with open(os.path.join(TOP, name), encoding="utf-8", errors="replace") as text:
        found = {number for number, line in enumerate(text, 1) if pattern.search(line)}
    for function, (first, last, _) in (files[name].functions.items() if name in files else ()):
        if pattern.fullmatch(function):
            found.update(range(first, last + 1))
    return found


def share(part, whole):
    return 100.0 * part / whole if whole else 100.0


def judge(name, f, only, left_out, targets, show):
    """Prints the line of this file. Returns what is wrong with it"""
    inside = [v for k, v in f.functions.items() if k in left_out]
    skip = {n for first, last, _ in inside for n in range(first, last + 1)}
    counts = lambda n: n not in skip and (only is None or n in only)
    functions = {k: v for k, v in f.functions.items() if k not in left_out and (only is None or any(n in only for n in range(v[0], v[1] + 1)))}
    lines = {n: c for n, c in f.lines.items() if counts(n)}
    branches = [(n, c) for (n, _), all_of in f.branches.items() if counts(n) for c in all_of]
    never = [k for k, v in functions.items() if not v[2]]
    reached, taken = sum(1 for c in lines.values() if c), sum(1 for _, c in branches if c)
    want_lines, want_branches = next((l, b) for pattern, l, b in targets if pattern.match(name))
    low_lines, low_branches = share(reached, len(lines)) < want_lines, share(taken, len(branches)) < want_branches
    print("%-56s functions %3d of %3d   lines %4d of %4d %5.1f %%%s  branches %4d of %4d %5.1f %%%s%s" % (
        name, len(functions) - len(never), len(functions), reached, len(lines), share(reached, len(lines)), "!" if low_lines else " ",
        taken, len(branches), share(taken, len(branches)), "!" if low_branches else " ", "" if only is None else "  (only changed lines)"))
    if never:
        print("    never called: " + ", ".join(sorted(never)))
    if show:
        print("    lines that no test reaches:", ", ".join(str(n) for n in sorted(lines) if not lines[n]) or "none")
        print("    lines with a branch that no test takes:", ", ".join(str(n) for n in sorted({n for n, c in branches if not c})) or "none")
    wrong = []
    if never:
        wrong.append("a function that no test calls")
    if low_lines:
        wrong.append("fewer than %g %% of the lines" % want_lines)
    if low_branches:
        wrong.append("fewer than %g %% of the branches" % want_branches)
    return wrong, (len(functions) - len(never), len(functions), reached, len(lines), taken, len(branches))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder")
    parser.add_argument("--base")
    parser.add_argument("--show", action="append", default=[])
    parser.add_argument("--only", nargs="*")
    options = parser.parse_args()
    targets, belongs, inlined, left_out = read_targets()
    files = read_counts(options.folder, inlined)
    for path in (p for depth in ("", "*") for p in glob.glob(os.path.join(TOP, "modules", "cine", "src", depth, "*.[ch]"))):      # also a file that is in no test
        name = os.path.relpath(path, TOP).replace(os.sep, "/")
        there = files[name] if name.endswith(".c") or name in files else File()
        by_text = functions_in(name)
        renamed = [v[0] for function, v in there.functions.items() if function not in by_text]
        for function, (first, last) in by_text.items():
            # copied into those that call it, or called by nobody. A macro can give a function another name than the text has: its first line is known then
            if function not in there.functions and not any(first <= line <= last for line in renamed):
                there.functions[function] = [first, last, max((c for n, c in there.lines.items() if first <= n <= last), default=0)]
        if there.functions:
            files[name] = there
    changed = changed_lines(options.base) if options.base else {}
    for name in [n for n in changed if not OURS.match(n)]:
        changed[name] &= lines_of_the_module(name, belongs.get(name), files)
        if not changed[name]:
            del changed[name]
    faults, total = [], [0] * 6
    for name in sorted(files):
        ours = bool(OURS.match(name))
        if (not ours and name not in changed) or (options.only is not None and name not in options.only):
            continue
        if not files[name].lines:
            if files[name].functions and "*" not in left_out.get(name, {}):
                print("%-56s in no test" % name)
                faults.append((name, ["it is in no test"]))
            continue
        wrong, counts = judge(name, files[name], None if ours else changed[name], left_out.get(name, {}), targets, name in options.show)
        total = [a + b for a, b in zip(total, counts)]
        if ours and name in changed and set(files[name].lines) - changed[name]:     # an older file of ours: also what is new in it, by itself
            new, _ = judge(name, files[name], changed[name], left_out.get(name, {}), targets, True)
            wrong += [w + " in the changed lines" for w in new if w not in wrong]
        if wrong:
            faults.append((name, wrong))
    for name, lines in sorted(changed.items()):
        if not OURS.match(name) and name.endswith(".c") and name not in files and "*" not in left_out.get(name, {}) and options.only is None:
            print("%-56s changed, and in no test" % name)
            faults.append((name, ["it has changed lines and is in no test"]))
    print("%-56s functions %3d of %3d   lines %4d of %4d %5.1f %%   branches %4d of %4d %5.1f %%" % (
        "all together", total[0], total[1], total[2], total[3], share(total[2], total[3]), total[4], total[5], share(total[4], total[5])))
    for name, reasons in sorted(left_out.items()):
        if options.only is not None and name not in options.only:
            continue
        for function, reason in sorted(reasons.items()):
            print("left out: %s %s: %s" % (name, "" if function == "*" else function, reason))
    for name, wrong in faults:
        print("BELOW THE TARGET: %s: %s" % (name, ", ".join(wrong)))
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
