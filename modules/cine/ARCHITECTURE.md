# How the module Cine is built

For whoever wants to read or change the code. What the tools do for a photographer stands in [CINE.md](../../docs/r6/CINE.md), the short help in the camera is [README.rst](README.rst).

The main idea: the camera's own chip can count a waveform or a vectorscope of every picture. Canon's program for movies does not use this unit. The module switches it on together with the live view and puts its result on the screen. Everything else (menu, quick row, false color, markers, tests) is built around that.

| Chapter | What you find there |
| --- | --- |
| [Folders](#folders) | Where to begin to read, and what the file names say |
| [The layers](#the-layers) | Which file calls which |
| [The way of one picture](#the-way-of-one-picture) | From the chip to the display |
| [Program flow](#program-flow) | Switching on, each new diagram, the states |
| [Tasks and cores](#tasks-and-cores) | Who runs what |
| [Together with Magic Lantern's own diagrams](#together-with-magic-lanterns-own-diagrams) | Who draws what, and when the older ones rest |
| [Changes in Canon's program](#changes-in-canons-program) | What, when, and how it is checked |
| [One store for all settings](#one-store-for-all-settings) | Menu, quick row and panel |
| [Another camera](#another-camera) | What to write and what to test |
| [Build flags](#build-flags) | A smaller module |
| [Unit tests and self-test](#unit-tests-and-self-test) | The difference, and how to start them |

## Folders

In `modules/cine` are two folders: the sources in `src` and their unit tests in `tests`, both with the same folders below them. The test of `src/diagrams/cine_waveform_plan.c` is in `tests/diagrams`. In the chapters below, a path like `menu/cine_page.c` begins in `src`.

| Folder | What is in it | Begin to read here |
| --- | --- | --- |
| `src` | the start, the buttons, the changes in Canon's program, the log, and all that depends on the camera | `cine.c`, then `cine_r6_190.h` (addresses and sizes of the EOS R6) |
| `src/diagrams` | waveform, vectorscope, histogram, CIE diagram, also in playback | `cine_waveform.h` says what each file does, `cine_waveform_driver.c` runs the unit |
| `src/overlays` | false color and markers | `cine_false_color.c`, `cine_markers.h` |
| `src/menu` | the page Cine, the Canon-style menu, the panel in a clip, the settings | `cine_page.c`, then `cine_menu.c` |
| `src/quick_row` | the row of buttons over the live picture, its touches and keys | `cine_quick.h`, then `cine_quick_row.c` |
| `src/memory_check` | Memory Check: does Canon use the memory of the diagrams? | `cine_memory.c` |
| `src/selftest` | the self-tests in the camera, and what they share with Memory Check (`cine_testkit`) | `cine_selftest.h`, then `cine_selftest_run.c` |
| `tests` | the unit tests on a PC. `tests/magic_lantern` has those for Magic Lantern's own files | [tests/README.md](tests/README.md) |

The end of a file name says what the file touches:

- `_driver.c` decides what a unit of the chip does and when, or changes Canon's program.
- `_canon_api.c`: Canon's functions that we call, with their addresses from the camera's file. No code of Canon is in it, but for the four instructions that each of the two hooks of the menu takes the place of and runs itself.
- All others decide, calculate or draw. Three of them also write a word of Canon's memory, through a small table of functions: `overlays/cine_markers.c` (two shades of gray, and the request to draw the frames again), `menu/cine_dialog_table.c` (the address of the table of dialogs) and `menu/cine_menu.c` (the color of Canon's menu while our page is open).

No register of the chip is written by this module. A `_driver.c` file decides what a unit does and when, and calls Canon's own functions, which write the registers. The only register that it reads itself is the microsecond timer (`CINE_MICROSECONDS`). Besides, `cine_core.c` asks the processor on which core it runs.

## The layers

```
what the user wants      menu/, quick_row/              page Cine, Canon-style menu, panel, quick row
        |
decide and calculate     cine_waveform_task.c,          what is needed now, one step at each tick;
        |                cine_waveform_plan.c           the numbers for the unit
        |
run the unit             ..._driver.c                   order, core, checks before each call, interrupt
        |
functions of Canon       ..._canon_api.c                the list of those that we call, with this camera's addresses
------------------------------------------------------------------------------------------ Canon's program
Canon's functions        in the camera                  they write the registers of the chip
```

The other files of `diagrams` and `overlays` belong to the second layer. Calls go down, not always to the next layer: menu and quick row need no unit of the chip, so they go straight to `_canon_api.c`. What goes another way:

- **Our task** is the clock of the module: `waveform_task()` in `cine_waveform_task.c` calls the page, the Canon-style menu and the quick row at each tick, and the page answers with what is wanted.
- **Our hooks:** Canon's program calls them, when it opens a live view, switches the colors of a picture, draws its frames, or asks for the text and the page of our entry in its menu. It also sends us the events of our dialogs and pages.
- **The interrupt** at the end of a map: Canon's handler calls `count_map()`.
- **Files that calculate or draw** work for the drivers too: the plan, the scale, the trace, the check sums, and `cine_waveform.c`, which knows where the picture is. `cine_level_ranges_driver.c` reads in `cine_false_color.c` what is to be painted, and notes there what is.
- **One driver calls Canon itself:** `cine_picture_lines_driver.c` has its four functions of Canon (channel, map, copy, unmap) in its own file. Nothing else needs them.
- **Four things in `_canon_api.c` lead up:** to the check sums, before Canon's program counts as known; to `cine_picture_lines_driver.c`, for the lines of a picture in playback; to `cine_waveform_task.c`, whether the hooks of the menu are in; and to `cine.c`, which gives a button back to Canon.

The log, Memory Check and the self-tests look into all layers.

## The way of one picture

1. **Open.** Canon opens the unit together with the live view, when `cine_opening_decide()` says yes: a diagram is wanted, and size, power, cable and mode are right.
2. **Set up.** `cine_plan_make()` turns the user's choice into the numbers for the unit: area, levels, colors, place on the screen.
3. **Count.** The unit counts each picture by itself and writes a map into memory. The picture is not copied, and no EDMAC channel is used.
4. **Draw.** The trace (Attack, Persistence) and the scale go into the finished map.
5. **Show.** The map comes on a free layer of the display, on the screen or in the viewfinder, at the place the user has chosen.
6. **Make room.** With Smart Hide, Canon's own histogram goes away where the diagram would cover it.

What takes another way:

- **Histogram and CIE diagram** are drawn by the processor, into the same maps, while the unit is free.
- **Playback** has no live view. One picture is read line by line and counted by the processor, about half a second for each picture.
- **False color** reads no picture. The display has a unit that can paint eight ranges of brightness. Six are ours, two belong to Canon's zebra.
- **Markers** are more objects in the list from which Canon draws its own frames.

## Program flow

### Switching a diagram on

```
Page Cine                   Our task                          Driver                          Canon's program
  |                         |                                 |                               |
  | a setting is changed    |                                 |                               |
  |<-- cine_page_tick() ----|                                 |                               |
  |-- cine_waveform_want() >|                                 |                               |
  |                         |                                 |                               |
  |                         | the unit is not open yet:       |                               |
  |                         |-- lv_stop_request(), when no menu holds the live view off ----->| live view off
  |                         | only the first time:            |                               |
  |                         |-- cine_hooks_waveform_apply() ->|                               |
  |                         |                                 |-- the lists and the hook ---->| changed in RAM
  |                         |                                 |                               | live view opens again
  |                         |                                 |<-- cine_opening_decide()? ----| our hook, on core 1
  |                         |                                 |-- yes ----------------------->| opens the unit with it
  |                         |                                 |                               |
  |                         | at each tick:                   |                               |
  |                         |-- cine_waveform_tick() -------->| SETTLING                      |
  |                         |                                 |-- do not wait for the unit -->| live view lets go of it
  |                         |                                 | LEAVING                       |
  |                         |                                 |-- count_map() --------------->| for the interrupt
  |                         |                                 | READY                         |
  |                         |                                 |-- area, levels, colors ------>| on core 1
  |                         |                                 |-- address of the first map -->| the unit counts
  |                         |                                 | COUNTING                      |
```

If the answer is no, the live view starts as always, and the page says why (`cine_waveform_status()`).

### Each new diagram

```
Our task                          Driver                          Canon's program           Chip
  |                               |                               |                         |
  |                               |                               |                         | counts a picture
  |                               |                               |<-- end of the map ------|
  |                               |<-- count_map(): one more -----|                         |
  |-- cine_waveform_tick() ------>|                               |                         |
  |                               |-- address of the next map --->|------------------------>| the picture at work still
  |                               |                               |                         | goes into the old map
  |                               |                               |                         |
  | one end of a map later:       |                               |                         |
  |-- cine_waveform_tick() ------>|                               |                         |
  |                               | draws trace and scale         |                         |
  |                               | into the old map              |                         |
  |                               |-- cine_layer_show() --------->|------------------------>| the display shows it
```

The interrupt only counts, all work is done in our task. There are four maps: one is being written, one is finished and gets its scale, and two can stand on the displays. The driver never gives the unit a map that a display may still show.

### The states of the driver

```
CLOSED -> SETTLING -> LEAVING -> READY -> COUNTING
                                   ^          |
                                   +-STOPPING-+    diagram off, or another choice, size or display

READY -> SETTLING                                  Canon uses the unit again
any but CLOSED -> LOST -> SETTLING                 a fault: tried again after 2, then 5, then every 10 seconds
any -> CLOSED                                      Canon has closed the unit, or opened it anew
```

SETTLING: Canon's own first setting passes. LEAVING: the live view no longer waits for the unit. READY: the unit is open and counts nothing. LOST: a pause after a fault.

`cine_waveform_tick()` makes one step at each tick and never waits. A state that takes too long is a fault.

## Tasks and cores

| Who | Core | What it does for us |
| --- | --- | --- |
| our task (`waveform_task`) | 0 | everything that has time: page, quick row, settings, drawing, log. Every 20 ms when something is wanted, otherwise every 200 ms |
| the same task, for one call at a time | 1 | each call to the waveform unit, because Canon opens and closes the unit there |
| Canon's task that opens the live view | 1 | asks `cine_opening_decide()` |
| Canon's interrupt for a finished map | - | `count_map()`: adds one |
| Canon's task for menus (CtrlSrv) | 0 | the pages of the Canon-style menu, the dialogs, hiding Canon's histogram |
| Canon's task for frames (DrawFrame) | - | takes our list of markers |
| Canon's task for the display | - | asks for our colors with each picture |
| Canon's task that hands out buttons | - | `cine.c` hears each button and touch first |
| the task of the tests (`cine_check`) | - | Memory Check and the self-tests, when one was started |

"-": the code does not depend on it.

## Together with Magic Lantern's own diagrams

Magic Lantern has a waveform, a vectorscope, a histogram and a false color of its own, made by the processor. While the module is loaded, it decides when they rest. So never two of a kind are over the live picture, and the pages Overlay and Cine never say different things.

| Tool of Magic Lantern | Movie mode | Photo mode |
| --- | --- | --- |
| waveform, vectorscope | rest, also in playback: the page Cine has its own | drawn when the page Cine asks for them, because the chip's unit has no power there |
| histogram | rests over the live view | as set in Magic Lantern's menu |
| false color | rests over the live view | as set in Magic Lantern's menu, but rests when the page Cine paints photos too |

- **The switch** is `struct overlay_takeover` in `src/zebra.h`: a number for each of the four tools, one for the size of the waveform and one for the gain of the vectorscope. -1 means that the user's setting counts. Anything else counts in its place.
- **Who sets it:** only `cine_page_tick()` in `menu/cine_page.c`, at each tick. All six are -1 until its first tick, and stay so without the module: then Magic Lantern works as before.
- **Who asks it:** `src/zebra.c` and `src/vectorscope.c`, through `TAKEN_OVER()`. For histogram and false color it is `TAKEN_OVER_IN_LV()`: in playback the user's setting counts.
- **The rows on the page Overlay** (`hide_old_rows()`): Waveform and Vectorscope are always hidden, because the page Cine has them for both modes. Histogram is hidden in movie mode. False color is hidden in movie mode, and while the page Cine paints photos too.
- **The user's settings stay as they are.** Switched off on the page Modules, the module is no longer loaded from the next start of the camera on. Then the rows are back, with their old values.

## Changes in Canon's program

All changes are in RAM. Nothing is stored in the camera, and after switching it off they are gone. Each change is made only when a setting asks for it. Three settings are on from the first start: Canon-Style Menu asks for the changes of the menu. Quick Bar and its button ask for those of diagrams, false color and markers, so that a tool can be switched on in a clip. These come when a menu is open in movie mode, and only after Memory Check has found the memory of the diagrams free.

| For | What is changed | When |
| --- | --- | --- |
| diagrams | a hook where the live view is prepared, and the address of the lists that say which unit may write into which memory. Our copy of the lists adds the waveform unit | with the first diagram, or with Quick Bar or its button |
| false color, markers | one hook each | with the first of these tools, or together with those for the diagrams |
| Canon-style menu | two hooks: the text of the entry Battery info., and what it opens | with the first menu that is opened, by Canon's own task |
| our own dialogs (pages of the Canon-style menu, quick row, panel) | the address of Canon's table of dialogs. Our copy of the table has more entries | before the first of them opens |

- **Is it the right program?** Check sums over the parts of Canon's program that we use must fit first (`CINE_REGIONS`, and one list each for playback and menu). If not, nothing is changed and the menu says why.
- **Never under a running live view.** The changes for diagrams and overlays are made while a menu holds the live view off, or in a short stop of it. Each change is made whole or not at all: the two for the diagrams belong together, every other one stands alone.
- **Off means Canon's way.** The hooks stay until the camera is switched off. With the tool off, they answer what Canon would have done.

`cine_hooks_driver.c` puts all hooks in. What the two hooks of the menu do is in `menu/cine_menu_canon_api.c`. The table of dialogs is the work of `menu/cine_dialog_table.c`.

## One store for all settings

There is one value for each setting, in `menu/cine_page.c`. Magic Lantern keeps them in `ML/SETTINGS/cine.cfg`.

- The **page Cine** (`cine_page_rows.c`) changes them directly.
- `cine_menu_settings.c` offers the same values as a list: which choices there are, which one is set, whether it can be used now. The **Canon-style menu**, the **quick row** and the **panel** all ask there.
- The rows of the Canon-style menu are in `cine_menu_rows.c`. The panel shows the same rows, so a new row appears in both.
- `cine_page_tick()` runs in our task. It reads the values and tells the tools what is wanted now. It saves them two seconds after the last change.

So no menu switches a tool on by itself. It changes a value, and the next tick does the rest.

## Another camera

1. **Write its file**, `cine_<camera>_<firmware>.h`, after the example of `cine_r6_190.h`: the addresses, the check sums, the picture sizes that the unit takes, and memory for the maps that belongs to nobody.
2. **Name it** in `cine_camera.h`, or for one build with `CFLAGS_CAMERA='-DCINE_CAMERA_FILE=\"cine_<camera>_<firmware>.h\"'`.
3. **Magic Lantern itself** has to have the functions in `cine_ml.h` for this camera.
4. **Run the unit tests.** They find the new file and run once more with its numbers. They cannot say whether an address is right.
5. **Memory Check** in the camera (page Cine). It only reads. The diagrams wait until it has seen no change.
6. **Self-test**, the short one first, then the long one.
7. Only when the unit has run there without a fault, the file may say `CINE_MEMORY_PROVEN`. Then the diagrams no longer wait for Memory Check.

A camera without the waveform unit is not supported yet. The page Cine already shows Magic Lantern's own waveform and vectorscope in photo mode; the same way could serve such a camera in movie mode.

## Build flags

Three parts can be left out for a smaller module. All three are in by default:

```
make -C modules/cine clean
make -C modules/cine CONFIG_CINE_MENU=n
```

| Flag | Without it |
| --- | --- |
| `CONFIG_CINE_SELFTEST=n` | neither of the two self-tests |
| `CONFIG_CINE_MENU=n` | no Canon-style menu, Battery info. stays Canon's. All settings are on the page Cine. The quick row has its button Menu only in a clip, for the panel |
| `CONFIG_CINE_MEMORY_CHECK=n` | no Memory Check, and the diagrams do not wait for it. Only for a camera whose file says `CINE_MEMORY_PROVEN`. For the EOS R6 the build ends with an error |

## Unit tests and self-test

| | Unit tests | Self-test |
| --- | --- | --- |
| Where | on a PC, without a camera | in the camera |
| What they prove | the code decides and calculates right, and calls Canon's functions in the right order | the camera really does it: the diagram is there, the clip is whole |
| What they cannot see | whether an address is right | rare cases that do not come up in the run |
| Start | `make -C modules/cine/tests` | page Debug: "Cine self-test" (about 2 minutes) or "Cine self-test, long" (about 23 minutes) |
| Result | on the screen of the PC | on the camera's screen, and in `ML/LOGS/CINETEST.TXT` or `CINELONG.TXT` |

[tests/README.md](tests/README.md) says which test is for which source file, and how to run only some of them.
