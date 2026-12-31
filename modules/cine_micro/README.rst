cine_micro
==========

A test: does the waveform unit of the camera's own chip work on the EOS R6 1.9.0?

One row in the menu, page Overlay, below Waveform: HW Waveform (cine micro).
On, and the waveform stands on the left side of the live picture for movies,
as long as you like. It comes back by itself after a menu, playback or photo
mode. Off gives the memory back. The row is Off after each start.

- Log: ML/LOGS/CINEWAVE.TXT. The first opening ends with GOOD, BAD or
  NOT CHECKED, then there is one line a minute.

How to run it
-------------

- Modules page: cine_mic.mo ON, and cine OFF if it is there. Restart.
- Movie mode, Full HD, 24p to 30p, no HDMI cable, RAW video and
  open gate off. With one of these two on it only watches the memory.
- Page Overlay: HW Waveform (cine micro) ON, close the menu. The waveform
  is there at once. In the first seconds after a start it takes a little
  longer, and the screen says so.
- It needs 3 free patches. If there are fewer, the row says so.
- Switch the row OFF, close the menu, wait a minute: then the log is
  complete.

:Author: kestrelshader42
:License: GPL
:Summary: Test: a waveform from the camera's own chip
