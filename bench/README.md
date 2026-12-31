# Benchmark

Checks the performance budgets (see [CONTRIBUTING.md](../CONTRIBUTING.md)) on the real window.
A budget that is not met blocks the version.

## How to run it

From the console opened by `scripts\dev.bat`:

```powershell
cmake --preset release
cmake --build --preset release
powershell -ExecutionPolicy Bypass -File bench/run.ps1 -Preset release
```

Do not touch the mouse or the keyboard while it runs (about 55 s): any input during the idle phase
draws frames and spoils the result. `-Preset debug` works too, but only the release numbers count.

Add `-Showcase` to measure with the games of the showcase instead of the 50 demo games: they have
real covers and banners (downloaded once by `hurbex.exe --showcase`), so the cover reflections and
the background behind Home are measured too. The demo games have no picture at all.

`run.ps1` starts `hurbex.exe --demo --bench --bench-out=bench/results` and prints the CSV.
`--bench` always uses the 50 demo games and `demo.db`: the real library is never touched.
The results go to `bench/results/<date>_<time>.csv` (one line per metric with its unit, its
budget and `pass` = yes / NO). This folder is not committed.

To compare the memory of two versions quickly: `--bench-short` (phases of a few seconds) and
`--bench-asleep=<seconds>` (a longer sleep: does the memory stay low?). `--view=grid`
measures the grid of Home instead of the carousel (`--view=shelf` too, once that view is switched on).

## What is measured (src/app/Bench.cpp)

| Phase | Duration | Measures |
|---|---|---|
| Start | — | `first_frame`: time between WinMain and the first frame (budget < 1 s) |
| Moving | 20 s | The carousel moves one card every 250 ms: `moving_fps`, `dropped_frames` (a frame that took 2 screen refreshes), CPU of one core |
| Settle | 2 s | Lets the last animation end (not measured) |
| Idle | 20 s | `idle_frames` (budget 0), `idle_cpu` (budget 0 %), `idle_working_set` and `idle_private_bytes` (budget ≤ 140 MiB, 90 aimed) |
| Asleep | 10 s | As during a game: `asleep_working_set` (budget ≤ 25 MiB), `asleep_private_bytes`, `asleep_cpu_one_core`, then `wake_first_frame` (time until the window is drawn again) |

## Reference numbers

Reference PC: Intel UHD Graphics 600 (Celeron N4120), 60 Hz screen, 1600 × 900. Release build,
full screen, 2026-12-30. Demo: 50 games without pictures. Showcase (`-Showcase`): real covers,
their reflections and the selected game's banner behind Home.

| Metric | Demo | Showcase | Budget | Verdict |
|---|---|---|---|---|
| First frame | 1041 ms (1815 ms cold) | 927 to 1018 ms (2230 ms cold) | < 1 s | ❌ cold, about the limit warm |
| Frames per second, moving | 59.5 (5 dropped over 20 s) | 59.5 (37 dropped) | 60 | ✅ |
| CPU while moving (one core) | 37 to 38 % (57 % before) | 35 to 41 % (51 to 53 % before) | ≤ 5 % | ❌ still open |
| Frames drawn while idle | 0 | 0 | 0 | ✅ |
| Working set, idle | 96.3 MiB | 117.9 MiB | ≤ 140 MiB (90 aimed) | ✅ |
| Private bytes, idle | 75.0 MiB | 95.3 MiB | ≤ 140 MiB | ✅ |
| Working set, asleep | 12.0 MiB | 10.0 MiB | ≤ 25 MiB | ✅ |
| Private bytes, asleep | 48.0 MiB | 37.6 MiB | — | |
| First frame after the sleep | 445 ms | 482 ms | — | |

The table is a build with the social module (`-DHURBEX_WITH_SOCIAL=ON`), as version 1.1 will be; the
demo shows the friends' column of Home. The showcase took 156.3 MiB idle just before the pictures
were freed at rest (see below).

CPU figures before 2026-12-31 (11 to 28 %) cannot be compared with these: Windows' process times
count whole ticks of 15.6 ms, and the short work of each frame mostly fell between them (the same
work was given as 10 % or 18 %). The benchmark now counts processor cycles (`QueryProcessCycleTime`).

Without the social module, 2026-12-29: 892 ms (1669 ms cold), 59.6 fps, 89.6 MiB idle (demo);
1026 ms, 59.3 fps, 152.1 MiB idle (showcase).

The rate is the screen's: 60 fps on a 60 Hz screen (vsync, `Present(1)` in the RmlUi backend).

Before, 2026-11-24 (maximized window, demo): 59.8 fps (5 dropped), CPU 11.1 %, 95.8 MiB idle.
On 2026-12-15 before the fix: 29.5 fps (demo) and 28.6 fps (showcase), see below.

The working set grows by about 9 MiB the first time every card has been shown, then stays the
same (graphics buffers kept by the driver, not a leak).

## What we learned

On a modest graphics chip, the GPU is the limit, not the CPU. At 1600 × 900, every layer that
covers the whole window costs about 2 ms per frame on the Intel UHD 600 (its memory is slow), so
the number of full-screen layers decides the frame rate. And with vsync, a frame that takes a
little more than 16.7 ms waits for the next screen refresh: the rate falls from 60 straight to 30
(frame times all at 33 ms), not to 55. Keep the GPU time of a frame well under 16.7 ms (about
13 ms on the reference PC).

