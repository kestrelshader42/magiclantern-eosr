# Unit tests of the module Cine

Unit tests of the module Cine (`modules/cine`), on a PC, without a camera: the diagrams, the false color, the markers, the page in Canon's menu, the quick row,
the settings during a clip, and the few lines in Magic Lantern's own files that belong to it. They need Linux (or WSL) with `gcc`, `g++`, `make`, and
GoogleTest with GoogleMock. On Ubuntu: `sudo apt install libgtest-dev libgmock-dev`, or `GTEST=folder` with the sources of GoogleTest.

The self-test is another thing: it runs in the camera (page Debug, "Cine self-test"), and its sources are in `modules/cine/src/selftest`.

| Chapter | What you find there |
| --- | --- |
| [Which test is for which source](#which-test-is-for-which-source) | Files to open for a change |
| [Where is what](#where-is-what) | Mocks, stand-ins, doors, scripts, GoogleTest |
| [What a test sees of the camera](#what-a-test-sees-of-the-camera) | Mocks or stand-ins, and what they cannot prove |
| [What only the finished module shows](#what-only-the-finished-module-shows) | Checks after a build |
| [How a test looks](#how-a-test-looks) | Rules and an example |
| [Add something](#add-something) | A test, a setting or a camera |
| [Coverage](#coverage) | How much code the tests must reach |
| [What runs for a change](#what-runs-for-a-change) | How the tests are selected |

| You want to | Command, from the top folder |
| --- | --- |
| run all tests | `make -C modules/cine/tests test` |
| run only what your change needs | `make -C modules/cine/tests delta BASE=origin/main` |
| see how much of the code they reach | `make -C modules/cine/tests coverage` (needs Python 3) |
| run some of them | `make -C modules/cine/tests test TESTS="test_cine_page test_cine_dialog"` |

## Which test is for which source

The sources are in `modules/cine/src`, with a folder for each subject. Here is a folder with the same name for its tests: the tests of `src/menu` are in `tests/menu`. The tests of
the sources at the top of `src` stand at the top here. The tests for Magic Lantern's own files (top folder `src`) are in `tests/magic_lantern`.

Many tests have more of the real sources inside than their own ones, their
first comment says which.

| Source | Test |
| --- | --- |
| `cine.c` | `test_cine.cc` |
| `cine_canon_api.c` | `test_cine_canon_api.cc` |
| `cine_crc.c` | `test_cine_crc.cc` |
| `cine_hooks_driver.c` | `test_cine_hooks_driver.cc` |
| `cine_log.c` | `test_cine_log.cc` |
| `cine_pointer.h` | `test_cine_pointer.cc` |
| `diagrams/cine_canon_histogram.c` | `diagrams/test_cine_canon_histogram.cc` |
| `diagrams/cine_cie.c` | `diagrams/test_cine_cie.cc` |
| `diagrams/cine_drawn.c` | `diagrams/test_cine_drawn.cc` |
| `diagrams/cine_picture_lines_driver.c` | `diagrams/test_cine_picture_lines_driver.cc` |
| `diagrams/cine_playback.c` | `diagrams/test_cine_playback.cc` |
| `diagrams/cine_scale.c` | `diagrams/test_cine_scale.cc` |
| `diagrams/cine_trace.c` | `diagrams/test_cine_trace.cc` |
| `diagrams/cine_waveform.c` | `diagrams/test_cine_waveform.cc` |
| `diagrams/cine_waveform_driver.c` | `diagrams/test_cine_waveform_driver.cc` |
| `diagrams/cine_waveform_layer_driver.c` | `diagrams/test_cine_waveform_layer_driver.cc` |
| `diagrams/cine_waveform_open_driver.c` | `diagrams/test_cine_waveform_open_driver.cc` |
| `diagrams/cine_waveform_plan.c` | `diagrams/test_cine_waveform_plan.cc`, `diagrams/test_cine_waveform_plan_place.cc` |
| `diagrams/cine_waveform_program.c` | `diagrams/test_cine_waveform_program.cc` |
| `diagrams/cine_waveform_task.c` | `diagrams/test_cine_waveform_task.cc` |
| `overlays/cine_false_color.c` | `overlays/test_cine_false_color.cc` |
| `overlays/cine_level_ranges_driver.c` | `overlays/test_cine_level_ranges_driver.cc` |
| `overlays/cine_markers.c` | `overlays/test_cine_markers.cc` |
| `overlays/cine_markers_plan.c` | `overlays/test_cine_markers_plan.cc` |
| `menu/cine_dialog.c`, `menu/cine_dialog_items.c`, `menu/cine_dialog_table.c` | `menu/test_cine_dialog.cc`, `menu/test_cine_dialog_items.cc`, `menu/test_cine_dialog_table.cc` |
| `menu/cine_dialog_canon_api.c` | `menu/test_cine_dialog_canon_api.cc` |
| `menu/cine_menu.c`, `menu/cine_menu_form.c`, `menu/cine_menu_number.c`, `menu/cine_menu_number_form.c` | `menu/test_cine_menu.cc`, `menu/test_cine_menu_values.cc`, `menu/test_cine_menu_form.cc`, `menu/test_cine_menu_number.cc`, `menu/test_cine_menu_number_form.cc` |
| `menu/cine_menu_canon_api.c` | `menu/test_cine_menu_canon_api.cc` |
| `menu/cine_menu_digits.c` | `menu/test_cine_menu_digits.cc` |
| `menu/cine_menu_rows.c` | `menu/test_cine_menu_rows.cc` |
| `menu/cine_menu_settings.c` | `menu/test_cine_menu_settings.cc` |
| `menu/cine_page.c`, `menu/cine_page_rows.c` | `menu/test_cine_page.cc`, `menu/test_cine_page_button.cc`, `menu/test_cine_page_config.cc`, `menu/test_cine_page_false_color.cc`, `menu/test_cine_page_markers.cc`, `menu/test_cine_page_no_diagram.cc`, `menu/test_cine_page_rows.cc` |
| `menu/cine_panel.c`, `menu/cine_panel_go.c`, `menu/cine_panel_lines.c` | `menu/test_cine_panel.cc`, `menu/test_cine_panel_go.cc`, `menu/test_cine_panel_lines.cc`, `menu/test_cine_panel_in_clip.cc` |
| `quick_row/cine_quick_drag.c` | `quick_row/test_cine_quick_drag.cc` |
| `quick_row/cine_quick_hint.c` | `quick_row/test_cine_quick_hint.cc` |
| `quick_row/cine_quick_hold.c` | `quick_row/test_cine_quick_hold.cc` |
| `quick_row/cine_quick_items.c` | `quick_row/test_cine_quick_items.cc` |
| `quick_row/cine_quick_keys.c` | `quick_row/test_cine_quick_keys.cc` |
| `quick_row/cine_quick_line.c` | `quick_row/test_cine_quick_line.cc` |
| `quick_row/cine_quick_menu.c` | `quick_row/test_cine_quick_menu.cc` |
| `quick_row/cine_quick_row.c` | `quick_row/test_cine_quick_row.cc`, `quick_row/test_cine_quick_row_finder.cc`, `quick_row/test_cine_quick_row_button.cc` |
| `quick_row/cine_quick_tap.c` | `quick_row/test_cine_quick_tap.cc` |
| `quick_row/cine_quick_touch.c` | `quick_row/test_cine_quick_touch.cc` |
| `memory_check/cine_memory.c` | `memory_check/test_cine_memory.cc`, `memory_check/test_cine_memory_proven.cc` |
| `memory_check/cine_memory_check.c` | `memory_check/test_cine_memory_check.cc` |
| `selftest/cine_selftest.c` | `selftest/test_cine_selftest.cc` |
| `selftest/cine_selftest_clip.c` | `selftest/test_cine_selftest_clip.cc` |
| `selftest/cine_selftest_long.c` | `selftest/test_cine_selftest_long.cc` |
| `selftest/cine_selftest_run.c` | `selftest/test_cine_selftest_run.cc` |
| `selftest/cine_testkit.c` | `selftest/test_cine_testkit.cc` |
| `selftest/cine_testkit_buttons.c` | `selftest/test_cine_testkit_buttons.cc` |
| `selftest/cine_testkit_card.c` | `selftest/test_cine_testkit_card.cc` |
| `selftest/cine_testkit_log.c` | `selftest/test_cine_testkit_log.cc` |
| Magic Lantern's `src/bmp.c` | `magic_lantern/test_ml_bmp.cc` |
| Magic Lantern's `src/ico.c` | `magic_lantern/test_ml_ico.cc` |
| Magic Lantern's `src/menu.c` | `magic_lantern/test_ml_menu.cc` |
| Magic Lantern's `src/patch_mmu.c`, `src/patch.c`, `src/dryos_rpc.c` | `magic_lantern/test_ml_patch_mmu.cc` |
| Magic Lantern's `src/vectorscope.c` | `magic_lantern/test_ml_vectorscope.cc` |
| Magic Lantern's `src/zebra.c` | `magic_lantern/test_ml_zebra.cc` |
| `cine_core.c` | in no test on a PC: `scripts/compiled.py` looks at it, see [below](#what-only-the-finished-module-shows) |

`test_cine_left_out.cc` builds `menu/cine_page.c`, `menu/cine_page_rows.c`, `quick_row/cine_quick_items.c` and `menu/cine_panel_lines.c` without the parts that can be left out.

## Where is what

| Place | What it is |
| --- | --- |
| this folder, `diagrams/`, `overlays/`, `menu/`, `quick_row/`, `memory_check/`, `selftest/` | the tests, one or more for each source, in the folder that has its name in `src/` too |
| `magic_lantern/` | the tests of what the module has changed in Magic Lantern's own files |
| `helpers/mock_*.h` | GoogleMock classes: they check each call, see the next table |
| `helpers/fake_*` | small stand-ins that behave like the camera, Canon's menu or Magic Lantern, so that a test can look at the result |
| `helpers/door_*.c` | a source of the module as it is, with a way in for its test. A test needs that where the source keeps something to itself (`static`), or reads a fixed address of the camera |
| `helpers/pc.h`, `helpers/main.cc` | what a PC needs in front of Magic Lantern's headers, and the `main()` that runs each case in a process of its own |
| `scripts/` | which tests a change needs (`delta.py`), how much code they reach (`coverage.py`, targets in `coverage.txt`), and a look into the finished module (`compiled.py`) |
| GoogleTest and GoogleMock | not in this repository: the packages of the system, or `GTEST=folder` with their sources |

| Mock class | In | Stands for | Used by |
| --- | --- | --- | --- |
| `WaveformUnit` | `mock_waveform_unit.h` | the table `cine_canon`, through which the driver reaches the camera | `diagrams/test_cine_waveform_driver.cc`, `diagrams/test_cine_waveform_layer_driver.cc`, `diagrams/test_cine_drawn.cc`, `diagrams/test_cine_playback.cc` |
| `LevelUnit` | `mock_level_unit.h` | the unit of a display that paints ranges of brightness, for false color | `overlays/test_cine_level_ranges_driver.cc`, `overlays/test_cine_false_color.cc` |
| `CanonProgram` | `mock_canon_program.h` | Canon's functions behind that table, at their addresses | `test_cine_canon_api.cc`, `diagrams/test_cine_picture_lines_driver.cc` |
| `CanonMenu` | `mock_canon_menu.h` | Canon's functions for menu pages, dialogs and timers | `menu/test_cine_menu_canon_api.cc`, `menu/test_cine_dialog_canon_api.cc` |
| `CanonEvents` | `mock_canon_events.h` | where the quick row sends buttons and touches | `menu/test_cine_dialog_canon_api.cc` |

`mock_by_address.h` puts a mock at the address at which our code calls a function of Canon's.

## What a test sees of the camera

The files of the module are compiled as they are, for each camera with its addresses and sizes. What they reach on the camera is one of two things:

- **A stand-in** (`fake_*`) behaves like the camera: a screen, a clock, a card, a live view. The test looks at the result, for example what is on the screen.
  Most tests are like that. Where it is possible the real files work together, for example the page, the settings and Canon's menu.
- **A mock** (`mock_*`) checks the calls of Canon's functions: which one, with what, in which order, and what is **not** called after something was refused.
  The tests of the files `*_driver.c` and `*_canon_api.c` are like that.

Where a function can say no and our code asks for its answer, a test lets the stand-in say no, once or for ever. For example, Canon's timer answers with an odd
number when it has no room. Functions that give no answer (closing Magic Lantern's menu, starting a task) always work here.
A mock does not prove an address: whether a function of Canon's is really at the number in `modules/cine/src/cine_<camera>_<firmware>.h`, only the camera shows.

`test_ml_*.cc` look only at what the module has changed in Magic Lantern's own files.

## What only the finished module shows

The compiler for the camera sees other headers in a module than in Magic Lantern itself, and than on a PC. `get_cpu_id()` always says 0 there, so every diagram
was refused while all tests were good. After a build, `python3 modules/cine/tests/scripts/compiled.py` looks into `modules/cine/build/cine.mo` for this. It needs no
camera and no other program.

It also looks at the texts of the module. Canon's `vsnprintf` knows only `%d %x %X %o %s`, with one digit for the width. After anything else, such as `%.20s`, `%u`, or
`%%` in front of another number, each number stands one place too late in the log, and no test on a PC sees that.

## How a test looks

| Rule | In practice |
| --- | --- |
| One behavior in one test | set up, act, check, each once |
| The name says what must happen | `ShortVisitDoesNotCount` |
| Readable without scrolling | the values that matter stand in the test itself, the rest in the fixture |
| No logic in a test | several inputs become a named list (`TEST_P`) |
| A failure explains itself | `EXPECT_EQ(user.questions, 1)` shows the actual count. `EXPECT_TRUE(user.questions == 1)` hides it |
| Each test on its own | the fixture sets everything up anew, nothing is left from the test before |

These rules follow [Software Engineering at Google, chapter 12 on unit testing](https://abseil.io/resources/swe-book/html/ch12.html), the
[GoogleTest primer](https://google.github.io/googletest/primer.html) and its [FAQ](https://google.github.io/googletest/faq.html) (why a name has no underscore).

In `memory_check/test_cine_memory.cc` the same test runs for `WifiMenu`, `Playback` and `Clip`. The user leaves 200 ms too early
and ends the check twelve seconds after the prompt. For `Playback`, `expect_user_stop` checks that the answer is “No playback
was seen.”, the result is still unknown and the check never asked for a clip.

```cpp
TEST_P(MemoryCheckVisit, ShortVisitDoesNotCount)
{
    user.stays(GetParam().visit, GetParam().short_ms);
    user.ends_check_after_prompt(GetParam().visit, 12000);

    const char *why = check();

    expect_user_stop(why);
}
```

## Add something

- **A test** follows [How a test looks](#how-a-test-looks). A new file `test_*.cc` in the folder of its source is found by itself.
  Its first comment names the sources that belong to it, after `FROM:`.
- **A setting**: `menu/test_cine_page_config.cc` fails when it is missing in the list of what the module saves.
- **A camera or a firmware**: a new file `modules/cine/src/cine_<camera>_<firmware>.h` with `CINE_CAMERA` in it is found by itself. All tests run once more with its
  addresses and sizes. The camera's folder in `platform` has to be there too.

## Coverage

`coverage.txt` holds the targets: every function is called, 90 % of the lines and 80 % of the branches of each file, 95 % and 90 % for code on Canon's tasks.
It also names what a PC cannot reach, with the reason. With `BASE=origin/main` the changed lines are judged by themselves too.
In Magic Lantern's own files only changed lines that belong to the module count, the rest is not judged. `coverage.txt` says which ones those are.

## What runs for a change

`delta.py` asks the compiler which files each test is made of, headers too, and compares them with the changed files. It prints which tests run, which do
not, and why. A changed text, or a comment, needs no test. A changed address of one camera runs the tests for that camera. A changed test tool, or a file of
the module that is in no test, runs everything.

On GitHub `.github/workflows/cine-tests.yml` does the same. It starts by hand: page Actions, "Cine unit tests and build", "Run workflow". With a branch or commit in "base" it
does only what the change since then needs, without one everything. It also builds the camera's program and the module, unless the change is only in texts (but the
module's own `README.rst`, which becomes its help) or in folders that neither is made of (`NOT_BUILT` in `delta.py`). The file says how to let it run for each pull request by itself.
