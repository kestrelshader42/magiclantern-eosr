"""Host tests of the module cine_micro: that the waveform comes, stays and comes back, what it refuses, and what the log says.
Run: python3 modules/cine_micro/tests/test_cine_micro.py
Needs Linux (or WSL) and gcc, no ROM: the real cine.c and the files of cine that decide are compiled for the PC, with the made-up camera of
fake_camera.c behind them."""
import ctypes
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
import unittest
import zlib

HERE = Path(__file__).resolve().parent
SRC = HERE.parent / "src"
HEADER = next(SRC.glob("cine_r[0-9]*.h"))
SOURCES = [HERE / "fake_camera.c", SRC / "cine_crc.c"] + [SRC / "diagrams" / f"cine_{name}.c" for name in (
    "scale", "waveform", "waveform_driver", "waveform_layer_driver", "waveform_open_driver", "waveform_plan", "waveform_program")]
ROM = 0xE0000000
NOP = 0xBF00BF00


def number(name):
    return int(re.search(rf"#define CINE_{name}\s+(\w+)", HEADER.read_text())[1], 0)


HOOK, LIST_WORD, PATH = number("HOOK"), number("LIST_WORD"), number("PATH")
# the live picture of Full HD on this camera
WIDTH = next(int(width) for width, height in re.findall(r"\{(\d+), (\d+), \d+\}", HEADER.read_text().split("CINE_SIZES")[1]) if height == "1080")


def made_up_program():
    """Canon's program: only the words at the hook, and lists of memory users with a place for the unit's writer in window 2."""
    text = HEADER.read_text()
    lists = int(re.search(r"\{(0xE\w+),\s*844,", text)[1], 16)
    entries = [0x17F] * 422
    entries[100:104] = [0x10, 0x8D, 0x48, 0x20]
    rom = bytearray(0x1000000)
    struct.pack_into("<422H", rom, lists - ROM, *entries)
    struct.pack_into("<I", rom, LIST_WORD - ROM, lists)
    struct.pack_into("<2I", rom, HOOK - ROM, NOP, NOP)

    def with_new_sum(match):
        start, size = int(match[1], 16) - ROM, int(match[2])
        return f"{{{match[1]}, {size}, {zlib.crc32(rom[start:start + size]):#x}}}"
    text = re.sub(r"\{(0xE\w+),\s*(\d+), 0x\w+\}", with_new_sum, text)
    text = re.sub(r"(CINE_LIST_CRC\s+)\w+", rf"\g<1>{zlib.crc32(rom[lists - ROM:lists - ROM + 844]):#x}", text)
    return rom, text


class Camera(unittest.TestCase):
    """Each test has a fresh camera: a copy of the library with its own variables."""

    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        folder = Path(cls.tmp.name)
        cls.rom, header = made_up_program()
        (folder / "camera_on_pc.h").write_text(header)
        cls.library = folder / "camera.so"
        includes = [part for path in (folder, HERE, SRC, SRC / "diagrams") for part in ("-I", str(path))]
        proc = subprocess.run([shutil.which("gcc") or "cc", "-std=gnu11", "-O1", "-g", "-w", "-shared", "-fPIC", "-DCINE_ON_PC", f"-DWIDTH={WIDTH}",
                               "-DCONFIG_CINE_MEMORY_CHECK", '-DCINE_CAMERA_FILE="camera_on_pc.h"', *includes, *map(str, SOURCES),
                               "-o", str(cls.library)], capture_output=True, text=True)
        if proc.returncode:
            raise AssertionError(proc.stdout + proc.stderr)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def setUp(self):
        own = Path(self.tmp.name) / (self.id().split(".")[-1] + ".so")
        shutil.copy(self.library, own)
        self.camera = ctypes.CDLL(str(own))
        self.camera.get_word.restype = ctypes.c_uint32
        self.camera.row_text.restype = ctypes.c_char_p
        self.program = (ctypes.c_uint8 * len(self.rom)).from_buffer_copy(self.rom)
        self.camera.prepare(self.program)

    def get(self, name):
        return ctypes.c_int.in_dll(self.camera, name).value

    def text(self, name, size):
        return (ctypes.c_char * size).in_dll(self.camera, name).value.decode()

    def log(self):
        return self.text("card", 60000)

    def set(self, **settings):
        for name, value in settings.items():
            ctypes.c_int.in_dll(self.camera, name).value = value

    def switch_on(self, seconds=40, **settings):
        """Sets up the camera, switches it and the row on, and leaves it alone for so long. Returns the log."""
        self.set(**settings)
        self.camera.run()
        self.camera.switch_row(1)
        return self.go_on(seconds)

    def go_on(self, seconds):
        self.camera.go_on(int(1000 * seconds))
        self.assertEqual(self.text("fault", 200), "")
        return self.log()

    def switch_in_menu(self, on, seconds=2):
        """As a user does it: the menu holds the live view off, for so long after the row was switched."""
        self.camera.open_menu()
        self.go_on(1)
        self.camera.switch_row(on)
        self.go_on(seconds)
        self.camera.close_menu()

    def messages(self):
        return self.get("boxes"), self.text("box", 200).replace("\n", " ")

    def change_in_menu(self, change):
        self.camera.open_menu()
        change()
        self.go_on(1)
        self.camera.close_menu()

    def is_shown(self):
        return self.get("layer_on")