Processor use while moving (2026-12-31): one thread does it all, and two thirds of its time went into
drawing. A frame of the carousel took 8.7 million cycles, now 5.2:

- a colour that changes makes RmlUi compile the whole shape again: about 11 per frame, the cards
  getting darker, 2.1 million cycles in new Direct3D buffers. Their vertices now go to one shared
  buffer of 256 KB: about 0.2. One rewritable buffer for each shape was as fast but took 8 MB more;
- each of the 158 shapes of a frame set again everything the one before had already set. Now only
  what differs is set: 2.3 → 1.6 million.

What is left: these 158 shapes, and RmlUi's update (1.9 million), more than half of it spent walking
through 2,200 elements where nothing changed, most of them in pages that are not shown.

What cost the most, measured one change at a time:

- the two layers of the banner behind Home, hidden at opacity 0 while empty: RmlUi draws an
  element even at opacity 0. 15.4 → 10.4 ms per frame (RmlUi drawing only), 29.5 → 59 fps (demo),
  2026-12-15. A layer that shows nothing is now `visibility: hidden` (not drawn at all);
- the banner itself drawn as five full-screen layers (the game's colour, a black layer under the
  banner, the banner, its shade, the vignette): 19.9 ms per frame with the final copy to the
  window, 28.6 fps (showcase). Now two: the banner, opaque, under one pre-drawn picture that dims
  it and holds the shade and the vignette (`backdrop-shade.tga`); the colour and the vignette
  hidden behind it are not drawn, and a black strip fills the window under the banner. 13.5 ms,
  59.3 fps, 2026-12-15;
- a `mask-image` on the reflection of every card (each one drawn apart, then masked, at every
  frame): 29.7 → 19.7 fps with the showcase's covers. Replaced by a reflection file per cover,
  faded in its own pixels (`CoverReflection.h`), 2026-12-15;
- a full-screen `radial-gradient` (computed for every pixel at every frame): replaced by a small
  pre-drawn picture (`assets/images/ambient-vignette.tga`);
- a blurred `box-shadow` under the selected card: replaced by a pre-drawn picture (`card-shadow.tga`);
- gradients on every carousel card: replaced by one picture (`card-glass.tga`, `card-gloss.tga`);
- MSAA in the RmlUi DX11 renderer: turned off (`NUM_MSAA_SAMPLES` in
  `third_party/rmlui_backends/RmlUi_Renderer_DX11.h`).

The glass reflection and the 3D tilt cost nothing measurable. The pictures are drawn by
`scripts/make_ui_images.py`.

Smooth edges (2026-12-29, GPU time of a frame, demo): none 10.9 ms, a one-pixel band added to the
round shapes (`SmoothEdges.h`) 11.0 ms, MSAA x4 32.7 ms (measured with the copies below still
there), 30 fps and 39 MiB more. So the band, and MSAA stays off.

The backend drew in a picture of its own, copied it into a second one, then drew that onto the
window: two more full-screen layers at every frame. The first layer is now the window itself
(`DrawOnto`): 15.2 → 10.8 ms and 12 MiB less, 2026-12-29.

Memory (2026-12-30, showcase, idle: 156 → 119 MiB):

- RmlUi keeps every picture it has drawn, so memory grew with the library. Once Home has been still
  for 1.5 s, the pictures that are neither shown nor next to the selected card are freed
  (`PictureMemory.h`, `HomeView::freePictures`);
- freeing them is not enough: Direct3D lets go of them at the next frame, and the driver then keeps
  that memory in reserve. One more frame is drawn, then `Backend::TrimGraphicsMemory` asks the driver
  for its reserve (`IDXGIDevice3::Trim`): 10 MiB of the 37;
- the stencil buffer (the mask of the round shapes) takes 4 bytes per pixel instead of 8;
- the big pictures (1600 pixels wide or more) have no smaller copies: they are never drawn small.

During a game (2026-12-30): the working set was not the whole story. With its pictures freed, Hurbex
still held 56 MB of graphics memory (Windows' counter "GPU Process Memory"), taken from the RAM on a
PC without a graphics card of its own. `Backend::CloseGraphics` closes the Direct3D device and the
window's picture: 0 MB, opened again by the first frame. The memory is emptied once more 10 s later,
after the sleep sound and the driver's last work: 1 to 2 MB of RAM during a pretend game.

Start-up (2026-12-29, about 0.45 s less): the audio device (370 ms) and the network (80 ms) are
opened by their own threads, and a drawing program of RmlUi is compiled at its first use instead of
the nine of them at start-up.

Tried without a measurable gain (2026-12-15): a third swap-chain buffer (it softens the fall to
30 fps but adds dropped frames once the frame is fast enough).

To find what costs, measure the GPU time of a frame, not the frame rate (which other programs
disturb): D3D11 timestamp queries around `context->Render()` in the backend (start them after
`Clear`: before it, the GPU waits for the screen), then remove one element at a time from the
copies of `ui/` next to `hurbex.exe` (they are read at start-up, no build needed).

## Tools for deeper analysis

Tracy https://github.com/wolfpld/tracy · Windows Performance Analyzer · RenderDoc https://renderdoc.org
