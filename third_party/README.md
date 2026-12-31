# Third-party code copied into the repository

| Folder | Origin | Version | Licence |
|---|---|---|---|
| `rmlui_backends/` | https://github.com/mikke89/RmlUi (folder Backends) | 6.3 | MIT (`LICENSE.txt`) |

Hurbex changes in this copy, each marked with a "Hurbex" comment:
- the interface size setting (`SetInterfaceScale` in `RmlUi_Backend.h`);
- no MSAA (`NUM_MSAA_SAMPLES` = 1 in `RmlUi_Renderer_DX11.h`); round edges are smoothed by `SmoothEdges.h`
  (`CompileGeometry` in `RmlUi_Renderer_DX11.cpp`);
- small pictures, letters and icons have their own drawing programs (`shader_frag_small_picture`, `shader_frag_text`);
- everything is drawn straight onto the window, without two full-screen copies (`RenderLayerStack::DrawOnto`);
- a drawing program is compiled at its first use (`EnsureProgram`);
- a picture never continues with its opposite side at its borders (sampler `CLAMP`), so RCSS `repeat` does not work;
- the window opens maximized, black until the first frame, with a minimum size and Hurbex's own icon (`RmlUi_Backend_Win32_DX11.cpp`);
- a picture file is closed once read by stb_image (`LoadTexture` in `RmlUi_Backend_Win32_DX11.cpp`): the official
  backend kept every picture shown open until the end, so it could not be deleted or replaced meanwhile.

The other libraries (RmlUi, FreeType, SQLite, yyjson, miniaudio, stb, Catch2) are **not** copied:
vcpkg downloads and builds them at the first build, at the versions pinned by `builtin-baseline`
in `vcpkg.json`.
