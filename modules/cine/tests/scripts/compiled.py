#!/usr/bin/env python3
"""Looks into the finished module for what no test on a PC can see, because the camera's compiler sees other headers there.

compiled.py [modules/cine/build/cine.mo]

The waveform unit belongs to core 1, and Canon's program is changed from core 0, so the module has to know on which core it runs. get_cpu_id() of
arm-mcr.h always says 0 in a module: with it every diagram is refused, and all tests on a PC are still good. So: cine_core_number() is there, it reads
the number from the processor (MPIDR), the driver's table has it, and get_cpu_id() is nowhere in the module.

A unit of the chip is touched only in the files with a name that ends in _driver.c: no other source calls a function of Canon's that works on one.

And Canon's vsnprintf knows less than the one of a PC. What it does not know, such as "%.20s" or "%u", it prints as it stands, and all numbers behind it
move by one place. "%%" does the same. So no text of the module has something like that."""
import glob, os, re, struct, sys

TOP = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../.."))


def text(data, at):
    return data[at:data.index(b"\0", at)].decode()


def problems(data):
    """What is wrong with the module in these bytes (ELF, 32 bits, before it is loaded)"""
    if data[:6] != b"\x7fELF\x01\x01":
        return ["this is no module"]
    start, = struct.unpack_from("<I", data, 32)
    size, count = struct.unpack_from("<HH", data, 46)
    sections = [struct.unpack_from("<10I", data, start + i * size) for i in range(count)]     # name type flags address offset size link info align each
    table = next((s for s in sections if s[1] == 2), None)
    if not table:
        return ["it has no list of names"]
    names = sections[table[6]][4]
    symbols = [struct.unpack_from("<IIIBBH", data, table[4] + i * 16) for i in range(table[5] // 16)]     # name value size info other section
    called = [text(data, names + s[0]) for s in symbols]
    found = []
    if any(re.match(r"get_cpu_id\b", n) for n in called):
        found.append("get_cpu_id() is in it, which always says core 0 in a module: use cine_core_number()")
    core = [i for i, n in enumerate(called) if n == "cine_core_number" and 0 < symbols[i][5] < count]
    if not core:
        return found + ["cine_core_number() is not in it"]
    _, value, length, _, _, where = symbols[core[0]]
    at = sections[where][4] + (value & ~1)
    halves = struct.unpack_from("<%dH" % (length // 2), data, at)
    if not any(a == 0xEE10 and b & 0x0FFF == 0x0FB0 for a, b in zip(halves, halves[1:])):     # mrc p15, 0, any register, c0, c0, 5
        found.append("cine_core_number() does not read the number of the core from the processor")
    driver = [s for i, s in enumerate(symbols) if called[i] == "cine_canon" and 0 < s[5] < count]
    if not driver or not any(
            r[1] == 9 and r[7] == driver[0][5] and any(
                driver[0][1] <= place < driver[0][1] + driver[0][2] and info >> 8 == core[0]
                for place, info in struct.iter_unpack("<II", data[r[4]:r[4] + r[5]]))
            for r in sections):
        found.append("the driver's table cine_canon does not have cine_core_number()")
    return found


def in_sources(files):
    """An inlined get_cpu_id() leaves no name in the module"""
    found = []
    for path in files:
        with open(path, encoding="utf8") as f:
            source = re.sub(r"/\*.*?\*/|//[^\n]*", lambda m: "\n" * m[0].count("\n"), f.read(), flags=re.S)
        found += ["%s:%d: get_cpu_id() always says 0 in a module: use cine_core_number()" % (os.path.basename(path), i)
                  for i, line in enumerate(source.split("\n"), 1) if re.search(r"\bget_cpu_id\b", line)]
    return found


UNITS = re.compile(r"\bCINE_FN_\w+|\bDISP_Layer\w+|\bcine_canon\.(?:on_done|area|levels|matrix|spot|line|start|colour|opacity|show|hide|unhide|level_unit|range|range_on|range_colour)\b")


def outside_drivers(files):
    """Calls for a unit of the chip in a file that is no driver"""
    found = []
    for path in files:
        if path.endswith(".c") and not path.endswith("_driver.c"):
            with open(path, encoding="utf8") as f:
                source = re.sub(r"/\*.*?\*/", lambda m: "\n" * m[0].count("\n"), f.read(), flags=re.S)
            found += ["%s:%d: %s works on a unit of the chip: only a file *_driver.c may" % (os.path.basename(path), source.count("\n", 0, m.start()) + 1, m[0])
                      for m in UNITS.finditer(source)]
    return found


FORMAT = re.compile(r"%#?\+?[0 ]?[1-9]?(l?[dxXos]|(?<=[1-9])c)")        # all that Canon's vsnprintf can do: one digit for the width, no "-", no ".", no %u


def formats(files):
    """Texts whose numbers would be wrong on the camera: "%%" before another number, and what Canon's vsnprintf does not know"""
    found = []
    for path in files:
        with open(path, encoding="utf8") as f:
            source = re.sub(r"/\*.*?\*/", lambda m: "\n" * m[0].count("\n"), f.read(), flags=re.S)
        for literal in re.finditer(r'"(?:[^"\\\n]|\\.)*"(?:\s*"(?:[^"\\\n]|\\.)*")*', source):
            whole = "".join(re.findall(r'"((?:[^"\\\n]|\\.)*)"', literal[0]))
            wrong = set()
            for one in re.finditer(r"%%|%[-+ #0-9.*]*(?:hh?|ll?|z)?[a-zA-Z]", whole):
                if one[0] == "%%":
                    if re.search(r"%[^%]", whole[one.end():].replace("%%", "")):
                        wrong.add('"%%" before another number: use %s with "%"')
                elif not FORMAT.fullmatch(one[0]) and not re.match(r"\d% ", whole[max(one.start() - 1, 0):]):       # "50% to" is a text for the user
                    wrong.add("Canon's vsnprintf does not know " + one[0])
            found += ["%s:%d: %s" % (os.path.basename(path), source.count("\n", 0, literal.start()) + 1, w) for w in sorted(wrong)]
    return found


def main():
    module = sys.argv[1] if len(sys.argv) > 1 else TOP + "/modules/cine/build/cine.mo"
    with open(module, "rb") as f:
        found = problems(f.read())
    files = sorted(glob.glob(TOP + "/modules/cine/src/*.[ch]") + glob.glob(TOP + "/modules/cine/src/*/*.[ch]"))
    found += in_sources(files) + outside_drivers(files) + formats(files)
    for line in found:
        print("%s: %s" % (os.path.basename(module), line))
    if not found:
        print("%s: it knows on which core it runs, only its drivers work on the chip, and Canon's vsnprintf knows all its formats" % os.path.basename(module))
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