class RowOff(Camera):
    """Nothing starts by itself, and switching off puts everything back."""

    def test_nothing_is_changed_or_opened_before_the_row_is_on(self):
        self.camera.run()
        self.go_on(120)
        self.assertEqual((self.get("rom_changes"), self.get("openings"), self.is_shown()), (0, 0, 0))
        self.assertNotIn("the live view stops", self.log())

    def test_the_patches_go_out_and_the_pages_back(self):
        self.switch_on(pages_there=1)
        free = self.get("free_memory")
        self.switch_in_menu(0)
        log = self.go_on(60)
        self.assertEqual((self.get("patches_in"), self.is_shown(), self.get("num_patches")), (0, 0, 9), log)
        self.assertEqual(self.get("lv"), 1)
        self.assertEqual(self.get("free_memory") - free, 0x20000)
        self.assertRegex(log, r"switched off\n(.*\n)*  3 patches are out, interrupts off for \d+ us\n  memory, patches out: (.*\n)*  memory, pages were given back: "
                              r".* pages 0 of 1, .* patches 9\n")

    def test_off_outside_a_menu_leaves_the_live_view_alone(self):
        self.switch_on()
        stops = self.log().count("the live view stops")
        self.camera.switch_row(0)
        self.go_on(10)
        self.assertEqual((self.get("patches_in"), self.is_shown(), self.log().count("the live view stops")), (3, 0, stops))
        self.camera.turn_dial(0)
        self.camera.turn_dial(1)
        self.go_on(10)
        self.assertEqual((self.get("openings"), self.is_shown()), (1, 0), "a live view while the row is off has opened the unit")

    def test_nothing_goes_out_during_a_clip(self):
        self.switch_on()
        self.set(recording=1)
        self.camera.switch_row(0)
        self.go_on(30)
        self.set(recording=0)
        self.go_on(10)
        self.assertEqual((self.get("patches_in"), self.is_shown()), (3, 0))
        self.change_in_menu(lambda: None)
        self.assertEqual(self.get("patches_in"), 0, self.log())

    def test_in_photo_mode_too(self):
        self.switch_on()
        self.camera.turn_dial(0)
        self.switch_in_menu(0)
        self.assertEqual(self.get("patches_in"), 0, self.log())

    def test_a_refusal_while_they_go_out_is_tried_again(self):
        self.switch_on(unpatch_errors=2)
        self.switch_in_menu(0, 5)
        self.assertRegex(self.log(), r"patches still in after \d+ us: unit closed 1, error 200")
        self.assertEqual(self.get("patches_in"), 0)

    def test_on_again_shows_it_again(self):
        self.switch_on()
        for on in (0, 1):
            self.camera.switch_row(on)
            self.go_on(30)
        self.assertTrue(self.is_shown(), self.log())
        self.assertEqual(self.log().count("GOOD\n"), 2)

    def test_off_before_ten_seconds_is_not_checked(self):
        self.switch_on(12)
        self.assertTrue(self.is_shown())
        self.camera.switch_row(0)
        self.assertIn("NOT CHECKED (no 10 seconds with the waveform)", self.go_on(10))


