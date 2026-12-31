# Page Cine: waveform, vectorscope, false color and markers

Back to [USAGE](USAGE.md) | [All guides for the EOS R6](README.md)

Waveform, RGB parade, vectorscope, histogram, CIE diagram, false color and markers over the live picture of the EOS R6, in the viewfinder too. The waveform and the vectorscope are measured by the camera's own chip, on every point of the live picture. The diagrams work in playback as well. All of this is visible on the rear screen and in the viewfinder only, never in the recording and never on HDMI.

The tools were tested on an EOS R5, not yet on an EOS R6. Two [Cine self-tests](#18-cine-self-test) check them on your camera by themselves, the short one in about two minutes.

| Chapter | What you find there |
| --- | --- |
| [1. Tools at a glance](#1-tools-at-a-glance) | Which tool answers which question |
| [2. Switching the tools on and off](#2-switching-the-tools-on-and-off) | The two menus, the two displays, the movie modes |
| [2.1 First settings](#21-first-settings) | From switching the module on to the first diagram |
| [2.2 The page Cine in Magic Lantern's menu](#22-the-page-cine-in-magic-lanterns-menu) | Every row of the page, and the memory check |
| [2.3 The Canon-style menu](#23-the-canon-style-menu) | Assistance Functions in place of Battery info., and how to switch it off |
| [2.4 Rear screen and viewfinder](#24-rear-screen-and-viewfinder) | What differs between the two displays |
| [2.5 Movie modes](#25-movie-modes) | Which diagram comes in which movie mode |
| [3. Waveform](#3-waveform) | Brightness across the frame |
| [3.1 What is measured](#31-what-is-measured) | Signal, points, resolution |
| [3.2 Scale and reference levels](#32-scale-and-reference-levels) | Gray card, one stop above it and clipping for each curve |
| [3.3 Reading exposure](#33-reading-exposure) | Under, metered and over |
| [3.4 Reading Canon Log](#34-reading-canon-log) | Gray card, black and headroom in Canon Log 3 |
| [3.5 Select Line](#35-select-line) | The waveform of one line of the picture |
| [3.6 Scale in nits for HDR](#36-scale-in-nits-for-hdr) | Brightness on an HDR screen in cd/m² |
| [3.7 Zebra and clipping in the waveform](#37-zebra-and-clipping-in-the-waveform) | Room that is left before the stripes and before the end of the signal |
| [4. RGB parade and YPbPr](#4-rgb-parade-and-ypbpr) | White balance and clipping in each channel |
| [5. Vectorscope](#5-vectorscope) | Hue, saturation, 75 % boxes, circle and skin tone line |
| [6. Histogram](#6-histogram) | Distribution of the levels, brightness or RGB |
| [7. CIE diagram](#7-cie-diagram) | Colors outside Rec. 709 and BT.2020 |
| [8. False color](#8-false-color) | The six colors, their levels and displays |
| [8.1 False color while taking photos](#81-false-color-while-taking-photos) | Exposure in the live view for photos |
| [9. Spot](#9-spot) | Metering one part of the picture |
| [10. Markers](#10-markers) | Lines, frames and masks for composition |
| [10.1 Lines for composition](#101-lines-for-composition) | Center, horizon, thirds |
| [10.2 Aspect ratios and masks](#102-aspect-ratios-and-masks) | What another format keeps of the frame |
| [10.3 Safe area](#103-safe-area) | Space for titles and logos |
| [10.4 Your own frames](#104-your-own-frames) | Several formats at once, any size and place |
| [11. Diagram settings](#11-diagram-settings) | How a diagram looks, and which setting acts on which diagram |
| [11.1 Size and position](#111-size-and-position) | Points and share of the picture on each display |
| [11.2 Opacity](#112-opacity) | How much of the picture stays visible |
| [11.3 Gain and Y Position of the waveform](#113-gain-and-y-position-of-the-waveform) | A smaller range, measured in finer steps |
| [11.4 Gain of the vectorscope](#114-gain-of-the-vectorscope) | A larger center, not measured in finer steps |
| [11.5 Attack and Persistence](#115-attack-and-persistence) | Small highlights, flicker and peaks |
| [11.6 Scale](#116-scale) | Lines and numbers on or off |
| [12. Diagrams in playback](#12-diagrams-in-playback) | Checking photos and clips on the set |
| [13. Working recipes](#13-working-recipes) | Step by step for typical tasks |
| [13.1 Exposing Canon Log and Canon Log 3](#131-exposing-canon-log-and-canon-log-3) | Gray card, highlights, offset |
| [13.2 Exposing HDR PQ](#132-exposing-hdr-pq) | Gray card and clipping |
| [13.3 Key to fill ratio](#133-key-to-fill-ratio) | Two spot readings |
| [13.4 White balance with parade and vectorscope](#134-white-balance-with-parade-and-vectorscope) | Neutral card in two diagrams |
| [13.5 Matching cameras](#135-matching-cameras) | Level first, then color |
| [13.6 Evenness of a green screen](#136-evenness-of-a-green-screen) | Fall-off across and from top to bottom |
| [13.7 Clipping in one channel](#137-clipping-in-one-channel) | Saturated light and clothes |
| [13.8 Framing for several formats at once](#138-framing-for-several-formats-at-once) | 16:9, 4:5 and 9:16 in one shot |
| [13.9 Saturated light for a delivery in Rec. 709](#139-saturated-light-for-a-delivery-in-rec-709) | Finding colors that a delivery cannot hold |
| [14. Menu pages](#14-menu-pages) | Every row, its name in both menus, its values and the start value |
| [14.1 Page Cine](#141-page-cine) | Displays, opacity, kind of diagram |
| [14.2 Waveform Settings](#142-waveform-settings) | Size, type, gain, line |
| [14.3 Vectorscope Settings](#143-vectorscope-settings) | Type, gain, scale |
| [14.4 Extended Settings](#144-extended-settings) | Lines, trace, Canon's histogram, reset |
| [14.5 Trace and Lines](#145-trace-and-lines) | A page that only the Canon-style menu has |
| [14.6 Button and Touch](#146-button-and-touch) | The button and what it does, tap on the diagram, hint, color of the menu |
| [14.7 False Color](#147-false-color) | Displays, photos, levels, key |
| [14.8 Markers](#148-markers) | Displays, center marker, lines |
| [14.9 Frames and Masks](#149-frames-and-masks) | Aspect ratio, mask, safe area |
| [14.10 User Markers](#1410-user-markers) | Size and place of your own frames |
| [14.11 Numbers](#1411-numbers) | Entering a line, a size or a ratio |
| [15. Quick row](#15-quick-row) | Buttons over the live picture |
| [15.1 Rear screen](#151-rear-screen) | The buttons and their effect |
| [15.2 Row for Select Line](#152-row-for-select-line) | Moving the line over the live picture |
| [15.3 Moving a diagram](#153-moving-a-diagram) | Dragging with a finger, and back to the side |
| [15.4 Tapping a diagram](#154-tapping-a-diagram) | Changing the size with a finger |
| [15.5 Viewfinder](#155-viewfinder) | The keys, moving a diagram, the choice of the button, the hint |
| [15.6 Panel while recording](#156-panel-while-recording) | All settings during a clip |
| [16. Limits](#16-limits) | What is not available, and what the measurement resolves |
| [16.1 When a tool is not available](#161-when-a-tool-is-not-available) | Movie modes and situations |
| [16.2 Waveform: measured by hardware, not by the processor](#162-waveform-measured-by-hardware-not-by-the-processor) | Values, steps and load of both ways |
| [16.3 Vectorscope: measured by hardware, not by the processor](#163-vectorscope-measured-by-hardware-not-by-the-processor) | The same comparison for color |
| [16.4 Histogram, CIE diagram and playback: counted by the processor](#164-histogram-cie-diagram-and-playback-counted-by-the-processor) | What is counted, and how often |
| [17. Troubleshooting](#17-troubleshooting) | Observations and their causes |
| [17.1 No diagram](#171-no-diagram) | What to check, in order, and what the messages mean |
| [17.2 The diagram disappears while recording](#172-the-diagram-disappears-while-recording) | Buffer or heat |
| [17.3 Unexpected readings](#173-unexpected-readings) | Scale, black, white, weak trace |
| [17.4 No false color, or colors at the wrong level](#174-no-false-color-or-colors-at-the-wrong-level) | Displays, photos, levels |
| [17.5 Gray rows and missing entries](#175-gray-rows-and-missing-entries) | Reasons on the screen |
| [17.6 Settings were not kept](#176-settings-were-not-kept) | When they are written |
| [17.7 SET or Magnify reacts later](#177-set-or-magnify-reacts-later) | The button of the quick row |
| [17.8 When something does not work, send this](#178-when-something-does-not-work-send-this) | The log and its lines, the files, and which of them are not for the public |
| [18. Cine self-test](#18-cine-self-test) | Two tests that run by themselves: the most important tools in 2 minutes, nearly everything in 23 |
| [19. Build it and try it](#19-build-it-and-try-it) | The command, the options, the memory, the first minutes |

![Live picture with a waveform, framing lines and the button of the quick row](img/cine/overview.jpg)

**Figure 1.** Live picture with **1** a waveform, **2** framing lines, **3** the button of the quick row.[^scenes]

The menu illustrations in this guide are schematic.

The page comes from the module `cine`, which is [switched on once](#21-first-settings) in Magic Lantern's page `Modules`. It needs an EOS R6 with firmware 1.9.0. Names on the screen are English in every language of the camera.

## 1. Tools at a glance

| Question | Tool |
| --- | --- |
| Where do highlights and shadows lie, and in which part of the frame? | [Waveform](#3-waveform) |
| Does one channel clip? Is white neutral? | [RGB parade](#4-rgb-parade-and-ypbpr) |
| Hue and saturation, skin tones, matching cameras | [Vectorscope](#5-vectorscope) |
| How are the levels distributed over the whole frame? | [Histogram](#6-histogram) |
| Which colors lie outside Rec. 709? | [CIE diagram](#7-cie-diagram) |
| Are gray card, skin and clipping at the intended level, seen in the picture itself? | [False color](#8-false-color), for [photos](#81-false-color-while-taking-photos) too |
| What is the level of this face, card or wall? | [Spot](#9-spot) |
| How many nits will this part have on an HDR screen? | [Scale in nits](#36-scale-in-nits-for-hdr) |
| How much room is left before the zebra appears, or before the signal clips? | [Lines for zebra and clipping](#37-zebra-and-clipping-in-the-waveform) |
| Is a backdrop lit evenly? | [Waveform with gain](#136-evenness-of-a-green-screen) |
| What remains in 2.39:1 or 9:16, and inside the safe area? | [Markers](#10-markers) |
| Was the last take exposed correctly? | [Diagrams in playback](#12-diagrams-in-playback) |

One diagram is shown at a time. False color and markers can be on together with it.

## 2. Switching the tools on and off

### 2.1 First settings

1. Open Magic Lantern's menu, go to the page `Modules`, select `cine` and press SET. Then switch the camera off and on. From now on the page `Cine` is there after every start. If you switch the module off there, that takes effect with the next start of the camera as well.
2. Set the camera to movie mode, Full HD or 4K, 23.98p to 59.94p, and take the HDMI cable out. [Every tool is there](#25-movie-modes) in these sizes, but not in HDR movie.
3. Open Magic Lantern's menu and go to the page `Cine`.
4. Before the first diagram on an EOS R6, run `Memory Check` once, the last row of the page. It takes one to two minutes. Please send its file before you switch on a diagram for the first time, see [below](#the-memory-check).
5. `WFM: LCD` switches the diagram on the rear screen, `WFM: VF` the one in the viewfinder. At the start both are off.
6. `WFM Function` selects the diagram: `Waveform Monitor`, `Vectorscope`, `Histogram` or `CIE Diagram`.
7. Close the menu. The diagram appears.

"WFM" in these names means the diagram, whichever is selected. All settings are kept after power off.

From then on the quickest way to another diagram is the [quick row](#15-quick-row): tap the small button with the histogram at the lower edge of the rear screen, or hold the depth-of-field button for one second.

### 2.2 The page Cine in Magic Lantern's menu

![The page Cine in Magic Lantern's menu](img/cine/ml-cine.png)

**Figure 2.** The page `Cine` in Magic Lantern's menu.[^drawings]

The bar at the top has the pages of the menu as symbols; the one with the curve is `Cine`. The blue bar marks the selected row, and the two lines at the bottom explain it. The symbol before a row says how it stands:

| Symbol | Meaning |
| --- | --- |
| Round, green or gray | The row is on or off |
| Square, light blue | One of several values. The dark line in the square shows its place in the list |
| Square, green or gray | A row or a page of settings in which something is on, or all is off |
| White triangle | The row starts something |
| Gray triangle after the name | The row opens a page |
| Dark symbol, gray name | No effect at the moment. The last line at the bottom gives the reason |

| Row | What it is for |
| --- | --- |
| `WFM: LCD`, `WFM: VF` | The diagram on the rear screen and in the viewfinder. While a diagram cannot be there, the row says why |
| `WFM Opacity Level` | How much of the picture the diagram [hides](#112-opacity) |
| `WFM Function` | Which diagram |
| `Waveform Settings` | Size, position, type, gain and scale of the waveform and the parade |
| `Vectorscope Settings` | The same for the vectorscope |
| `Extended Settings` | [Zebra and clipping lines](#37-zebra-and-clipping-in-the-waveform), `Attack`, `Persistence`, lines of the vectorscope, Canon's histogram |
| `Button and Touch` | The [Canon-style menu](#23-the-canon-style-menu), the [quick row](#15-quick-row), its button, the tap on a diagram |
| `False Color` | [False color](#8-false-color) for movies and photos |
| `Markers` | [Lines, frames and masks](#10-markers) |
| `Open Canon-Style Menu` | Closes this menu and opens the Canon-style menu |
| `Memory Check` | `not done yet`, `no change seen` or `in use`, see below |

SET or a press on the joystick switches a row, or opens its list or its page. **Q** opens a page and goes back from it. The trash button opens and closes the menu, also during a clip: everything here can be changed while you record.

[Chapter 14](#14-menu-pages) lists every row of both menus with its values and its start value. The other chapters use the short names of the Canon-style menu: `Gain`, for example, is `Waveform Gain` or `Vectorscope Gain` here, and `Attack` is `Trace: Attack`.

#### The memory check

The camera's chip writes the diagrams into a part of the camera's memory. Whether the EOS R6 uses this part itself is not known yet. The check watches it once, before the first diagram: it only reads and changes nothing. Until it is done, `WFM: LCD` shows `First run Memory Check on this page: it watches the memory.`

1. In movie mode, press SET on `Memory Check`. After five seconds Canon's menu opens by itself.
2. **Your part, only this:** connect with Wi-Fi there, then come back to the live picture. The screen asks `Was Wi-Fi connected? Then press SET`: press SET within 20 seconds, but only if it was, because the check cannot see that itself. If the menu is still open after a minute and a half, the check closes it.
3. **The rest runs by itself:** playback, then a clip of a few seconds. Do not touch the camera meanwhile. If one of the buttons has no effect, the text asks you once to press it, for example `Please press PLAY, and again after 5 s`.
4. At the end the screen says `No change seen in Wi-Fi, playback and a clip.`

The row then says `no change seen`, and the diagrams can be switched on. The result is kept for this build and this firmware; after an update the check is due again. The clip stays on the card.

**What this tells you:** the camera did not change this memory while Wi-Fi, playback and a clip ran. That is a good sign, but no proof that it never uses it. The check cannot see what the camera only reads there, or what it does in other situations.

**On an EOS R6, please send `ML/LOGS/CINEMEM.TXT` before you use the diagrams for the first time.** The file ends with `NO CHANGE SEEN` and says how many blocks of this memory hold something. No EOS R6 has shown that yet.

If you did nothing in Canon's menu, or did not press SET, the check ends, for example with `Wi-Fi was not connected.`, and the row still says `not done yet`: start it again. If the row says `in use`, the diagrams stay off: please send the file in this case too. It holds the camera model, the versions, addresses and a few counts, no personal data. False color and markers do not need the check. The [Cine self-tests](#18-cine-self-test) do not contain it and need `no change seen` first. If you press REC during the check without being asked, the check ends and leaves the clip to you.

### 2.3 The Canon-style menu

The cine tools also have a menu of their own that looks and works like Canon's, with tabs, lists, touch and Canon's keys: the Canon-style menu. It is part of Magic Lantern, not of Canon's firmware. It takes the place of the entry **Battery info.** in Canon's Setup menu, which is then called `Assistance Functions`. Use whichever menu is quicker for you: both change the same settings.

- **Open it** in the Setup menu, with `Open Canon-Style Menu` on the page Cine, or with the button `Menu` of the [quick row](#15-quick-row).
- **It comes** a moment after a menu was opened for the first time after switching the camera on.
- **To have Battery info. back,** set `Canon-Style Menu` to `OFF` in `Cine`, `Button and Touch`. All tools keep working from Magic Lantern's menu.
- **Only in Magic Lantern's menu:** `Memory Check`, `Canon-Style Menu`, and `Photo mode` of false color.

### 2.4 Rear screen and viewfinder

Both displays show the same diagram with the same settings. They differ in these points:

| | Rear screen | Viewfinder |
| --- | --- | --- |
| Points of the display | 900 x 600 | 1280 x 960 |
| Points of the live picture on it | 900 x 506 | 1126 x 634 |
| Switched by | `WFM: LCD` | `WFM: VF` |
| Share of the picture that a diagram covers | [Larger](#111-size-and-position) | [Smaller](#111-size-and-position) |
| Place of the diagram | Right, left, or [moved by finger](#153-moving-a-diagram). `Fullscreen`: in the middle | Right, left, or [moved with the dials](#155-viewfinder), to a place of its own. `Fullscreen`: in the middle |
| Quick row | Opened with a button on the screen or a [camera button](#155-viewfinder), used by touch | Opened with a [camera button](#155-viewfinder), used with dial, joystick and SET |
| Tap on the diagram | [Changes its size](#154-tapping-a-diagram) | No effect |
| False color, markers | Chosen in `Show on` of their pages | Chosen in `Show on` of their pages |

The frame of the [spot](#9-spot), the line of [Select Line](#35-select-line) and the [markers](#10-markers) mark the same part of the scene on both. Frame and line appear on the display that shows the diagram.

### 2.5 Movie modes

The camera's chip counts the live picture in the size in which the camera makes it. This version knows three sizes of the EOS R6: 4096 x 2160 points in 4K, 3840 x 2160 in 4K with movie cropping, and 1920 x 1080 in Full HD. They come from reading the firmware; no EOS R6 has shown them yet. With any other size the chip is left alone.

| Movie mode of the EOS R6 | Waveform, parade, vectorscope | Histogram | CIE diagram | False color, markers |
| --- | --- | --- | --- | --- |
| 4K, 23.98p to 59.94p, without movie cropping | Yes | Yes | Yes | Yes |
| The same in Canon Log or HDR PQ | Yes | Yes | Yes | Yes |
| 4K with movie cropping | Yes | Yes | Yes | Yes |
| Full HD, 23.98p to 59.94p, with or without movie cropping | Yes | Yes | Yes | Yes |
| Full HD, 100p and 119.88p | Not tried | Yes | Yes | Yes |
| HDR movie | No | Yes | Yes | Yes |
| Photo mode | Magic Lantern's own, see below | No | No | [False color](#81-false-color-while-taking-photos) with `Photo mode`, markers |

Where a diagram stays off, `WFM: LCD` says `Not with this movie size.` or `Not in HDR movie.` The diagrams run in standby and during a clip. What else can hide them is listed in [16.1](#161-when-a-tool-is-not-available).

**In photo mode** `WFM Function` shows Magic Lantern's own waveform or vectorscope instead, which the processor makes from a smaller copy of the live picture. They need **Overlay > Global Draw** and Canon's INFO page without symbols. The waveform has two sizes, the vectorscope its gain; rows that these two do not have are gray. The rows Waveform and Vectorscope of the Overlay page are therefore hidden while the module is loaded.

## 3. Waveform

![A frame and its waveform below it, with four marked areas](img/cine/waveform.jpg)

**Figure 3.** A frame and its waveform. Each dot below shows the level of the dot above: **A** gray card at 40 %, **B** forehead at 62 %, **C** practical that clips at 100 %, **D** dark background at 4 %.[^scenes]

### 3.1 What is measured

- **Signal:** the live picture as the camera prepares it for its displays, in 10 bits, with the picture's curve applied: the Picture Style, Canon Log, Canon Log 3 or HDR PQ. The recorded file is not read.
- **Every point counts.** The camera's waveform unit counts all 4096 x 2160 points of the live picture, and the display shows a new diagram about 20 times a second at 30p and 24 times at 60p (measured on an EOS R5).
- **Horizontal axis:** the position in the frame, left to right, in 512 columns.
- **Vertical axis:** brightness (Y') in 128 lines. One line is 8 codes of 10 bits, or 0.8 %.
- **Brightness of the trace:** the number of points with this level in this column.

### 3.2 Scale and reference levels

The lines stand at 0, 25, 50, 75 and 100 %. For a normal picture and for HDR PQ this is code 0 to 1023. For Canon Log and Canon Log 3 it is code 64 to 940, so the trace can go below 0 % and up to 109 %. For HDR the lines can stand at [levels in nits](#36-scale-in-nits-for-hdr) instead.

This guide names Canon Log and Canon Log 3 side by side. Use the one that the movie menu of your camera offers.

| Picture | Gray card (18 %) | One stop above it | Clipping |
| --- | --- | --- | --- |
| Picture Style | 40 % | 58 % | 100 % |
| Canon Log | 33 % | 45 % | up to 109 % |
| Canon Log 3 | 33 % | 43 % | 71 to 109 %, depending on the ISO speed |
| HDR PQ | 38 % | 46 % | about 72 % |

- **Canon Log, Canon Log 3:** from Canon's published curves.
- **HDR PQ:** 38 % and 46 % are the exposure references of these tools, about 26 and 61 cd/m² by SMPTE ST 2084. The standard does not say where a camera places a gray card. About 72 % is the usual clipping level; check it at your settings.
- **Picture Style:** Canon does not publish the curve. These are reference values, not verified with a gray card.

### 3.3 Reading exposure

![The same scene two stops under, as metered, and two stops over](img/cine/waveform-exposure.jpg)

**Figure 4.** The same scene: **A** two stops under, **B** as metered, **C** two stops over.[^scenes]

- **A:** The card falls from 40 to about 17 %. The background lies on the 0 % line: its shadow detail is lost.
- **B:** The card is at 40 %, the key side of the face reaches about 75 %. Only the practical clips.
- **C:** The forehead is cut off flat at 100 %.

A flat upper edge is a sign of clipping, but an evenly lit surface looks the same. To check a highlight, lower the exposure slightly. If texture appears where the trace was flat, it was clipped.

### 3.4 Reading Canon Log

![The same exposure as a normal picture and in Canon Log 3](img/cine/waveform-log.jpg)

**Figure 5.** The same exposure: **A** normal picture, **B** Canon Log 3.[^scenes]

In Log the card lies at 33 % instead of 40 %. Black is raised to about 7 %. The practical, clipped in A, lies at about 75 % with headroom above it.

With low ISO speeds Canon Log 3 clips well below 100 %. Judge clipping by the shape of the upper edge, not by the 100 % line.

### 3.5 Select Line

![Two lines of the picture, across the forehead and across the gray card, and the waveform of each](img/cine/select-line.jpg)

**Figure 6.** The waveform of one line: **A** line 748, across the forehead, **B** line 1760, across the card, the shirt and the neck.[^scenes]

With the type `Select Line` the waveform shows one line of the picture only. An orange line in the live picture marks it. In A the level falls from the key side to the fill side.

- Use it to follow the level across a face or along a wall, without the rest of the frame.
- The number counts from the top of the live picture. In 4K it has only even numbers, from 0 to 2158, in Full HD every number from 0 to 1079. At the start it is the middle, 1080 or 540.
- [Set the number](#1411-numbers) in the row `Select Line` of the page `Waveform Settings`, or [move the line](#152-row-for-select-line) with the quick row while you watch the picture. The line keeps its height in the frame when you change the movie size.
- One line gives few points for each column, so the trace is weak. `Attack` at `High` or `Max` makes it easier to read. Figure 6 uses `Max`.

### 3.6 Scale in nits for HDR

![The same frame in HDR PQ with a scale in percent and in nits](img/cine/hdr-nits.jpg)

**Figure 7.** The same frame in HDR PQ: **A** scale in percent, **B** in nits. The trace is the same.[^scenes]

HDR PQ stores absolute brightness. The scale can therefore say for how many nits (cd/m²) on an HDR screen a part of the picture is recorded: whether the face stays near the intended level, and how far a lamp goes beyond 100 nits. A screen that cannot reach a level compresses it. Set `Vertical Scale for HDR` on the page `Waveform Settings` to `PQ/HLG`. With `IRE` the scale is in percent.

| `Gain` | Lines, in nits |
| --- | --- |
| `1x` | 0, 10, 100, 203, 1000, 10000 |
| `2x`, `4x` | 0, 3, 10, 30, 100, 203, 500, 1000, 3000, 10000 |

The line at 203 nits, diffuse white, has no number. With `2x` and `4x` the diagram shows those lines that lie in the range of `Y Position`; a number that would touch the next one is left out. Some levels in both scales:

| Level | Percent | Nits |
| --- | --- | --- |
| Gray card, the reference of these tools | 38 % | 26 |
| One stop above it | 46 % | 61 |
| Diffuse white by ITU-R BT.2408 | 58 % | 203 |
| Usual clipping | about 72 % | about 700 |

- The lines follow SMPTE ST 2084, in which the full signal is 10,000 nits. They are exact for gray and an approximation for saturated colors.
- A picture in HLG has its own lines, for a screen of 1000 nits by ITU-R BT.2100: 0, 30, 100, 203, 300 and 1000, with `2x` and `4x` also 3, 10, 50 and 500.
- Every other picture keeps the scale in percent.
- In `YPbPr` only the brightness has these lines.

### 3.7 Zebra and clipping in the waveform

![A waveform with two long-dashed lines that are named Z1 and Z2, and one with a whole line at the clipping level](img/cine/zebra-lines.jpg)

**Figure 8.** **A** The levels of the zebra as lines with long dashes: `Z1` at 60 %, `Z2` at 95 %. **B** Canon Log 3 with a whole line at the highest level of this movie.[^scenes]

`Waveform Lines` on the page `Extended Settings` adds two kinds of lines:

| Value | Lines |
| --- | --- |
| `Zebra` | Long dashes where Canon's zebra begins, named `Z1` or `Z2` |
| `Clipping` | A whole line at the highest level that the movie can have |
| `Clipping + Zebra` | Both |

**Zebra:** Zebra 1 marks a range around its level, Zebra 2 everything above its level. The lines show how much of the picture is close to that, and how much room is left before the stripes appear.

- **Levels:** those of Canon's menu item Zebra, for the pattern chosen there. The lines follow a change in Canon's menu.
- **Zebra on or off:** the lines are there in both cases. `Scale` does not switch them.
- **Parade:** in `RGB` the lines go through all three channels, in `YPbPr` through the brightness only.

**Clipping:** in Canon Log 3 and HDR PQ the highest level lies well below the top of the scale, and in Canon Log 3 it changes with the ISO speed. The line stands where the camera itself says that the signal ends, so the distance between the trace and the line is the headroom that is left.

## 4. RGB parade and YPbPr

Select `RGB` or `YPbPr` in the row `Type` of the page `Waveform Settings`.

![A neutral wall with a correct, a warm and a cool white balance](img/cine/parade-cast.jpg)

**Figure 9.** A neutral wall with three white balances: **A** correct, **B** too warm, **C** too cool.[^drawings]

In A all three channels have the same height. In B red lies above green and blue below it, in C the reverse. The slope in all three is the fall-off of the light from left to right.

- **RGB** shows R', G' and B' side by side, each over the full width of the frame in 128 columns, with the scale of the waveform.
- Clipping in one channel is visible here before the waveform shows it: a saturated red or blue contributes little to brightness.
- In Canon Log, Canon Log 3 and HDR PQ the parade is calculated with BT.709 coefficients, while the signal is BT.2020. Neutral areas read correctly. Use saturated colors as a warning only, and check critical ones in the recording.
- **YPbPr** shows brightness, then the blue and the red color difference. For these two, 50 % means no color.

## 5. Vectorscope

![A color bar with 75 % color and its vectorscope](img/cine/vectorscope-boxes.jpg)

**Figure 10.** A color bar with 75 % color and its vectorscope, with `Vectorscope Lines` on.[^drawings]

- **Direction** is hue, **distance from the center** is saturation. The horizontal axis is Cb, the vertical axis Cr. White, gray and black lie in the center.
- **Resolution:** 256 x 256 cells of 4 codes of 10 bits, about 0.4 % of the full Cb or Cr range. The live picture has one color value for two neighboring points, so 4,423,680 values are counted for each diagram.
- **Boxes:** the targets for the colors of a 75 % color bar: `R`, `Mg`, `B`, `Cy`, `G`, `Yl`. They are calculated for BT.709 in a normal picture, and for BT.2020 in Canon Log, Canon Log 3 and HDR PQ.
- **Circle and skin tone line:** `Vectorscope Lines` switches both on, in the menu or with `Lines` in the quick row. The circle marks strong colors. The skin tone line stands 33 degrees left of the upper vertical axis, between `R` and `Yl`, the same in every kind of picture. It is a reference for the hue. Skin does not have to lie exactly on it.

![Vectorscope at gain 4x: neutral wall, warm wall, three skin tones](img/cine/vectorscope-use.jpg)

**Figure 11.** Vectorscope at `Gain` `4x`: **A** neutral wall, **B** the same wall with a warm white balance, **C** three people with light, medium and dark skin. `Vectorscope Lines` is on.[^scenes]

In A the trace is in the center, in B it has moved toward orange. In C the traces of the three skin tones lie along the same line and differ in saturation. Gray clothes and backdrop stay in the center.

`Gain` enlarges the center of the diagram for weak colors, without a finer measurement, see [11.4](#114-gain-of-the-vectorscope). Brightness is not part of the diagram: a dark and a bright gray lie at the same place.

## 6. Histogram

![The frame of chapter 3 and its histogram for brightness and for red, green and blue](img/cine/histogram.jpg)

**Figure 12.** The frame of Figure 3 and its histogram: **A** brightness, **B** red, green and blue.[^scenes]

The histogram shows how many points of the frame have each level, dark at the left, bright at the right. It does not say where in the frame they lie. Use it for a quick look at the distribution: a high column at the left edge can mean lost shadows, one at the right edge clipped highlights. Compared with Canon's own histogram it is larger, can be moved, and has the same settings on both displays.

- **Select it** with `Histogram` in the row `WFM Function` or in the [quick row](#151-rear-screen).
- **Brightness or colors:** Canon's menu item Histogram disp decides. With RGB, red, green and blue stand side by side, each from dark to bright.
- **Horizontal axis:** the signal from 0 to 100 % of its full range, in 256 columns for brightness and 128 for each color. Black of Canon Log and Canon Log 3 is therefore not at the left edge.
- **Height:** a column reaches the top when one level has about 3 % of all points, in RGB about 7.5 %. A plain wall is therefore cut off at the top, and small parts stay visible.
- **Refresh:** about 12 diagrams a second. It is made from the values that Canon counts for its own histogram, also while that one is off. When Canon stops counting, the histogram goes after half a second and comes back by itself.
- **Size and position** are those of the page `Waveform Settings`.

For the level of a gray card or a face, use the [waveform](#3-waveform) or the [spot](#9-spot).

## 7. CIE diagram

![Three skin tones and a chart with saturated colors, with the CIE diagram of each](img/cine/cie.jpg)

**Figure 13.** CIE diagram: **A** three people in a normal picture, **B** a chart with saturated colors in Canon Log 3. Its outer colors lie outside the smaller triangle, BT.709.[^scenes]

The CIE 1931 diagram shows which colors the frame contains, independent of their brightness. The horseshoe holds all colors that the eye can see. The two red triangles are BT.709, the space of usual screens, and the larger BT.2020 for HDR. Each light point is a color of the frame. One outside a triangle cannot be shown there as it is.

Use it for saturated light and clothes: LED walls, neon, stage light, flowers. In Canon Log, Canon Log 3 and HDR PQ it shows before the recording which colors will need gamut compression or grading for a delivery in Rec. 709. A normal picture is recorded in BT.709, so its colors never lie outside the smaller triangle.

Select `CIE Diagram` in the row `WFM Function`, or press `CIE` in the [quick row](#151-rear-screen). The diagram follows the picture with a short delay, at most about a second. After a change of light or framing, wait for the second diagram before you judge it, because the first can hold a part of the old picture.

- The curve of Canon Log, Canon Log 3 or HDR PQ is calculated out first, so the diagram shows the colors as they are coded for the recording. In HLG there is no diagram.
- Points that are nearly black are left out, because their color is noise.
- `Scale` on the page `Vectorscope Settings` switches the two axes with their numbers. The horseshoe and the triangles are always there.
- Size and position are those of the page `Vectorscope Settings`.

## 8. False color

![The frame of chapter 3 in false color, with the key at the upper left](img/cine/false-color.jpg)

**Figure 14.** The frame of Figure 3 in false color, with the key at the upper left.[^scenes]

False color replaces six ranges of brightness in the live picture. All other levels stay as they are.

| Color | Key | Meaning | Picture Style | Canon Log | Canon Log 3 | HDR PQ |
| --- | --- | --- | --- | --- | --- | --- |
| Purple | `Black` | Shadow detail lost or at risk | below 3 % | below 8 % | below 8 % | below 1 % |
| Blue | `Low` | Just above black | at 3 % | 8 to 9 % | 7 to 9 % | 1 to 2 % |
| Green | `18%` | Gray card | 38 to 42 % | 32 to 34 % | 32 to 34 % | 37 to 39 % |
| Pink | `+1` | One stop above the card, light skin | 56 to 59 % | 43 to 46 % | 42 to 44 % | 45 to 47 % |
| Yellow | `High` | Just below clipping | 95 to 98 % | 104 to 107 % | below red | 67 to 70 % |
| Red | `Clip` | Highlight detail lost or at risk | from 98 % | from 107 % | from a level between 69 and 107 %, depending on ISO | from 70 % |

Red begins just below the clipping level, so it is a warning, not a proof. The bright limits of Canon Log, Canon Log 3 and HDR PQ follow the clipping level that the camera reports; the table shows the usual values. For Canon Log 3 they depend on the ISO speed. The limits for the Picture Styles are reference values, not verified with a gray card.

- **On and off, displays:** `Show on` on the page [`False Color`](#147-false-color) selects the rear screen, the viewfinder, both or none. Canon's zebra does not have to be on; if it is, its stripes lie over the colors.
- **During a clip and in every movie size:** the display itself paints the colors. They cost the processor nothing and are not in the recording.
- **Key:** the row `Color Key` shows or hides the small key.

![A frame in Canon Log 3 with the levels for Canon Log 3 and with those for a normal picture](img/cine/false-color-levels.jpg)

**Figure 15.** A frame in Canon Log 3: **A** `Levels` at `Auto` or `Canon Log 3`, **B** at `Standard`. In B the gray card is no longer green.[^scenes]

**Levels:** `Auto` uses the levels of the picture on the display and is right for nearly every movie. `Standard`, `Canon Log 3` and `HDR PQ` always use the levels of that kind of picture. This helps when the display shows another kind of picture than the one you expose for, for example with View Assist, or when you compare two cameras. If it does not fit the picture, the colors do not mean what the table says. In HLG there are no colors with `Auto`.

### 8.1 False color while taking photos

Set `Photo mode` to `ON` on the page `False Color` of Magic Lantern's menu. The same colors then lie over the live view for photos, on the displays of `Show on`. They are not in the photo, and the image review shows the photo as it is.

- **Exposure simulation has to be on** in Canon's menu. Without it the live view has a brightness of its own that says nothing about the exposure.
- The levels are those of the `Picture Style` in the table above. They describe the processed picture: a RAW photo holds more in the highlights than the red areas suggest.
- With flash the live view cannot show the exposure, so the colors do not apply.
- This row is on Magic Lantern's page only. While it is on, Magic Lantern's other false color on the Overlay page rests in photo mode; in movie mode the page Cine always takes its place.

## 9. Spot

![A square on the face; its part of the waveform is red](img/cine/spot.jpg)

**Figure 16.** The spot on a face, and its part of the waveform in red.[^scenes]

The spot meters a square in the center of the frame, 432 x 432 of the 4096 x 2160 points: one fifth of the height. An orange frame marks it in the live picture. The diagram shows the square in red, over the trace of the whole frame.

- Select `Line+Spot` in the `Type` of the waveform, or `Spot` in that of the vectorscope.
- The red trace contains all levels in the square. For a reading, let the card or an even patch of skin fill the orange frame, avoid reflections, and read the dense part of the trace, not its highest point.
- In the vectorscope, read the direction of the red trace and its distance from the center.
- The square has one place and one size. Point the camera at the subject, read, and reframe.
- While the spot is on, the scale has the color of the trace. `Persistence` does not act on the red trace.

## 10. Markers

![Cross, thirds, 2.39:1 and 9:16](img/cine/framing-lines.jpg)

**Figure 17.** **A** cross in the center, **B** thirds, **C** 2.39:1, **D** 9:16.[^scenes]

Markers are lines, frames and masks for composition. They refer to the recorded part of the picture, work for photos too, and are never in the photo or the movie. At the start all of them are off: a marker appears as soon as it has a color.

Set them on the page [`Markers`](#148-markers), in the Canon-style menu below `Extended Settings`. `Show on` selects the displays. Each marker has its own color: yellow, blue, green, red, black, gray or white. The button `Marks` of the [quick row](#151-rear-screen) switches all of them on one display.

### 10.1 Lines for composition

![Four kinds of center marker](img/cine/center-marker.jpg)

**Figure 18.** Types of the `Center Marker`: **A** `Cross 1`, **B** `Cross 2`, **C** `Dot 1`, **D** `Dot 2`.[^scenes]

- **`Center Marker`:** the center of the frame. `Cross 2` is open in the middle, so that the subject there stays visible.
- **`Horizontal Marker`, `Vertical Marker`:** a line through the center over the full width or height, for a horizon or a wall.
- **`Grid Marker`:** two upright and two level lines at the thirds.

### 10.2 Aspect ratios and masks

![2.39:1 with a mask of 50 % and 9:16 with a mask of 100 %](img/cine/masks.jpg)

**Figure 19.** **A** 2.39:1 with `Mask 50%`, **B** 9:16 with `Mask 100%`.[^scenes]

`Aspect Marker` on the page [`Frames and Masks`](#149-frames-and-masks) shows what another format keeps of the frame. In a color it draws two lines at the edges of that part. As a mask it darkens what lies outside: `Mask 100%` is black, `Mask 25%` leaves most of the picture visible, for example to see a boom coming into the frame. `Mask 75%` and `Mask 25%` borrow a shade of the camera; while the camera needs that shade itself, 50 % is shown.

`Marker Aspect Ratio` has 15 ratios from 9:16 to 2.39:1, and `Custom` for your own from 0.01 to 9.99 on each side. If the frame already has this ratio, nothing is drawn.

### 10.3 Safe area

![A safe area of the whole frame, and one inside 2.39:1](img/cine/safe-area.jpg)

**Figure 20.** Safe area: **A** 90 % of the side, of the whole frame, **B** the same inside 2.39:1.[^scenes]

`Safe Area Marker` draws a frame inside the edges, for titles, logos and screens that cut off the edge. It can be a line or a mask.

- `Marker Safe Area %` counts by `Side Length` (width and height each) or by `Area`. In EBU R 95 and SMPTE ST 2046-1, 93 % of the side is the area for action, 90 % the one for titles.
- `Basis for Marker Safe Area` at `Aspect Marker` places it inside the chosen ratio instead of the whole frame, as long as the aspect marker is on.

### 10.4 Your own frames

![Two frames for 9:16 and 4:5 at once, and a frame for a logo](img/cine/user-markers.jpg)

**Figure 21.** User markers: **A** 9:16 and 4:5 at the same time, **B** the place of a logo.[^scenes]

Three [user markers](#1410-user-markers) draw a frame of any size at any place: a second and third format, the place of a logo or a lower third, a window for a graphic.

- **Size:** width and height in points, the largest part of an area with a given ratio, or 50 to 150 % of the width and height of an area.
- **Place:** from the center, from the upper left corner, or centered on another user marker.
- **Points** are counted in a frame that is always 1080 high. It is 1920 wide in 16:9, 1620 in 3:2, 1440 in 4:3 and 1080 in 1:1. A frame therefore marks the same part of the picture in every movie size and on both displays.

## 11. Diagram settings

Not every setting acts on every diagram:

| Setting | Waveform, RGB, YPbPr | Vectorscope | Histogram | CIE diagram |
| --- | --- | --- | --- | --- |
| Size, position | Page `Waveform Settings` | Page `Vectorscope Settings` | As the waveform | As the vectorscope |
| `Scale` | Lines and numbers | Cross and boxes | No | Axes and numbers, by the row of the vectorscope |
| `Vectorscope Lines` | No | Yes | No | No |
| Opacity | Yes | Yes | Yes | Yes |
| `Gain` | Yes | Yes | No | No |
| `Y Position` | Yes | No | No | No |
| `Attack`, `Persistence` | Yes | Yes | No | No |

### 11.1 Size and position

![Rear screen with a waveform in the sizes Normal, 2x and Fullscreen](img/cine/sizes.jpg)

**Figure 22.** Sizes on the rear screen: **A** `Normal`, **B** `2x`, **C** `Fullscreen`.[^scenes]

![Viewfinder with a waveform in the sizes Normal, 2x and Fullscreen](img/cine/sizes-finder.jpg)

**Figure 23.** The same sizes in the viewfinder.[^scenes]

| Diagram | Size | Points of the display | Share of the picture, rear screen | Share of the picture, viewfinder |
| --- | --- | --- | --- | --- |
| Waveform | `Normal` | 256 x 128 | 28 x 25 % | 23 x 20 % |
| Waveform | `2x` | 512 x 256 | 57 x 51 % | 45 x 40 % |
| Waveform | `Fullscreen` | 512 x 512, viewfinder 1024 x 512 | 57 % x whole height | 91 x 81 % |
| RGB, YPbPr | `Normal` | 192 x 128 | 21 x 25 % | 17 x 20 % |
| RGB, YPbPr | `2x` | 384 x 256 | 43 x 51 % | 34 x 40 % |
| RGB, YPbPr | `Fullscreen` | 768 x 512 | 85 % x whole height | 68 x 81 % |
| Vectorscope | `Normal` | 256 x 256 | 28 x 51 % | 23 x 40 % |
| Vectorscope | `2x`, `Fullscreen` | 512 x 512 | 57 % x whole height | 45 x 81 % |

- `Size: LCD/VF` is one setting for both displays. Waveform and vectorscope each have their own.
- The vectorscope has the same number of points at `2x` and `Fullscreen`: `2x` stands at the side, `Fullscreen` in the middle of the picture. With `Gain` `4x` it has the size `Normal` only.
- The histogram has the points of the waveform, in RGB those of the parade. The CIE diagram has those of the vectorscope.
- The viewfinder shows the picture with more points, so a diagram of the same size covers a smaller part of it.
- At `Fullscreen` a waveform has twice the height of `2x`. On the rear screen it keeps the width of `2x`, in the viewfinder it is twice as wide: the display enlarges a diagram in whole steps, and the next step would be wider than the rear screen.
- The size changes the display, not the measurement. At `Normal` two columns of the waveform share one point.
- `Position` places the diagram at the `Right` or `Left` on both displays. You can also move it to any other place, on the rear screen [with a finger](#153-moving-a-diagram) and in the viewfinder [with the dials](#155-viewfinder). Each display keeps its own place.
- A larger diagram can lie over Canon's own histogram, which is then hidden: see [Smart Hide](#144-extended-settings).

### 11.2 Opacity

![Opacity 100 %, 60 % and 20 %](img/cine/opacity.jpg)

**Figure 24.** Opacity: **A** 100 %, **B** 60 % (`Standard`), **C** 20 %.[^scenes]

`WFM Opacity Level` sets how much of the picture the diagram hides. It acts on every diagram, over the live picture and in playback.

### 11.3 Gain and Y Position of the waveform

![A green screen at gain 1x, 2x and 4x](img/cine/gain.jpg)

**Figure 25.** A green screen: **A** `Gain` `1x`, **B** `2x` from 15 %, **C** `4x` from 30 %.[^scenes]

| `Gain` | Range shown | One line | Scale lines |
| --- | --- | --- | --- |
| `1x` | 100 % | 0.8 % | every 25 % |
| `2x` | 50 % | 0.4 % | every 10 % |
| `4x` | 25 % | 0.2 % | every 5 % |

`Y Position` is the level at the bottom of the diagram: `0%`, `15%`, `30%`, `45%` or `50%`, with `4x` also `60%` and `75%`. The table applies to the full signal range. In Canon Log and Canon Log 3 the scale is shorter: `2x` shows about 58 % of it, `4x` about 29 %, and the lowest level can differ from the value of `Y Position` by up to 7 %. Read the numbers at the lines.

Levels outside the range are not shown, so clipping can be out of sight. Return to `1x` before you judge exposure.

Here `Gain` makes the measurement finer: the 128 lines are spread over a smaller range. For the finest reading of one level, use `4x` and put `Y Position` just below it.

### 11.4 Gain of the vectorscope

| `Gain` | Cells shown | Boxes |
| --- | --- | --- |
| `1x` | 256 x 256, all | Visible |
| `2x` | 128 x 128 in the center | Outside |
| `4x` | 64 x 64 in the center | Outside |

This `Gain` only enlarges the center on the display, and the count stays the same. Weak colors are easier to read, but the measurement is not finer. The cross stays visible, and with `Vectorscope Lines` the skin tone line too. The size of the diagram does not change. `4x` is available with the size `Normal` only.

### 11.5 Attack and Persistence

![A night scene with Attack Normal, High and Max](img/cine/attack.jpg)

**Figure 26.** A night scene with `Attack` at **A** `Normal`, **B** `High`, **C** `Max`.[^scenes]

- **`Attack`** raises the brightness of cells with few points. Small practicals and speculars become visible. The levels do not change, but the trace no longer shows how large an area is.
- **`Persistence`** lets earlier traces fade, which makes flicker and short peaks visible: `Short` over at most 8 diagrams, `Long` over at most 31. Weak traces disappear sooner.

### 11.6 Scale

`Scale` switches the lines and numbers of the waveform, the cross and boxes of the vectorscope, or the axes of the CIE diagram. For HDR the numbers can be [nits](#36-scale-in-nits-for-hdr). The [lines for zebra and clipping](#37-zebra-and-clipping-in-the-waveform) and the [circle and skin tone line](#5-vectorscope) have rows of their own. The histogram has no scale.

## 12. Diagrams in playback

![A photo in playback with its RGB parade](img/cine/playback.jpg)

**Figure 27.** An image in playback with its RGB parade. `Attack` is at `High`.[^scenes]

The selected diagram also appears over a photo or a clip in playback. Use it to check a take before you leave the set, or to compare the exposure of two shots.

1. Select the diagram in `WFM Function` and switch on `WFM: LCD` or `WFM: VF`. This works in photo mode too.
2. Open the image in playback. The diagram appears a moment later.
3. A clip has the diagram when it was just opened, and whenever it is paused. It is hidden while the clip runs.
4. With the INFO button, choose a page without Canon's histogram. The page with it hides the diagram.

- **What is measured:** the image as the camera draws it for the display, without the black borders. The raw data of a RAW photo is not read.
- **Settings:** size, position, type, gain, scale, opacity and `Attack` are those of the live picture. There is no quick row in playback, so change them in the menu.
- **`Line+Spot`, `Spot` and `Select Line`** measure the whole image here. `Persistence` has no effect.
- **Scale:** as over the live picture, with the scale in nits for HDR and the zebra levels. The clipping line is not there: the playback picture does not say where its signal ends.
- **Hidden** in the index, in a magnified image, while a message covers a photo, and with HDMI.
- Photos and clips are not changed.

## 13. Working recipes

### 13.1 Exposing Canon Log and Canon Log 3

1. Place a gray card in the key light, facing the camera, and fill the frame of the spot with it.
2. Set the exposure so that the card reads 33 %. In false color the card is green.
3. Check the highlights: no flat upper edge where detail is needed. `Waveform Lines` at `Clipping` shows how far away the end is.
4. To protect highlights, lower the exposure and note the offset for grading. One stop below middle gray is about 9 % in Canon Log and Canon Log 3.

### 13.2 Exposing HDR PQ

1. Card in the key light, filling the frame of the spot. Expose it to 38 %, the reference of these tools.
2. Highlights usually clip at about 72 %, not at 100 %. Look for the flat edge there, or set `Waveform Lines` to `Clipping`.
3. In false color, yellow and red mark the last part below clipping.

### 13.3 Key to fill ratio

1. Put the gray card at the place of the face and keep its angle. Fill the frame of the spot with it.
2. Switch the fill off or flag it. Set the exposure so that the card reads its reference level.
3. Now measure the fill alone. Open up until the card reads the same level again, and count the stops.
4. This difference is the ratio of key to fill: one stop is 2:1, two stops are 4:1.

Both readings are made at the same level, so the shape of the curve does not matter. If key and fill overlap on the bright side of the face, the contrast seen there is higher: with 2:1 it is 3:1.

### 13.4 White balance with parade and vectorscope

1. Fill the frame with a white or gray card in the light of the scene. Avoid clipping.
2. RGB parade: change the color temperature until red and blue have the same height, then the green-magenta correction until green matches them.
3. Vectorscope with `Gain` `4x`: the trace belongs in the center. This shows a smaller error than the parade at `1x`.

### 13.5 Matching cameras

1. Use the same gamma, color space, signal range and viewing LUT on both cameras, and film the same chart in the same light.
2. Match the gray card first: the level with the spot, then the white balance as in 13.4.
3. Compare the directions and distances of the chart's colors in the vectorscope at the same `Gain`.
4. Compare black and white of the chart in the waveform.

If the other camera is measured with another monitor, compare the readings in percent, and check that both use the same range for Log.

### 13.6 Evenness of a green screen

1. Fill the frame with the green screen, without the subject.
2. Waveform with `Gain` `4x`. Set `Y Position` just below the trace, for example `30%`.
3. Adjust the lamps until the trace is level and narrow. A slope is a fall-off across the frame. A thick trace is a fall-off from top to bottom, folds or noise. [Select Line](#35-select-line) at different heights tells them apart.
4. Set `Gain` back to `1x`.
5. RGB parade: green should stand clearly above red and blue, and must not clip.

In Figure 25 the screen falls from about 45 to 36 %. At `1x` this is easily overlooked.

### 13.7 Clipping in one channel

1. RGB parade at `Gain` `1x`.
2. Look for a flat upper edge in one channel, typical for red stage light, blue LEDs or saturated clothes.
3. Lower the exposure or the light until texture appears at the edge. The waveform alone can still look safe.
4. In Log and HDR PQ, note the limit of the parade in [chapter 4](#4-rgb-parade-and-ypbpr).

### 13.8 Framing for several formats at once

For a master in 16:9 that is also delivered in 4:5 and 9:16:

1. Page `Markers`, `User Markers`: open `User Marker 1` and set a `Color`.
2. `Size`: set `Spec. Method` to `Ref. Area & Aspect Ratio`. Leave `Reference Area` at `Whole Picture` and set `Aspect Ratio` to `9:16`.
3. Do the same with `User Marker 2` in another color, with `4:5`.
4. Leave `Position` as it is: both frames stand in the center.
5. Keep faces and titles inside the narrow frame. The part between both frames is lost in 9:16 only.

For one format alone, `Aspect Marker` with `Mask 50%` or `Mask 75%` is faster to judge.

### 13.9 Saturated light for a delivery in Rec. 709

1. Set Canon Log 3 or Canon Log, frame the light or the LED wall, and select the [CIE diagram](#7-cie-diagram).
2. Points outside the triangle of BT.709 will be cut off or have to be compressed in grading.
3. If that is not wanted, make the light less saturated or mix in white light. The diagram follows within about a second.
4. Check clipping separately with the [RGB parade](#137-clipping-in-one-channel): the CIE diagram says nothing about brightness.

## 14. Menu pages

Every setting is a row of the page `Cine` in Magic Lantern's menu. The [Canon-style menu](#23-the-canon-style-menu) changes the same settings, partly on other pages and with shorter names. This chapter follows Magic Lantern's menu. The pictures on the right, and those that stand alone, show the Canon-style menu as a schematic drawing: rows and values are those of the camera, colors and shapes are not.

- **Row** is the name in Magic Lantern's menu, **In the Canon-style menu** the one there. Magic Lantern's menu writes On and Off in capitals.
- **Values:** the bold one is set at the start.

| Key | In Magic Lantern's menu | In the Canon-style menu |
| --- | --- | --- |
| SET, press on the joystick | Switches a row with two values, opens the list of a row with more values, opens a page | Opens the list of a row or a page, takes the value |
| Up and down, dial | Selects a row, or a value in an open list. The value acts at once | Selects a row, or a value in an open list |
| Left and right | On the page `Cine` the previous or next page of the menu, on the pages below it the previous or next value of the row | |
| **Q** | Opens a page, and goes back from it | |
| MENU | Back to the page `Cine` | Leaves the list without a change, or goes back |
| Main dial | | Changes between `Assistance Functions` and `Extended Settings`, as a tap on the tab does |

A gray row has no effect at the moment. Magic Lantern's menu names the reason in the last line, in the Canon-style menu SET shows it.

| Magic Lantern's menu | Canon-style menu, schematic |
| --- | --- |
| ![The open list of Waveform Type in Magic Lantern's menu](img/cine/ml-list.png) | ![The open list of Type in the Canon-style menu, schematic](img/cine/menu-list.png) |

**Figure 28.** An open list: left the row `Waveform Type` in Magic Lantern's menu, right the same row in the Canon-style menu, where it is called `Type`.[^drawings]

### 14.1 Page Cine

| Magic Lantern's menu | Canon-style menu, schematic |
| --- | --- |
| ![Page Cine in Magic Lantern's menu](img/cine/ml-cine.png) | ![Page Assistance Functions in the Canon-style menu, schematic](img/cine/menu-assistance-functions.png) |

**Figure 29.** Left the page `Cine` in Magic Lantern's menu, right its first six rows as the page `Assistance Functions` in the Canon-style menu.[^drawings]

| Row | In the Canon-style menu | Values | Effect |
| --- | --- | --- | --- |
| `WFM: LCD` | the same | On, **Off** | Diagram on the rear screen |
| `WFM: VF` | the same | On, **Off** | Diagram in the viewfinder |
| `WFM Opacity Level` | the same | **Standard (60%)**, 100%, 80%, 60%, 40%, 20% | [Opacity](#112-opacity) |
| `WFM Function` | the same | **Waveform Monitor**, Vectorscope, Histogram, CIE Diagram | Which diagram |
| `Waveform Settings` | the same | | Opens 14.2 |
| `Vectorscope Settings` | the same | | Opens 14.3 |
| `Extended Settings` | the same, as the second tab | | Opens 14.4 |
| `Button and Touch` | the same, on the tab `Extended Settings` | | Opens 14.6 |
| `False Color` | the same, on the tab `Extended Settings` | | Opens 14.7 |
| `Markers` | the same, on the tab `Extended Settings` | | Opens 14.8 |
| `Open Canon-Style Menu` | | | Opens the Canon-style menu |
| `Memory Check` | | | Starts the [memory check](#the-memory-check) |

### 14.2 Waveform Settings

| Magic Lantern's menu | Canon-style menu, schematic |
| --- | --- |
| ![Page Waveform Settings in Magic Lantern's menu](img/cine/ml-waveform-settings.png) | ![Page Waveform Settings in the Canon-style menu, schematic](img/cine/menu-waveform-settings.png) |

**Figure 30.** Page `Waveform Settings`: left in Magic Lantern's menu, right in the Canon-style menu.[^drawings]

| Row | In the Canon-style menu | Values | Effect |
| --- | --- | --- | --- |
| `Waveform Size` | `Size: LCD/VF` | **Normal**, 2x, Fullscreen | [Size](#111-size-and-position) on both displays |
| `Waveform Position` | `Position` | **Right**, Left | Gray with Fullscreen |
| `Waveform Type` | `Type` | **Line**, Line+Spot, Select Line, RGB, YPbPr | Waveform, waveform with [spot](#9-spot), of [one line](#35-select-line), [parade](#4-rgb-parade-and-ypbpr) |
| `Waveform Gain` | `Gain` | **1x**, 2x, 4x | [Range shown](#113-gain-and-y-position-of-the-waveform) |
| `Vertical Scale for HDR` | the same | **IRE**, PQ/HLG | Scale of an HDR picture in percent or in [nits](#36-scale-in-nits-for-hdr) |
| `Y Position` | the same | **0%**, 15%, 30%, 45%, 50%, 60%, 75% | Lowest level shown. Gray with 1x |
| `Select Line` | the same | a number, at the start the middle | The [line of the picture](#35-select-line), and how many there are. Gray with the other types. In the Canon-style menu it opens [14.11](#1411-numbers) |
| `Waveform Scale` | `Scale` | **On**, Off | Lines and numbers |

For the histogram only size and position of this page act.

### 14.3 Vectorscope Settings

| Magic Lantern's menu | Canon-style menu, schematic |
| --- | --- |
| ![Page Vectorscope Settings in Magic Lantern's menu](img/cine/ml-vectorscope-settings.png) | ![Page Vectorscope Settings in the Canon-style menu, schematic](img/cine/menu-vectorscope-settings.png) |

**Figure 31.** Page `Vectorscope Settings`: left in Magic Lantern's menu, right in the Canon-style menu.[^drawings]

| Row | In the Canon-style menu | Values | Effect |
| --- | --- | --- | --- |
| `Vectorscope Size` | `Size: LCD/VF` | **Normal**, 2x, Fullscreen | [Size](#111-size-and-position) on both displays. Gray with Gain 4x |
| `Vectorscope Position` | `Position` | **Right**, Left | Gray with Fullscreen |
| `Vectorscope Type` | `Type` | **Normal**, Spot | Without or with [spot](#9-spot) |
| `Vectorscope Gain` | `Gain` | **1x**, 2x, 4x | [Enlarges the center](#114-gain-of-the-vectorscope). 4x only with Size Normal |
| `Vectorscope Scale` | `Scale` | **On**, Off | Cross and boxes. For the CIE diagram the axes |

For the CIE diagram size, position and scale of this page act.

### 14.4 Extended Settings

| Magic Lantern's menu | Canon-style menu, schematic |
| --- | --- |
| ![Page Extended Settings in Magic Lantern's menu](img/cine/ml-extended-settings.png) | ![Page Extended Settings in the Canon-style menu, schematic](img/cine/menu-extended-settings.png) |

**Figure 32.** Page `Extended Settings`: left in Magic Lantern's menu, right the tab of this name in the Canon-style menu, which has other rows.[^drawings]

| Row | In the Canon-style menu | Values | Effect |
| --- | --- | --- | --- |
| `Waveform Lines` | the same | **Off**, Zebra, Clipping, Clipping + Zebra | [Lines](#37-zebra-and-clipping-in-the-waveform) in the waveform. Gray with every other diagram |
| `Trace: Attack` | `Attack`, page `Trace and Lines` | **Normal**, High, Max | [Weak parts of the trace](#115-attack-and-persistence) |
| `Trace: Persistence` | `Persistence`, page `Trace and Lines` | **Off**, Short, Long | Fading of earlier traces |
| `Vectorscope Lines` | the same, page `Trace and Lines` | On, **Off** | Circle and [skin tone line](#5-vectorscope). In the Canon-style menu gray with every other diagram |
| `Canon Histogram` | the same | **Smart Hide**, Show | Smart Hide: hidden only where a diagram covers it, see below. Show: Canon's own setting decides |
| `Reset Position` | the same, page `Button and Touch` | | Puts all diagrams back to their side, on both displays. Gray until one was [moved](#153-moving-a-diagram) |

**Smart Hide:** Canon's histogram stands at the upper right, large or small as set in Canon's menu. It goes only while a diagram lies over it, and comes back when the diagram is switched off, made smaller or moved away. On the rear screen a waveform at `Normal` leaves both visible, at the right too; at `2x` it covers the large histogram, at `Fullscreen` the small one as well. A vectorscope is taller and at the right covers the large one at `Normal` already. In the viewfinder a diagram at the right covers the large one in every size, at the left only in `Fullscreen`. No setting of Canon's is changed.

In the Canon-style menu this tab also opens `Button and Touch`, `False Color` and `Markers`, and it has the row `Menu Color`, which stands in [14.6](#146-button-and-touch) here.

### 14.5 Trace and Lines

![Page Trace and Lines in the Canon-style menu, schematic](img/cine/menu-trace-and-lines.png)

**Figure 33.** Page `Trace and Lines`, only in the Canon-style menu.[^drawings]

This page exists only in the Canon-style menu. Its rows `Attack`, `Persistence` and `Vectorscope Lines` stand on the page [`Extended Settings`](#144-extended-settings) in Magic Lantern's menu.

### 14.6 Button and Touch

| Magic Lantern's menu | Canon-style menu, schematic |
| --- | --- |
| ![Page Button and Touch in Magic Lantern's menu](img/cine/ml-button-and-touch.png) | ![Page Button and Touch in the Canon-style menu, schematic](img/cine/menu-button-and-touch.png) |

**Figure 34.** Page `Button and Touch`: left in Magic Lantern's menu, right in the Canon-style menu.[^drawings]

| Row | In the Canon-style menu | Values | Effect |
| --- | --- | --- | --- |
| `Canon-Style Menu` | | **On**, Off | The [Canon-style menu](#23-the-canon-style-menu) in place of Battery info. |
| `Button` | the same: Off, DOF button, Magnify button, SET button | Off, **DOF Preview**, Magnify, SET | The [button](#155-viewfinder) that you hold for one second. DOF is the depth-of-field button |
| `Button Switches` | the same: WFM: All, WFM: LCD, WFM: VF, Quick Bar, False Color, Markers | WFM: LCD/VF, WFM: LCD, WFM: VF, **Quick Bar**, False Color, Markers | [What it does](#155-viewfinder): opens the [quick row](#15-quick-row), or switches the diagram, false color or all markers off and on again |
| `Tap on Scope` | the same: Normal / 2x, Normal / 2x / Fullscreen, Off | **Normal/2x**, Norm./2x/Full, Off | [Sizes](#154-tapping-a-diagram) that a tap on the diagram steps through |
| `Quick Bar` | the same | **On**, Off | The small button for the [quick row](#151-rear-screen) on the rear screen |
| `Viewfinder Hint` | the same | **On**, Off | A short hint in the viewfinder that names the button |
| `Menu Color` | the same, tab `Extended Settings` | **Cine Orange**, Red, Magenta, Blue, Purple, Yellow, Green | Color of the pages in the Canon-style menu. Visible as soon as you change the tab or open the menu again |

In the Canon-style menu this page also has `Reset Position` once a diagram was moved.

### 14.7 False Color

| Magic Lantern's menu | Canon-style menu, schematic |
| --- | --- |
| ![Page False Color in Magic Lantern's menu](img/cine/ml-false-color.png) | ![Page False Color in the Canon-style menu, schematic](img/cine/menu-false-color.png) |

**Figure 35.** Page `False Color`: left in Magic Lantern's menu, right in the Canon-style menu.[^drawings]

| Row | In the Canon-style menu | Values | Effect |
| --- | --- | --- | --- |
| `Show on` | the same | **Off**, LCD, VF, LCD+VF | Displays with [false color](#8-false-color). With Off the rows below are gray |
| `Photo mode` | | On, **Off** | Also over the live view for [photos](#81-false-color-while-taking-photos) |
| `Levels` | the same | **Auto**, Standard, Canon Log 3, HDR PQ | Levels of the picture on the display, or always the same ones |
| `Color Key` | the same | **On**, Off | Key to the colors |

### 14.8 Markers

| Magic Lantern's menu | Canon-style menu, schematic |
| --- | --- |
| ![Page Markers in Magic Lantern's menu](img/cine/ml-markers.png) | ![Page Markers in the Canon-style menu, schematic](img/cine/menu-markers.png) |

**Figure 36.** Page `Markers`: left in Magic Lantern's menu, right in the Canon-style menu.[^drawings]

| Row | In the Canon-style menu | Values | Effect |
| --- | --- | --- | --- |
| `Markers: Show on` | `Show on` | Off, LCD, VF, **LCD+VF** | Displays with [markers](#10-markers). In Magic Lantern's menu the row is gray until a marker has a color |
| `Center Marker` | the same | | Opens the page with color and type |
| `Horizontal Marker` | the same | **Off**, Yellow, Blue, Green, Red, Black, Gray, White | Level line through the center |
| `Vertical Marker` | the same | **Off**, Yellow, Blue, Green, Red, Black, Gray, White | Upright line through the center |
| `Grid Marker` | the same | **Off**, Yellow, Blue, Green, Red, Black, Gray, White | Thirds |
| `Frames and Masks` | the same | | Opens 14.9 |
| `User Marker 1` | the same, page `User Markers` | | Opens 14.10 |
| `User Marker 2` | the same, page `User Markers` | | The same for the second frame |
| `User Marker 3` | the same, page `User Markers` | | The same for the third frame |

| Magic Lantern's menu | Canon-style menu, schematic |
| --- | --- |
| ![Page Center Marker in Magic Lantern's menu](img/cine/ml-center-marker.png) | ![Page Center Marker in the Canon-style menu, schematic](img/cine/menu-center-marker.png) |

**Figure 37.** Page `Center Marker`: left in Magic Lantern's menu, right in the Canon-style menu.[^drawings]

| Row | In the Canon-style menu | Values | Effect |
| --- | --- | --- | --- |
| `Center Color` | `Center Marker` | **Off**, Yellow, Blue, Green, Red, Black, Gray, White | Color of the marker |
| `Center Type` | `Center Marker Type` | **Cross 1**, Cross 2, Dot 1, Dot 2 | [Shape](#101-lines-for-composition). Gray while the color is Off |

### 14.9 Frames and Masks

| Magic Lantern's menu | Canon-style menu, schematic |
| --- | --- |
| ![Page Frames and Masks in Magic Lantern's menu](img/cine/ml-frames-and-masks.png) | ![Page Frames and Masks in the Canon-style menu, schematic](img/cine/menu-frames-and-masks.png) |

**Figure 38.** Page `Frames and Masks`: left in Magic Lantern's menu, right in the Canon-style menu.[^drawings]

| Row | In the Canon-style menu | Values | Effect |
| --- | --- | --- | --- |
| `Aspect Marker` | the same | **Off**, Yellow, Blue, Green, Red, Black, Gray, White, Mask 100%, Mask 75%, Mask 50%, Mask 25% | Lines or mask for [another format](#102-aspect-ratios-and-masks) |
| `Marker Aspect Ratio` | the same | 4:3, 13:9, 14:9, 16:9, 1.375:1, 1.66:1, 1.75:1, 1.85:1, 1.90:1, 2.35:1, **2.39:1**, 9:16, 4:5, 2:1, 1:1, Custom | Ratio of that format |
| `Custom Ratio W` | the same | a number, **1.00** | Width of your own ratio. Gray unless the ratio is Custom |
| `Custom Ratio H` | the same | a number, **1.00** | Its height |
| `Safe Area Marker` | the same | **Off**, Yellow, Blue, Green, Red, Black, Gray, White, Mask 100%, Mask 75%, Mask 50%, Mask 25% | Frame or mask for the [safe area](#103-safe-area) |
| `Basis for Safe Area` | `Basis for Marker Safe Area` | **Whole Picture**, Aspect Marker | What the safe area is a part of |
| `Marker Safe Area %` | the same | 80% (Side Length), 88% (Side Length), 90% (Side Length), 93% (Side Length), **95% (Side Length)**, 80% (Area), 90% (Area), 92.5% (Area), 95% (Area) | How large it is |

The last row has no room for name and value in Magic Lantern's menu: only the value stands there, for example `95% (Side Length)`.

![Page with the values of Marker Aspect Ratio in the Canon-style menu, schematic](img/cine/menu-more-values.png)

**Figure 39.** A long list in the Canon-style menu has a page of its own, here for `Marker Aspect Ratio`.[^drawings]

In the Canon-style menu a list with more than eight values opens as a page with six of them. `Selected` marks the value in use, `More values` shows the next ones. SET takes a value, MENU leaves it unchanged. Magic Lantern's menu shows all values in one list.

### 14.10 User Markers

| Magic Lantern's menu, first rows | Magic Lantern's menu, last rows |
| --- | --- |
| ![First rows of the page User Marker 1 in Magic Lantern's menu](img/cine/ml-user-marker-1.png) | ![Last rows of the page User Marker 1 in Magic Lantern's menu](img/cine/ml-user-marker-1-end.png) |

**Figure 40.** Page `User Marker 1` in Magic Lantern's menu, at its beginning and scrolled to the end.[^drawings]

`User Marker 2` and `User Marker 3` have the same page. In the Canon-style menu the three frames are listed on the page `User Markers`, and each has two more pages, `Marker Size` and `Marker Position`.

| Row | In the Canon-style menu | Values | Effect |
| --- | --- | --- | --- |
| `Color` | the same | **Off**, Yellow, Blue, Green, Red, Black, Gray, White | Color of the frame |
| `Size by` | `Spec. Method`, page `Marker Size` | **Pixel**, Ref. Area & Aspect Ratio, Ref. Area & Magn. Ratio | Points, largest part of the area with the ratio, or percent of the area |
| `Width` | the same, page `Marker Size` | a number, **100**, third frame 1000 | For Pixel |
| `Height` | the same, page `Marker Size` | a number, **100**, third frame 1000 | For Pixel |
| `Magnification` | the same, page `Marker Size` | a number, **95%** | For Ref. Area & Magn. Ratio, in percent |
| `Reference Area` | the same | **Whole Picture**, User Marker 1, User Marker 2 | Area for the two ways of `Size by` with Ref. Area. Only a marker with a smaller number can be chosen; it may be Off |
| `Aspect Ratio` | the same | 4:3, 13:9, 14:9, 16:9, 1.375:1, 1.66:1, 1.75:1, 1.85:1, 1.90:1, 2.35:1, **2.39:1**, 9:16, 4:5, 2:1, 1:1, Custom | Ratio for Ref. Area & Aspect Ratio |
| `Custom Ratio W` | the same | a number, **1.00** | Width of your own ratio |
| `Custom Ratio H` | the same | a number, **1.00** | Its height |
| `Position by` | `Spec. Method`, page `Marker Position` | **Center Coordinates**, Upper-left Coordinates, Centering (Marker 1), Centering (Marker 2) | From the center of the frame, from its upper left corner, or centered on a marker with a smaller number |
| `Horizontal` | the same, page `Marker Position` | a number, **0** | From the center, to the right |
| `Vertical` | the same, page `Marker Position` | a number, **0** | From the center, upward |
| `Left Edge` | `Horizontal`, page `Marker Position` | a number, **0** | From the corner, to the right |
| `Upper Edge` | `Vertical`, page `Marker Position` | a number, **0** | From the corner, downward |

| Canon-style menu, schematic | Canon-style menu, schematic |
| --- | --- |
| ![Page User Markers in the Canon-style menu, schematic](img/cine/menu-user-markers.png) | ![Page User Marker 1 in the Canon-style menu, schematic](img/cine/menu-user-marker-1.png) |

**Figure 41.** In the Canon-style menu: left the page `User Markers`, right the page `User Marker 1` with the rows `Size` and `Position`, which open the next two pages.[^drawings]

| Canon-style menu, schematic | Canon-style menu, schematic |
| --- | --- |
| ![Page Marker Size in the Canon-style menu, schematic](img/cine/menu-marker-size.png) | ![Page Marker Position in the Canon-style menu, schematic](img/cine/menu-marker-position.png) |

**Figure 42.** In the Canon-style menu: left the page `Marker Size`, right the page `Marker Position`.[^drawings]

### 14.11 Numbers

In Magic Lantern's menu a number is changed in its own row: left and right change it, and after SET also up, down and the dials. Held down or turned quickly, most rows go in larger steps. `Width` and `Height` always change by two.

![Page Select Line with four digits in the Canon-style menu, schematic](img/cine/number-page.png)

**Figure 43.** In the Canon-style menu a number has a page of its own, here `Select Line`. The frame marks the digit that is changed.[^drawings]

All numbers in the Canon-style menu are entered on this kind of page. `Available Range` names the possible values. The ranges are the same in both menus, except that Magic Lantern's menu has `Left Edge` and `Upper Edge` for the position from the corner:

| Number | Range |
| --- | --- |
| `Select Line` | [All lines](#35-select-line) of the current movie size |
| `Custom Ratio W`, `Custom Ratio H` | 0.01 to 9.99 |
| `Width`, `Height` | 2 to 2048 and 2 to 1080, even numbers |
| `Magnification` | 50 to 150 |
| `Horizontal`, `Vertical` from the center | -1024 to 1024 and -540 to 540 |
| `Horizontal`, `Vertical` from the corner | 0 to 2048 and 0 to 1080 |

| Control in the Canon-style menu | Effect |
| --- | --- |
| Up, down, dials | Change the digit in the frame. Below 0 the number gets a minus sign |
| Left, right | Move the frame |
| SET | Goes to the next digit, or presses `OK` or `Cancel` |
| Touch | Selects a digit, presses the arrows and buttons |

In the Canon-style menu only `OK` keeps the number.

## 15. Quick row

A row of buttons over the live picture, in standby and while recording. Each button changes the same setting as the menu. `Quick Bar` on the page [`Button and Touch`](#146-button-and-touch) switches the small button that opens it.

### 15.1 Rear screen

![The open quick row on the rear screen](img/cine/quick-row.jpg)

**Figure 44.** The open quick row on the rear screen.[^scenes]

Tap the small button with the histogram at the lower edge to open the row, and X to close it. Colored buttons are on. It is there in movie mode, on the INFO pages that show anything at all.

| Button | Effect |
| --- | --- |
| `WFM Off` | No diagram on this display; the selection is kept |
| `Waveform`, `Vectorscope` | Switches the diagram on. If it is on already, a press opens its types and its gain |
| `Histogram` | Shows the [histogram](#6-histogram) |
| `CIE` | Shows the [CIE diagram](#7-cie-diagram) |
| `Marks` | [Markers](#10-markers) on or off, on this display |
| `Place Locked`, `Place Free` | Free: a finger [moves the diagram](#153-moving-a-diagram), in the viewfinder the [dials and the joystick](#155-viewfinder) |
| `< Left`, `Right >` | Puts the diagram on the other side. This and `Place` are not there without a diagram and in `Fullscreen` |
| `Size` | Next size: `Normal`, `2x`, `Fullscreen`. Not there for the vectorscope with `Gain` `4x` |
| `Gain` | Beside the types of waveform and vectorscope. Next gain: `1x`, `2x`, `4x`. For a vectorscope with a larger size only `1x` and `2x` |
| `Menu` | Opens the [Canon-style menu](#23-the-canon-style-menu), while recording the [panel](#156-panel-while-recording) |

![The types and the gain of the waveform and of the vectorscope](img/cine/quick-row-types.jpg)

**Figure 45.** The second row: **A** for the waveform, **B** for the vectorscope.[^scenes]

The waveform has `Line`, `Line +Spot`, `Select Line`, `RGB`, `YPbPr`. If `Select Line` is on already, a press on it opens the [row for the line](#152-row-for-select-line). The vectorscope has `Normal`, `Spot`, and `Lines` for the circle and the skin tone line. `Back` returns to the first row.

### 15.2 Row for Select Line

![The row that moves the line, with the orange line across the forehead and its waveform](img/cine/quick-row-line.jpg)

**Figure 46.** The row for the line, here at line 748. The orange line in the picture marks it. `Attack` is at `Max`.[^scenes]

Press `Select Line` in the row of the waveform. If this type was not on yet, the first press switches it on, and the second one opens the row.

| Button | Effect |
| --- | --- |
| `Back` | Returns to the types of the waveform |
| `Up 10`, `Up 1` | Moves the line up by 10 lines or by 1. The number becomes smaller, because it counts from the top |
| `Line` | Shows the number of the line. A press puts the line in the middle of the picture |
| `Down 1`, `Down 10` | Moves the line down by 1 line or by 10 |

- **Hold** one of the buttons `Up` or `Down`, on the rear screen with a finger, in the viewfinder with SET: after half a second the line keeps moving, at most ten steps a second. A press on the joystick moves it one step only.
- **Orange line and trace:** the orange line follows at each step, the diagram a moment later.
- **Even numbers:** in 4K `Up 1` and `Down 1` move the line by two.
- **Viewfinder:** while SET is held, the number on the button does not change. It is updated when you release SET.
- **Menu:** the row changes the same number as the [page `Select Line`](#1411-numbers). It is kept after power off.

### 15.3 Moving a diagram

On the rear screen a finger can drag a diagram to any place in the picture, in standby and while recording. A button of the quick row allows it, so a touch by accident moves nothing:

| Button | A finger on the diagram |
| --- | --- |
| `Place Locked` | Does not move it. It is always locked when the row opens |
| `Place Free`, colored | Drags it |

![A waveform over a face, and the same waveform after a finger has dragged it over the shirt](img/cine/quick-move.jpg)

**Figure 47.** **A** The waveform covers a face; the row is open and shows `Place Free`. **B** The waveform was dragged over the shirt and the row is closed. Frame and line show the old place and the way of the finger; they are not on the camera's screen.[^scenes]

1. Open the row and tap `Place Locked`. It changes to `Place Free`.
2. Put a finger on the diagram and drag it. It stays inside the picture.
3. Close the row. The diagram is locked again, and its place is kept after power off.

**Examples**

- **Interview:** drag the waveform from the face to the clothes or the background, so eyes and focus stay visible.
- **Lower third or logo:** keep the area of the graphic free, and put the diagram into a corner on the other side.
- **Two diagrams in turn:** waveform, parade and histogram share one place, vectorscope and CIE diagram another. Put the waveform at the bottom and the vectorscope at the top: each comes back to its own place when you change between them.
- **Back to the side:** tap `< Left` or `Right >`. It counts for both displays. `Reset Position` does it for all diagrams at once: in Magic Lantern's menu on the page `Extended Settings`, in the Canon-style menu on the page `Button and Touch`.

`Fullscreen` cannot be moved, so the buttons for place and side are not there. In the viewfinder you move a diagram with the [dials or the joystick](#155-viewfinder). The place there is another one: what you move on one display stays where it is on the other.

### 15.4 Tapping a diagram

A tap on the diagram can change its size, without opening the row, also while recording. Choose the sizes in `Tap on Scope` on the page [`Button and Touch`](#146-button-and-touch):

| Value | A tap changes |
| --- | --- |
| `Normal / 2x` | From `Normal` to `2x` and back. This is the start value |
| `Normal / 2x / Fullscreen` | From `Normal` to `2x`, to `Fullscreen` and back to `Normal` |
| `Off` | Nothing |

- A `Fullscreen` that was chosen in the menu always ends with a tap.
- The vectorscope with `Gain` `4x` has one size, so a tap changes nothing.
- While `Tap on Scope` is on, Canon's touch focus does not work on the area of the diagram. Set it to `Off` if you focus by touch under the diagram. Canon's own buttons on the screen work as before.
- With `Place Free` a finger that moves drags the diagram, one that does not move is a tap.

### 15.5 Viewfinder

![The quick row in the viewfinder](img/cine/quick-row-finder.jpg)

**Figure 48.** The quick row in the viewfinder. `Place Locked` is selected; the waveform and the framing lines are on.[^scenes]

| Control | Effect |
| --- | --- |
| Chosen button, held for one second | Opens and closes the row |
| Dial or joystick to the side | Moves from button to button |
| SET, or a press on the joystick | Presses the button |

The colored button is the selected one. A yellow bar marks what is on. The row closes after 8 seconds without a key. `Histogram` and `CIE` stand in the row of the vectorscope here: press `Vectorscope`, and once more if its row has not opened. The rows of the waveform and the vectorscope have no `Menu`, the first row has it. `Select Line` opens its [row for the line](#152-row-for-select-line) here too. The chosen button opens the row on the rear screen too.

**Moving the diagram:** go to `Place Locked` and press SET. The button changes to `Place Free`, and dials and joystick now move the diagram and no longer the selection:

| Control with `Place Free` | Effect |
| --- | --- |
| Main dial | Left and right |
| Other dials | Up and down |
| Joystick | Left, right, up and down. Held, it moves on |
| SET, a press on the joystick, or MENU | Ends moving: `Place Locked` again. The row stays open |

The diagram stays inside the picture. One step is 16 of the 1280 points of the display's width. After 8 seconds without a key the row closes and the diagram is locked. The viewfinder has a place of its own, apart from the one on the rear screen, and keeps it after power off; as there, waveform, parade and histogram share one place, vectorscope and CIE diagram another. `< Left` or `Right >` brings the diagram back to the side, on both displays. In `Fullscreen` and without a diagram the buttons for place and side are not there.

**Choosing the button:** `Button` on the page [`Button and Touch`](#146-button-and-touch) has `DOF button` (depth of field, the start value), `Magnify button`, `SET button` and `Off`. Choose the one that you can reach with your eye at the viewfinder. A short press keeps Canon's function, but over the live picture of a movie SET and Magnify act when you release the button, no longer when you press it. With HDMI nothing changes. In photo mode nothing changes either, unless the button switches false color or the markers, see below. In the [row for the line](#152-row-for-select-line) a held SET moves the line, so use `Back` first.

**Switching something off with the button:** `Button Switches` on the same page gives the button another task than the row. Hold it for one second and the picture is free of the tool, hold it again and the tool is back. In the table are the names in Magic Lantern's menu:

| `Button Switches` | What goes and comes back |
| --- | --- |
| `WFM: LCD/VF` | The diagram on both displays (`WFM: All` in the Canon-style menu) |
| `WFM: LCD`, `WFM: VF` | The diagram on the rear screen, or in the viewfinder |
| `False Color` | [False color](#8-false-color), on the displays it was on last. In photo mode too, if `Photo mode` is `ON` |
| `Markers` | All [markers](#10-markers) at once, on the displays they were on last. Each keeps its color. In photo mode too |

This works while recording too. The other choices of `Button Switches` are for movie mode only: in photo mode the rows `Button` and `Button Switches` are then gray in Magic Lantern's menu, as they are for `False Color` while `Photo mode` is `OFF`. If false color or the markers do not come back, a message gives the reason, for example `No marker has a color yet.`

![The hint in the viewfinder](img/cine/quick-hint.jpg)

**Figure 49.** The hint in the viewfinder, here for the depth-of-field button.[^scenes]

**Hint:** with `Button Switches` at `Quick Bar`, one second after you look into the viewfinder, a line names this button for three seconds. It appears at the first five looks after the camera was switched on. Once you have opened the row in the viewfinder, the hint stays off. `Viewfinder Hint` switches it on again.

### 15.6 Panel while recording

![The panel over the live picture, with a page and with an open list](img/cine/panel.jpg)

**Figure 50.** The panel on the rear screen: **A** the first page, **B** the list of `WFM Function`.[^scenes]

Canon opens no menu during a clip. The button `Menu` of the quick row then shows the pages of [chapter 14](#14-menu-pages) as a panel over the live picture, with the same rows and values. The panel is never in the recording.

| | Rear screen | Viewfinder |
| --- | --- | --- |
| Select a row | Tap it | Dial or joystick, then SET or a press on the joystick |
| Rows with up to three values | Each tap takes the next value | Each press takes the next value |
| Longer lists | Open. The yellow mark stands at the current value | The same |
| Previous page | `Back` | `Back`, above the first row |
| More rows | `Up`, `Dn` | Go on beyond the last row |
| Close | X | X on the first page, or the button that opens the row |

- The panel opens on the side without the diagram, so you see the effect of a change. It covers part of a larger diagram.
- A gray row shows for two seconds why it has no effect.
- `Select Line` closes the panel and opens the [row for the line](#152-row-for-select-line). User markers and typed numbers cannot be set here: choose them before the clip, or in Magic Lantern's menu.
- The panel closes by itself after 8 seconds without a touch or key.
- What you change acts at once and is written to the card after the clip.
- Camera keys and touches beside the panel keep Canon's function on the rear screen, except on a diagram that [reacts to a tap](#154-tapping-a-diagram).

## 16. Limits

### 16.1 When a tool is not available

| Situation | Behavior |
| --- | --- |
| Live picture of another size than in 4K and Full HD, for example with open gate | No waveform, parade and vectorscope, see [2.5](#25-movie-modes). Histogram and CIE diagram do not depend on the size. |
| HDR movie | No waveform, parade and vectorscope. |
| Photo mode | Magic Lantern's own waveform or vectorscope. No histogram and no CIE diagram. Markers, false color with `Photo mode` and the [diagrams in playback](#12-diagrams-in-playback) work. |
| HLG | No CIE diagram, no false color with `Auto`. |
| HDMI cable connected | No diagram, no false color. |
| Canon warns of heat | The diagram stops until the warning is over. |
| Recording buffer more than three quarters full | The diagram stops until the clip has ended: the recording goes first. |
| Magnified picture | The diagram is hidden. Markers are hidden in photo mode; a movie keeps them. |
| Quick Control, menus, messages | Diagram and false color are hidden. |
| INFO page without any display | The diagram stays, the small button of the quick row is not there. |
| Playback | Only the [selected diagram](#12-diagrams-in-playback), over a photo or a paused clip. |
| Canon's page Battery info. | Not available while `Canon-Style Menu` is on. |
| Magic Lantern's Overlay page | `Waveform` and `Vectorscope` are replaced by the page Cine. Its histogram and its false color rest in movie mode. |
| Other firmware than 1.9.0 | None of these tools. |

### 16.2 Waveform: measured by hardware, not by the processor

Over the live picture the camera's waveform unit does the counting. The alternative is that the processor counts a reduced copy of the live picture. These tools do not do that for the waveform; the comparison shows what the choice means. The load was measured on an EOS R5, which has the same waveform unit.

| | Waveform unit (these tools) | Processor |
| --- | --- | --- |
| Source | Live picture, 4096 x 2160 | Copy with 1024 x 576 |
| Values in one diagram | 8,847,360 | 147,456 |
| Columns | 512 | 512 |
| Finest step in height | 0.8 % at `1x`, 0.4 % at `2x`, 0.2 % at `4x` | 0.4 % |
| Load | No counting by the processor. It starts the unit and draws scale and lines, usually about 1 ms for one diagram. `Attack` and `Persistence`, both off by default, take 5 to 18 ms | About 14 ms for one diagram, a third of one core at 24 diagrams a second |
| Battery and heat | | Higher consumption is expected because of the load. It was not measured |

With 60 times as many values, the unit also counts small highlights and thin lines that the copy loses or averages. At `1x` the processor's diagram is sharper in height. At `2x` the unit is as fine, at `4x` twice as fine, over a half or a quarter of the range. For the finest reading of a level, use `Gain` `4x` with `Y Position`.

### 16.3 Vectorscope: measured by hardware, not by the processor

| | Waveform unit (these tools) | Processor |
| --- | --- | --- |
| Source | Live picture, 4096 x 2160 | Copy with 1024 x 576 |
| Color values in one diagram | 4,423,680 | At most 294,912 |
| Cells | 256 x 256 | 256 x 256 |
| Load | No counting by the processor | More calculation for each value than in the waveform. The time was not measured for the vectorscope alone |
| Battery and heat | | Higher consumption is expected because of the load. It was not measured |

Neither is sharper: from the same picture both gave the same diagram, cell for cell, in three live pictures compared on an EOS R5. The unit takes in 15 times as many color values, so small colored areas appear more reliably. For both, `Gain` enlarges and does not refine, and the 75 % boxes lie outside the diagram at `2x` and `4x`.

### 16.4 Histogram, CIE diagram and playback: counted by the processor

| Diagram | What is counted | How often |
| --- | --- | --- |
| Histogram of the live picture | Nothing. The processor draws the values that Canon counts for its own histogram | About 12 times a second |
| CIE diagram of the live picture | The copy of the live picture that the camera makes for the display | At least about once a second |
| All diagrams in playback | The image as it is displayed | Once for each image |

The processor works in short portions, so keys and live picture stay quick. In playback it counts at most 300 lines, spread over the picture, in about half a second. The waveform unit rests meanwhile. In playback the diagrams have the same steps in height as over the live picture, but fewer points are counted, so thin lines and very small highlights are less certain.

## 17. Troubleshooting

### 17.1 No diagram

If the whole page `Cine` is missing, see [17.5](#175-gray-rows-and-missing-entries). Otherwise check in this order:

1. Read the row `WFM: LCD` or `WFM: VF` on the page `Cine`: it names what stands in the way.
2. `WFM: LCD` or `WFM: VF` is on, for the display that you use.
3. `Memory Check` says `no change seen`. On an EOS R6 no diagram comes before that.
4. Movie mode is set, with 4K or Full HD, not HDR movie. In other sizes only the histogram and the CIE diagram work.
5. No cable is in the HDMI socket.
6. The picture is not magnified, and Quick Control and all menus are closed.
7. No heat warning is shown.
8. For the CIE diagram, HLG is off.
9. In photo mode: `WFM Function` is at `Waveform Monitor` or `Vectorscope`, Global Draw is on, and the INFO page is the one without symbols.
10. In [playback](#12-diagrams-in-playback): the clip is paused, the image is not magnified, and the INFO page is not the one with the histogram.
11. After a fault the diagram is tried again by itself, after 2 seconds, then 5, then every 10.

What the messages mean:

| Message | What to do |
| --- | --- |
| `Starts when you close the menu.` | Close the menu |
| `First run Memory Check on this page: it watches the memory.` | Run `Memory Check` once, see [2.2](#the-memory-check) |
| `The camera uses the memory of the diagrams.` | The check found the memory in use. The diagrams stay off; false color and markers work |
| `Movie mode only.` | Turn the mode dial to movies |
| `Not with this movie size.`, `Not in HDR movie.` | Choose another [movie mode](#25-movie-modes), or the histogram |
| `Not while an HDMI cable is in use.` | Take out the cable |
| `Not while the picture is magnified.`, `Something stands over the picture.` | Go back to the whole live picture |
| `Canon warns of heat: starts again when it is over.` | Let the camera cool down |
| `The recording needs the memory: back after the clip.` | Nothing. A faster card or a lower data rate avoids it |
| `Canon counts no histogram at the moment.`, `No live picture to count at the moment.` | Wait a moment, or half-press the shutter button to wake the live view |
| `Not with these colors of the movie.` | The CIE diagram has no HLG |
| `Not enough free memory.` | Switch off other modules of Magic Lantern that need much memory |
| `The camera was busy. Open and close this menu.` | As it says |
| `This movie mode leaves the unit without power.` | The camera's waveform unit does not run in this mode. Choose another one |
| `The unit did not come free: tried again.`, `The unit counts nothing: tried again.`, `Canon's display refused it: tried again.` | Wait: the next try comes by itself |
| `Canon's program is not the known one.` | The firmware is not 1.9.0, or something else has changed it |

### 17.2 The diagram disappears while recording

The recording buffer was more than three quarters full, or the camera warned of heat. The recording goes on. When the buffer was the reason, the diagram returns after the clip. At the start of a clip the diagram can be gone for a moment; it returns by itself.

A diagram can be switched on during a clip as long as `Quick Bar` is on or a `Button` is chosen. With both off, switch it on before the clip.

### 17.3 Unexpected readings

| Observation | Cause |
| --- | --- |
| The scale does not run from 0 to 100 | `Gain` is at `2x` or `4x` |
| Black is not at 0 % | Canon Log and Canon Log 3 raise it to about 7 % |
| White does not reach 100 % | Canon Log 3 can clip below it, depending on the ISO speed, and HDR PQ usually does, see [3.2](#32-scale-and-reference-levels) |
| The trace is hard to see | Raise the opacity, or set `Attack` to `High` |
| The trace of `Select Line` is weak | One line has few points. Set `Attack` to `High` or `Max` |
| No boxes in the vectorscope | `Gain` is at `2x` or `4x`, or `Scale` is off |
| No skin tone line | `Vectorscope Lines` is off |
| The numbers go up to 1000 or 10000 | `Vertical Scale for HDR` is at `PQ/HLG`: the scale is in [nits](#36-scale-in-nits-for-hdr) |
| Lines with `Z1` or `Z2`, or a whole line below the top | `Waveform Lines` is on: [zebra and clipping](#37-zebra-and-clipping-in-the-waveform) |
| The histogram is cut off at the top | A large even area. A column is full at about 3 % of all points |
| The CIE diagram follows with a delay | It is counted over several pictures, for up to about [a second](#7-cie-diagram) |
| `Spot` or `Select Line` shows the whole image | In playback both measure the whole image |

### 17.4 No false color, or colors at the wrong level

- **No colors:** `Show on` on the page [`False Color`](#147-false-color) does not include this display, or an HDMI cable is connected. In photo mode `Photo mode` has to be `ON` as well. In HLG choose `Levels` yourself.
- **Stripes over the colors:** Canon's zebra is on.
- **Wrong level:** `Levels` is not at `Auto` and does not fit the picture.

### 17.5 Gray rows and missing entries

- **The page `Cine` is not there:** the module is not switched on, see [2.1](#21-first-settings). Or the camera was not switched off normally before, for example because the battery was taken out: then Magic Lantern starts once without modules and says `Skipping module loading.` Switch the camera off and on again, and the page is back.
- SET on a gray row shows the reason. `Select Line` needs the `Type` `Select Line`. `Y Position` needs `Gain` `2x` or `4x`. The size of the vectorscope needs `Gain` `1x` or `2x`. `Position` has no effect with `Fullscreen`. `Gain`, `Attack` and `Persistence` do not act on the histogram and the CIE diagram. The numbers of a user marker depend on `Spec. Method`.
- The entry `Assistance Functions` appears a moment after a menu was opened for the first time. If it is still called Battery info., look at the row `Canon-Style Menu`: it is off, or it names the reason.
- `Reset Position` is in the list only after a diagram was moved.

### 17.6 Settings were not kept

The settings belong to Magic Lantern's settings on the card: what you change in the quick row or in the Canon-style menu is saved like a change in Magic Lantern's menu. Check whether the card is full or locked. Another card has its own settings. `Memory Check` is due again after an update of Magic Lantern or of the camera's firmware.

### 17.7 SET or Magnify reacts later

This button is chosen in `Button`. Over the live picture of a movie, and in photo mode while it switches false color or the markers, its short press acts when you release it, because the camera waits whether you [hold it](#155-viewfinder). Choose `DOF button` or `Off` to have both as before.

### 17.8 When something does not work, send this

1. **Switch the log on:** in Magic Lantern's menu, page `Debug`, set `Debug logs` to `ON`. There is one switch and no levels.
2. **Switch the camera off and on, and do the same again.** The log then also has the start of the camera.
3. **Take these files** from the card, folder `ML/LOGS`:

| File | What it says | For a public report? |
| --- | --- | --- |
| `DEBUG.LOG` | Date and time, version, modules, movie mode, lens, changed settings, then what happened. The lines with `cine` say why a diagram is not there | Yes |
| `CINETEST.TXT`, `CINELONG.TXT` | The results of the two [Cine self-tests](#18-cine-self-test) | Yes |
| `CINEMEM.TXT` | The result of the [memory check](#the-memory-check). On an EOS R6 please send it before the first diagram | Yes |
| `CRASHnn.LOG`, `FREEZEnn.LOG` | After Err 70, or when buttons and menus did not react for eight seconds. They are written with the log off too | Yes, but read the line `Built on` first: in a version that you have built yourself it has your user name and the name of your computer |
| `CRASHnn.BIN`, `FREEZEnn.BIN` | Canon's own log from the time before | **No.** It is copied as it is and can contain data of your camera and your network, such as the camera's nickname, its network address or the name of a Wi-Fi network. Only say that you have the file |

**The lines with `cine`** are written only when something changes. Each begins with the seconds since the camera was switched on, left out here. This is how it looks when a diagram comes, in an example from an EOS R5:

```
cine: Canon's functions known: diagrams yes, menu yes, playback yes; Memory Check: not needed
cine: movie, live view on, rear screen
cine: wanted: waveform (2000)
cine: change for the unit: in
cine: live view: the unit opens with it, core 1
cine: unit: open, draws, good
cine: diagram: starts or changes
cine: diagram: there
```

On an EOS R6 the first line ends with the word of the row `Memory Check`, for example `no change seen`.

When it does not come, look for these:

| Line | What it says |
| --- | --- |
| `cine: diagram: not there:` | The reason in the words of the menu, for example `Starts when you close the menu.` They are explained in [17.1](#171-no-diagram) |
| `cine: live view: unit not opened:` | The reason, then the number of the condition that was not met and the value found. These numbers help most with a camera on which no diagram comes |
| `cine: change for the unit: refused:` | The part of Canon's program that the diagrams need could not be changed |
| `cine: Canon's program is NOT the known one` | The firmware is another one, or something else has changed it |
| `cine: false color:`, `cine: markers:` | The same for these two: `good`, or the reason |
| `cine: clip: over, at most` | How full the camera's memory for the recording became, in percent. Above 75 the diagrams give way to the clip; near 100 the card was too slow, and Canon ends the clip |

The lines go on as long as the camera is on. Only when there are more than 200 in one minute, the rest of that minute is left out; after it the log says once more how everything stands.

4. **Write to it:** movie size and frame rate, Canon Log or HDR, whether an HDMI cable was connected, which tools of the page were on, and what you did just before. If a [Cine self-test](#18-cine-self-test) was not good, what you saw on the screen helps too.

[TROUBLESHOOTING](TROUBLESHOOTING.md#err-70-or-the-camera-freezes-while-using-ml) says where to send it, and what to do first when the camera does not react any more.

## 18. Cine self-test

Two tests go through the tools of the page on your camera and write down which of them work. They are for everybody who has built or installed a new version, and the quickest way to tell us how the page does on an EOS R6.

| On the page `Debug` | Time | What it does |
| --- | --- | --- |
| `Cine self-test` | about 2 minutes | The most important tools, and one clip of 10 seconds |
| `Cine self-test, long` | about 23 minutes | All diagrams, Canon's pages, both ways to the settings, playback, and five clips. The last one runs for up to 12 minutes, and SET ends it early |

**Before you start**

- [`Memory Check`](#the-memory-check) says `no change seen`, and on an EOS R6 its file has been sent.
- Set movie mode. The test keeps the movie size and the exposure that you have set, and tests only this size. The best choice is Full HD, 25p or 30p, IPB: the clips are small, and an ordinary SD card is fast enough.
- Take the HDMI cable out, charge the battery, and leave some gigabytes free on the card. Point the camera at a scene with some light and movement: in a dark picture that stands still, histogram and CIE diagram have nothing new to count.
- Keep the viewfinder free, so that the camera does not change the display.
- Switch on `Debug logs` on the same page, so that there is a [second log](#178-when-something-does-not-work-send-this).

**The test runs by itself.** Press SET on its row, put the camera down, and there is nothing more to do: it presses PLAY, MENU, INFO, REC and SET itself. The screen shows the part that runs and the time that is left. Any button that you press stops the test. Only if a button has no effect, large text asks for this one, for example `Please press PLAY once`, and waits 20 seconds. If you press REC yourself, the test ends and leaves the clip that runs to you.

If the test cannot stop a clip of its own, it says so in red: `Please press REC to stop it`. The text stays until the clip has ended, at most two minutes, and the test ends with it.

**The long clip** comes at the end of the long test. Every 20 seconds it shows another diagram, false color and markers, to see whether something changes in the course of time. The line below the picture says how far it is: `Long clip 3:20 of 12:00   SET: skip the rest`. SET ends only this clip, the test then finishes as usual. With little room on the card the clip is planned shorter, and in 4K too, because it stays below 4 GB. If the card gets full sooner than planned, the clip ends early by itself.

**The result** stands on the screen for a minute, or until you press a button:

| Result | Meaning |
| --- | --- |
| `GOOD` | No tool has failed. Some parts can still be "not checked", their number stands below |
| `NOT GOOD` | At least one part is bad; the screen shows their numbers. Bad means: the tool was asked for, nothing stood in its way, and it did not do its work, in two tries. A live picture that stands still, or settings or an INFO page that are not back at the end, count as well |
| `STOPPED` | The test ended early and found nothing bad until then: you pressed a button, the camera was too warm or reported an error, or the conditions were not there, for example movie mode or the memory check |

**Not checked** is no fault of the tool. The test could not look, and the log says why: a button had no effect, the card was too slow, no INFO page has Canon's histogram, the picture was too dark, or something was at the viewfinder.

**Slow cards:** ALL-I in 4K, with the module `alli`, writes about 60 MB in a second. If the card is slower, the camera's memory for the recording fills up. When it is three quarters full the diagrams give way, and when it is full Canon ends the clip, often after a short time. The part is then "not checked", with `Card too slow: Canon ended the clip.` That says something about the card, not about the diagrams. Choose IPB and start the test again.

| Part of the short test | What is tested |
| --- | --- |
| `Conditions` | Movie mode, memory check, a log on the card |
| `Unit opens and closes` | The camera's waveform unit opens, counts nothing unasked, and closes |
| `Waveform`, `Vectorscope` | They are drawn, and the unit counts nearly every live picture |
| `Histogram` | It is drawn by the processor |
| `False color`, `Markers` | They come and go |
| `Live view off and on` | The diagram comes back by itself |
| `Clip, 10 seconds` | Diagram, false color and markers during a clip and after it |

| Part of the long test | What is tested |
| --- | --- |
| `Conditions`, `Unit opens and closes` | As above |
| `Diagrams, all types`, `Spot, line, gain`, `Fullscreen, trace` | Every type, size, side and gain, Spot, Select Line, Attack, Persistence, lines and scale |
| `Histogram, CIE diagram`, `False color`, `Markers` | All of them, with four sets of levels and three sets of lines |
| `Playback and menu` | The diagram goes with the live picture and comes back |
| `INFO, Canon's histogram` | [Smart Hide](#144-extended-settings) on each INFO page |
| `20 stops of the live view` | The diagram comes back 20 times |
| `Canon-style menu` | It opens and closes |
| `Quick row by touch`, `Quick row, held button` | Opening, changing the diagram, moving it. SET stands in for the depth-of-field button |
| `Clip, 30 seconds`, `Clip, switched on in it` | Other diagrams during a clip, and a diagram that is switched on only then |
| `Panel in a clip`, `Held button in a clip` | Changing settings while recording |
| `Diagrams in playback` | Five diagrams over the last picture on the card |
| `Waveform off` | The chip is left alone when nothing is wanted |
| `Long clip` | Up to 12 minutes, see above |

**What the tests do not show.** Please look at these yourself:

- **Your finger:** the test hands the quick row the same signals that a finger gives. Whether the screen feels a real touch is not part of it.
- **The viewfinder:** switch on `WFM: VF` and look.
- **Your eye:** the test knows that a diagram is drawn. Whether it looks right, only you can see.
- **Photos:** false color and markers in photo mode are not tested.
- **HDMI, and all movie sizes other than the one that is set.** Set another size and start the test again.

**The logs** are on the card in `ML/LOGS`: `CINETEST.TXT` from the short test, `CINELONG.TXT` from the long one. Each part has a line with `good`, `BAD` or `not checked` and the reason. The log is saved before each part, so even after a freeze it says how far the test came. The long clip adds a line for each full minute: live pictures and diagrams counted, the longest gap, how full the camera's memory for the recording was, and the free memory. A log contains camera model, firmware, the version of Magic Lantern, numbers of the live view, of the memory and of the card, and the battery level. It has no personal data: nothing about the owner, the serial number, the lens, the time or the place. You can attach it to a report as it is.

Every start runs all parts again and replaces the log of the last time. When the card has not taken that log yet, for example because a clip runs, no new test starts and the screen says why; the log follows by itself. Your settings are put back at the end. The clips of the test stay on the card: one, or five from the long test, and one more for each part that was tried again. Delete them when you like.

## 19. Build it and try it

The module `cine` is built together with Magic Lantern for the EOS R6. As long as it is not switched on in the page `Modules`, none of these tools is there.

```
make -C platform/R6.190
```

| Option | Effect |
| --- | --- |
| `CONFIG_CINE_MENU=n` | Leaves out the [Canon-style menu](#23-the-canon-style-menu) and its rows on the page `Cine`; **Battery info.** stays. The button `Menu` of the quick row is then there only during a clip, where it opens the [panel](#156-panel-while-recording). Every setting is still in Magic Lantern's menu |
| `CONFIG_CINE_MEMORY_CHECK=n` | Leaves out the [memory check](#the-memory-check), and the diagrams do not wait for it. Not possible for the EOS R6: the build ends with an error, because no EOS R6 has shown yet what happens in this memory |
| `CONFIG_CINE_SELFTEST=n` | Leaves out both [Cine self-tests](#18-cine-self-test). `Memory Check` stays |

All of them start with `y`, so a normal build has everything. In the camera's memory the module for the EOS R6 takes 173,032 bytes with everything, 159,666 bytes without the Canon-style menu, 148,543 bytes without the Cine self-tests, and 135,761 bytes without both. After a change of an option, run `make -C modules clean` and `make -C platform/R6.190 clean` first. The files for the card are in `platform/R6.190/build/magiclantern.zip`; [INSTALL](INSTALL.md) describes how to put them on the card and the first start.

**To try it in a few minutes:**

1. Switch on `cine` in the page `Modules`, then switch the camera off and on.
2. Set movie mode, Full HD, 25p or 30p, IPB, and take the HDMI cable out.
3. Switch on `Debug logs` on the page `Debug`.
4. Run [`Memory Check`](#the-memory-check) on the page `Cine`, once: one to two minutes. Only the connection with Wi-Fi at the beginning is yours, and SET when it asks for it. Then send `CINEMEM.TXT` from `ML/LOGS`, whatever the result is, before you go on: `no change seen` is a good sign, but no proof. With any other result no diagram comes.
5. Run [`Cine self-test`](#18-cine-self-test) on the page `Debug`: about two minutes, with nothing to press.
6. Switch on `WFM: LCD` on the page `Cine`, close the menu, and tap the small button at the lower edge of the screen. Switch on `WFM: VF` and look into the viewfinder: these two the test cannot see for you.
7. Send `CINETEST.TXT` and `DEBUG.LOG` from `ML/LOGS` with your report, also when everything is good. If something is not, see [17.8](#178-when-something-does-not-work-send-this). A result from an EOS R6 is what this version needs most.

With more time, let `Cine self-test, long` run and send `CINELONG.TXT` as well.

[^scenes]: Scene: AI-generated, CC0 1.0. Diagrams and drawing: GPL-2.0-or-later.
[^drawings]: Drawing: GPL-2.0-or-later, as the rest of the project.
