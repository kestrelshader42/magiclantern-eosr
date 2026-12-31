Cine
====

Exposure and framing tools for movies, in one page of the menu: Cine.

- Waveform (Line, RGB, YPbPr) and vectorscope, counted by the camera's
  own chip on every picture, on the screen and in the viewfinder.
- Histogram and CIE diagram, drawn by the processor.
- False color: the picture is painted by exposure.
- Markers: center, grid, aspect ratio, safe area, frames of your own.
- The diagrams also in playback.

For the EOS R6 with firmware 1.9.0. Switching the module off in the menu
Modules takes effect with the next start of the camera.

Without this menu
-----------------

- Canon's menu, tab Setup: Battery info. becomes Assistance Functions,
  with the same settings. Cine > Button and Touch > Canon-Style Menu:
  OFF brings Battery info. back.
- Quick row: touch the small symbol over the live picture, or hold the
  depth-of-field button for a second.
- In a clip: Menu in the quick row opens the settings as a panel.
- Cine > Button and Touch > Button Switches: the held button switches
  the diagram, false color or the markers off and on.

Self-test
---------

Debug > Cine self-test: the most important tools and a clip of 10 s,
about 2 minutes. Debug > Cine self-test, long: all diagrams, playback,
menus, quick row and five clips, about 23 minutes. SET skips the last.

Movie mode, then nothing to do after SET: they press the camera's
buttons themselves. Any button stops them. "Not checked" is no fault:
a button did nothing, the card was too slow, or something was at the
viewfinder. Results: ML/LOGS/CINETEST.TXT and CINELONG.TXT

Memory Check, and a report
--------------------------

On the EOS R6 the diagrams wait for Cine > Memory Check, 1 to 2 minutes.
Only its beginning is for you: Canon's menu opens, connect with Wi-Fi
there, come back, and press SET when it asks whether it was connected.
"No change seen" is what this camera showed in Wi-Fi, playback and a clip,
no proof that Canon never uses that memory.

For a report about a fault: switch Debug > Debug logs on, do it once
more, and send ML/LOGS/DEBUG.LOG. Its lines "cine:" say which diagram
was wanted, what the camera answered, and why nothing came.

For developers: ARCHITECTURE.md

:Author: kestrelshader42
:License: GPL
:Summary: Waveform, vectorscope and more for movies