class RowText(Camera):
    """What the menu says below the row."""

    def text_of_row(self):
        return self.camera.row_text().decode()

    def test_ready_after_the_camera_was_checked(self):
        self.camera.run()
        self.go_on(1)
        self.assertEqual(self.text_of_row(), "checking the camera: a few seconds, when the menu is closed")
        self.go_on(9)
        self.assertEqual(self.text_of_row(), "ready")
        self.switch_in_menu(1)
        self.go_on(20)
        self.assertEqual(self.text_of_row(), "ready")

    def test_a_failed_check_before_it_is_switched_on(self):
        self.set(cine_on=1)
        self.camera.run()
        self.go_on(5)
        self.assertEqual(self.text_of_row(), "the module cine is on, switch it off first")

    def test_too_few_patches_before_it_is_switched_on(self):
        self.set(num_patches=62)
        self.assertIn("fewer than 3 patches are free", self.text_of_row())

    def test_our_own_three_do_not_count(self):
        self.switch_on(num_patches=61)
        self.assertEqual((self.is_shown(), self.text_of_row()), (1, "ready"))

    def test_a_setting_in_the_way(self):
        self.switch_on(1, raw_on=1)
        self.assertEqual(self.text_of_row(), "RAW video is on")

    def test_why_it_gave_up(self):
        self.switch_on(90, unit_stays_shut=1)
        self.assertIn("not open", self.text_of_row())
        self.camera.switch_row(0)
        self.go_on(1)
        self.assertEqual(self.text_of_row(), "ready")


class SwitchedOnInTheMenu(Camera):
    """What a user sees: the camera is checked long before, and the waveform is there as soon as the menu is closed."""

    def test_the_picture_does_not_stop_and_the_waveform_comes_within_a_second(self):
        self.camera.run()
        self.go_on(10)
        self.switch_in_menu(1)
        self.go_on(1)
        self.assertTrue(self.is_shown(), self.log())
        self.assertNotIn("the live view stops", self.log())
        self.assertEqual(self.messages()[0], 0)
        self.assertRegex(self.log(), r"the first map \d{2,3} ms after the live view was free, 2\d{3} ms after switching on\n")

    def test_the_patches_go_out_in_the_menu_too(self):
        self.camera.run()
        self.go_on(10)
        for on in (1, 0):
            self.switch_in_menu(on)
            self.go_on(5)
        self.assertEqual((self.get("patches_in"), self.is_shown()), (0, 0), self.log())
        self.assertNotIn("the live view stops", self.log())

    def test_the_camera_is_checked_once(self):
        self.camera.run()
        self.assertEqual(self.go_on(10).count("the camera is checked, all good"), 1)
        for on in (1, 0, 1):
            self.switch_in_menu(on)
            self.go_on(5)
        self.assertTrue(self.is_shown())
        self.assertEqual(self.log().count("does Canon use the memory"), 1)
        self.assertNotIn("the live view stops", self.log())

    def test_a_menu_closed_at_once_needs_a_stop_and_a_message(self):
        self.camera.run()
        self.go_on(10)
        self.switch_in_menu(1, 0)
        self.go_on(8)
        self.assertTrue(self.is_shown(), self.log())
        self.assertEqual(self.log().count("the live view stops"), 1)
        self.assertEqual(self.messages(), (1, "HW Waveform: comes in a few seconds"))

    def test_before_the_check_is_done_there_is_a_message(self):
        self.camera.run()
        self.switch_in_menu(1)
        self.go_on(1.5)
        self.assertEqual(self.messages(), (1, "HW Waveform: comes in a few seconds"))
        self.go_on(12)
        self.assertTrue(self.is_shown(), self.log())
        self.assertEqual(self.messages()[0], 1)

    def test_memory_that_changed_since_the_check(self):
        self.camera.run()
        self.go_on(10)
        self.set(memory_changes=1)
        self.switch_in_menu(1)
        self.go_on(5)
        self.assertEqual((self.get("rom_changes"), self.is_shown()), (0, 0))
        self.assertIn("The camera uses the memory", self.messages()[1])


