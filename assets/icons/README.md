# Icons

Line icons in the style of the mockup: 24 x 24 view box, 2-unit round strokes, white
(and "-dark" black versions for light buttons). No emoji (visual identity).

- Most of them are the icons drawn in the Hurbex mockup itself (inline
  SVG), part of this project.
- The ones the mockup does not draw (star, star-full, gamepad, save, restore, trophy, medal,
  locked, sound-off, wrench, clock, note, mail, more, block, shelf, and the PlayStation symbols ps-cross, ps-circle, ps-square,
  ps-triangle) were drawn for Hurbex in the same style
  (scripts/svg_icons.py, EXTRA).

- `discord` is the logo of Discord, a trademark of Discord Inc., not covered by the licence of
  Hurbex: used only on the buttons that lead to Discord, never redrawn nor recoloured.

Licence: same as Hurbex (MIT), except that logo. They replace the Kenney "Game Icons" used before.

Made by `python scripts/svg_icons.py export scripts/svg_icons_names.txt`: each SVG is drawn 16 times
larger and scaled down to 64 x 64, saved as uncompressed 32-bit TGA (the only format the RmlUi DX11
backend reads). `python scripts/svg_icons.py sheet sheet.png` shows every icon of the mockup with
its number. The classes are in ui/styles/icons.rcss (`.i-<name>`).