class Messages(Camera):
    """Why nothing comes, once and never over a clip."""

    def expect_message(self, words):
        self.camera.run()
        self.go_on(10)
        self.switch_in_menu(1)
        self.go_on(30)
        self.assertEqual(self.messages()[0], 1, self.messages())
        self.assertIn(words, self.messages()[1])

    def test_raw_video(self):
        self.set(raw_on=1)
        self.expect_message("RAW video is on")

    def test_hdmi(self):
        self.camera.set_word(number("OUTPUT"), 2)
        self.expect_message("HDMI")

    def test_another_size(self):
        self.camera.choose_size(4096, 2160)
        self.expect_message("not Full HD")

    def test_no_room_for_patches(self):
        self.set(num_patches=62)
        self.expect_message("fewer than 3 patches are free")

    def test_after_it_gave_up(self):
        self.switch_on(90, unit_stays_shut=1)
        self.assertEqual(self.messages(), (2, "HW Waveform: the unit is not open"))

    def test_none_in_photo_mode_or_in_a_menu(self):
        self.switch_on(20, movie=0)
        self.set(movie=1, menu=1)
        self.go_on(20)
        self.assertEqual(self.messages()[0], 0)

    def test_none_during_a_clip(self):
        self.switch_on(20, recording=1)
        self.assertEqual(self.messages()[0], 0)

    def test_it_goes_when_a_clip_starts(self):
        self.switch_on(1.5)
        self.assertEqual(self.messages()[0], 1)
        self.set(recording=1)
        self.go_on(2)                       # fake_camera.c finds a message that stays


class RowOn(Camera):
    def test_another_display_is_named_in_the_log(self):
        self.switch_on(20)
        self.camera.switch_display(1)
        self.go_on(5)
        self.camera.switch_display(0)
        log = self.go_on(5)
        self.assertRegex(log, r"s: the unit is set up for the viewfinder\n(.*\n)*\d+ s: the waveform is in the viewfinder\n(.*\n)*"
                              r"\d+ s: the unit is set up for the rear screen\n(.*\n)*\d+ s: the waveform is on the rear screen\n")
        self.assertNotIn("no map was seen", log)

    def test_it_comes_by_itself_and_stays(self):
        self.switch_on(15)
        self.assertTrue(self.is_shown(), self.log())
        self.go_on(600)
        self.assertTrue(self.is_shown())
        self.assertEqual(self.get("openings"), 1)
        self.assertEqual(self.log().count("GOOD\n"), 1, self.log())

    def test_it_comes_back_after_a_menu_without_another_stop(self):
        self.switch_on()
        self.camera.open_menu()
        self.go_on(5)
        self.assertFalse(self.is_shown())
        self.camera.close_menu()
        self.go_on(3)
        self.assertTrue(self.is_shown(), self.log())
        self.assertEqual(self.log().count("the live view stops"), 1)
        self.assertIn("s: a menu or playback is open\n", self.log())

    def test_it_comes_back_after_photo_mode(self):
        self.switch_on()
        self.camera.turn_dial(0)
        self.go_on(30)
        self.assertFalse(self.is_shown())
        self.assertIn("s: not in movie mode\n", self.log())
        self.camera.turn_dial(1)
        self.go_on(10)
        self.assertTrue(self.is_shown(), self.log())

    def test_it_stays_in_a_normal_clip_and_the_card_gets_nothing_meanwhile(self):
        self.switch_on()
        before = self.log()
        self.set(recording=1)
        self.assertEqual(self.go_on(90), before)
        self.assertTrue(self.is_shown())
        self.set(recording=0)
        self.assertIn("maps for", self.go_on(1)[len(before):])

    def test_another_size_is_not_shown_and_the_unit_stays_closed(self):
        self.switch_on()
        self.change_in_menu(lambda: self.camera.choose_size(4096, 2160))
        self.go_on(20)
        self.assertEqual((self.get("openings"), self.is_shown()), (1, 0))
        self.assertIn("s: not Full HD\n", self.log())
        self.change_in_menu(lambda: self.camera.choose_size(WIDTH, 1080))
        self.go_on(5)
        self.assertTrue(self.is_shown(), self.log())

    def test_raw_video_goes_first_and_the_waveform_comes_back_after_it(self):
        self.switch_on()
        self.change_in_menu(lambda: self.set(raw_on=1))
        self.go_on(20)
        self.assertEqual((self.get("openings"), self.is_shown()), (1, 0))
        self.change_in_menu(lambda: self.set(raw_on=0))
        self.go_on(5)
        self.assertTrue(self.is_shown(), self.log())

    def test_a_late_second_core_is_asked_again(self):
        self.assertIn("GOOD\n", self.switch_on(patch_answers=2, patch_answer=2))

    def test_the_diagram_is_twice_as_large_and_clear_of_canons_histogram(self):
        box = (ctypes.c_uint32 * 4)()
        self.camera.diagram_box(box)
        self.assertEqual((box[2] - box[0], box[3] - box[1]), (512, 256))
        self.assertLess(box[0] + box[2], self.camera.rear_size(0), "not on the left side")
        # Canon's large histogram: from 364 to 624 of 720 parts of the width, from 4 to 180 of 480 parts of the height
        self.assertGreater(box[1], self.camera.rear_size(1) * 180 / 480)
        self.assertLess(box[3], self.camera.rear_size(1))


class Log(Camera):
    MEMORY = (r"^  memory, ([^:]+): free (\d+) \(least (\d+)\), largest piece (\d+) \(least (\d+)\), malloc \d+, pages (\d of \d), "
              r"boot pages (\d of \d), free tables (\d), patches (\d+)$")

    def memory(self):
        return re.findall(self.MEMORY, self.log(), re.M)

    def test_memory_at_each_step_of_the_first_opening(self):
        self.switch_on()
        self.assertEqual([line[:1] + line[5:] for line in self.memory()], [
            ("module starts, the row is off", "0 of 8", "1 of 1", "8", "9"), ("before the reservation", "0 of 8", "1 of 1", "8", "9"),
            ("after the reservation", "0 of 8", "1 of 1", "8", "9"), ("patches in", "2 of 8", "1 of 1", "6", "12"),
            ("unit open", "2 of 8", "1 of 1", "6", "12")])

    def test_new_pages_are_taken_when_too_few_are_there(self):
        """One page is there and two are needed: 64 KB and 64 KB for its place. One table: 1 KB and 1 KB for its place."""
        self.switch_on(pages_there=1)
        free = {line[0]: int(line[1]) for line in self.memory()}
        self.assertEqual(free["before the reservation"] - free["after the reservation"], 0x20000 + 0x800)
        self.assertEqual(free["module starts, the row is off"] - free["unit open"], 0x20000 + 0x800 + 3000)

    def test_a_short_dip_between_two_lines_is_in_the_next_one(self):
        self.switch_on()
        free = self.get("free_memory")
        self.set(free_memory=free - 1000000)
        self.go_on(1.5)
        self.set(free_memory=free)
        self.go_on(25)
        name, now, least, piece, least_piece = self.memory()[-1][:5]
        self.assertEqual((name, int(now) - int(least), int(piece) - int(least_piece)), ("waveform on", 1000000, 500000))

    def test_one_line_a_minute_and_the_memory_every_five(self):
        log = self.switch_on(602, stack_used=1200)
        lines = re.findall(r"s: (\d+) maps for (\d+) live pictures, gap (\d+) to (\d+) us, drawing (\d+) us, longest (\d+), interrupts off at most "
                           r"300 \(page\) and 40 us \(patches\), stack never used 2896 of 4096\n", log)
        self.assertEqual(len(lines), 10, log)
        self.assertEqual(log.count("memory, waveform on"), 2)
        for maps, pictures, least, most, average, longest in (map(int, line) for line in lines[1:]):
            self.assertTrue(abs(maps - pictures) <= 3 and 1480 < maps < 1520 and 39900 < least <= most < 40100, lines)
            self.assertTrue(0 < average <= longest, lines)

    def test_a_menu_while_it_waits_is_named(self):
        log = self.switch_on(80, menu=1)
        self.assertEqual(log.count("a menu or playback is open"), 1)
        self.set(menu=0)
        self.assertRegex(self.go_on(15), r"8[12] s: nothing is in the way\n")
        self.assertTrue(self.is_shown(), self.log())

    def test_a_user_in_a_hurry_does_not_fill_it(self):
        self.switch_on(1)
        for i in range(400):
            self.set(menu=i % 2)
            self.go_on(0.1)
        self.assertLess(self.log().count("\n"), 30)


class OnlyWatching(Camera):
    """With RAW video or open gate the unit stays closed, and the log gets the free memory and whether the memory of the maps is left alone."""

    def test_raw_video(self):
        log = self.switch_on(130, raw_on=1)
        self.assertEqual((self.get("rom_changes"), self.get("openings")), (0, 0))
        self.assertEqual(log.count("memory, RAW on: free"), 3, log)
        self.assertEqual(log.count("memory of the maps: untouched\n"), 2, log)

    def test_open_gate(self):
        self.assertIn("memory, open gate on: free", self.switch_on(5, open_gate_on=1))
        self.assertEqual(self.get("rom_changes"), 0)

    def test_nothing_is_read_or_written_during_a_clip_but_right_after_it(self):
        before = self.switch_on(10, raw_on=1)
        self.set(recording=1)
        self.assertEqual(self.go_on(90), before)
        self.set(recording=0)
        self.assertIn("memory of the maps: untouched after a clip\n", self.go_on(1)[len(before):])

    def test_somebody_writes_there_during_a_clip(self):
        self.switch_on(10, raw_on=1, recording=0)
        self.set(recording=1, memory_changes=1)
        self.go_on(20)
        self.set(recording=0, memory_changes=0)
        self.assertIn("memory of the maps: 1 blocks changed, the first at 600e0000\n", self.go_on(1))

    def test_our_own_maps_are_not_taken_for_a_change(self):
        self.switch_on()
        self.change_in_menu(lambda: self.set(raw_on=1))
        log = self.go_on(70)
        self.assertIn("memory of the maps: untouched\n", log)
        self.assertNotIn("changed, the first", log)

    def test_new_sums_after_the_waveform_was_there_in_between(self):
        self.switch_on(5, raw_on=1)
        for raw in (0, 1):
            self.change_in_menu(lambda: self.set(raw_on=raw))
            self.go_on(70)
        self.assertEqual(self.get("openings"), 1)
        self.assertNotIn("changed, the first", self.log())

    def test_a_dip_in_a_clip_is_in_the_line_after_it(self):
        self.switch_on(10, raw_on=1)
        free = self.get("free_memory")
        self.set(recording=1, free_memory=free - 1000000)
        self.go_on(90)
        self.set(recording=0, free_memory=free)
        self.assertRegex(self.go_on(1), rf"memory, RAW on: free {free} \(least {free - 1000000}\)")

    def test_hdmi_is_not_watched(self):
        self.camera.set_word(number("OUTPUT"), 2)
        log = self.switch_on(130, raw_on=1)
        self.assertNotIn("memory of the maps", log)
        self.assertNotIn("RAW on: free", log)


class Refusals(Camera):
    """Each condition that is not met is named, and nothing is changed."""

    def expect_refusal(self, words, **settings):
        log = self.switch_on(60, **settings)
        self.assertIn(words, log)
        self.assertEqual((self.get("rom_changes"), self.get("openings"), self.get("calls_made"), self.is_shown()), (0,) * 4)

    def test_photo_mode(self):
        self.expect_refusal("not in movie mode", movie=0)

    def test_hdmi(self):
        self.camera.set_word(number("OUTPUT"), 2)
        self.expect_refusal("HDMI")

    def test_4k(self):
        self.camera.choose_size(4096, 2160)
        self.expect_refusal("not Full HD")

    def test_50p(self):
        self.expect_refusal("not 24p, 25p or 30p", video_mode_fps=50)

    def test_raw_video(self):
        self.expect_refusal("RAW video is on", raw_on=1)

    def test_open_gate(self):
        self.expect_refusal("open gate is on", open_gate_on=1)

    def test_module_cine(self):
        self.expect_refusal("switch it off first", cine_on=1)

    def test_little_memory(self):
        self.expect_refusal("memory free", free_memory=2000 * 1024)

    def test_no_room_for_patches(self):
        self.expect_refusal("NOT CHECKED (fewer than 3 patches are free", num_patches=62)

    def test_another_program(self):
        self.program[HOOK - ROM + 20] ^= 1
        self.expect_refusal("NOT CHECKED (")
        self.assertIn("the first difference", self.log())

    def test_memory_that_canon_uses(self):
        self.expect_refusal("changed, the first at 600e0000", memory_changes=1)

    def test_live_view_that_does_not_stop(self):
        self.expect_refusal("NOT CHECKED (the live view was not stopped)", no_stops=1)

    def test_refused_patches(self):
        self.expect_refusal("NOT CHECKED (", patch_answers=1, patch_answer=16)

    def test_second_core_that_never_comes(self):
        self.expect_refusal("NOT CHECKED (the live view was not stopped)", patch_answers=999, patch_answer=2)

    def test_a_card_that_takes_no_log(self):
        self.switch_on(no_card=1)
        self.assertEqual(self.get("rom_changes"), 0)


class Failures(Camera):
    """Three openings in a row that fail: it gives up, says why, and the live view stays alone. The patches go out in the next menu."""

    def expect_bad(self, words, **settings):
        log = self.switch_on(90, **settings)
        self.assertRegex(log, r"BAD \([^)]*" + words)
        self.assertLessEqual(log.split("BAD")[0].count("the live view stops"), 3)
        self.assertFalse(self.is_shown(), log)
        openings = self.get("openings")
        log = self.go_on(60)
        self.assertEqual((self.go_on(60), self.get("openings")), (log, openings))
        self.change_in_menu(lambda: None)
        self.go_on(5)
        self.assertEqual((self.get("patches_in"), self.get("openings")), (0, openings), self.log())

    def test_condition_of_the_unit(self):
        self.camera.set_word(number("PICTURE_WAITS"), 7)
        self.expect_bad("busy")
        self.assertIn("condition 11, value 7", self.log())
        self.assertEqual(self.get("calls_made"), 0)

    def test_unit_that_stays_shut(self):
        self.expect_bad("not open", unit_stays_shut=1)
        self.assertEqual(self.get("calls_made"), 0)

    def test_unit_that_the_live_view_does_not_leave(self):
        self.expect_bad("did not come free", stays_busy=1)

    def test_unit_that_never_delivers_a_map(self):
        self.expect_bad("counts nothing", unit_counts=0)

    def test_unit_that_does_not_close(self):
        self.switch_on(unit_stays_open=1)
        self.camera.open_menu()
        self.go_on(5)
        self.assertIn("gives up (the unit did not close", self.log())


class Judgement(Camera):
    """What the first ten seconds say about the maps."""

    def test_fewer_maps_than_pictures(self):
        self.assertIn("BAD (not one map for each", self.switch_on(half_maps=1))

    def test_map_that_is_not_plausible(self):
        self.assertIn("BAD (the maps are not plausible", self.switch_on(map_is_flat=1))

    def test_writing_beside_the_maps(self):
        self.assertIn("BAD (memory beside the maps", self.switch_on(writes_beside=1))


if __name__ == "__main__":
    unittest.main()
