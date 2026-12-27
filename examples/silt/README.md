# SILT

A small Windows application built with C++17 and Dear ImGui. It renders a procedural wave field, three surface treatments and independent HUD widgets. The app reads its own frame and input only. Settings last until you quit.

![SILT with the glass material selected](preview.png)

## Build on Windows

Use CMake 3.16 or later, Ninja, a MinGW-w64 C++17 toolchain and a local checkout of [Dear ImGui v1.91.9b](https://github.com/ocornut/imgui/tree/v1.91.9b). The demo uses Windows Segoe UI and Segoe MDL2 Assets fonts. The build does not download dependencies.

Run the commands below in PowerShell from the ImAI repository root. If you have the matching ImGui checkout, skip the first command and use its directory for `IMGUI_DIR`.

```powershell
git clone --depth 1 --branch v1.91.9b https://github.com/ocornut/imgui.git ../imgui-1.91.9b
cmake -S examples/silt -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DIMGUI_DIR=../imgui-1.91.9b"
cmake --build build
cmake -E chdir build ctest --output-on-failure
.\build\SILT.exe
```

The example targets this specific ImGui tag because the Windows host adapts the input queue to logical coordinates. When porting it, check the installed version before using its internal types. Dear ImGui is maintained separately under its [own license](https://github.com/ocornut/imgui/blob/v1.91.9b/LICENSE.txt).

## Controls

| Key or action | Effect |
| --- | --- |
| Insert | Toggle the menu. Press again mid-transition to reverse it. |
| 1 / 2 / 3 | Choose matte, glass or satin. |
| P | Pause or resume the wave field. |
| F1 / F2 / F3 / F4 | Toggle the watermark, shortcut list, sample viewers or particles. |
| Shortcuts | Select a field, then press a letter, digit or function key. Esc cancels and Delete clears it. |
| Quality | Switch between automatic, full and economy detail. The panel also controls motion. |
| Mini HUD | Switch to a small transparent snapshot. Drag the widgets to move it. Select Open SILT or press Esc in that window to return. |

The main window measures its own frame rate. The snapshot does not run a live scene, so it omits FPS. Sample viewer names are fictional. Mini HUD uses an ordinary topmost Windows layer and may be hidden by exclusive fullscreen applications.

## Renderer and test options

Direct3D 11 is the default. Run `SILT.exe --gl3` or `SILT.exe --gl2` for the two OpenGL backend paths on a compatible desktop context. Use `--clean` to start without extra widgets. OpenGL driver support varies.

- [HUD and motion checks](src/hud_checks.cpp) exercise 1,200 layout combinations, reduced motion, mid-transition reversals and quality thresholds.
- [Input checks](src/checks.inl) replay real ImGui events against the example and verify changes, conflicts and recovery from the compact window. CTest runs the Windows paths on a graphical desktop with Direct3D 11 or WARP.
- For a reproducible screenshot, run `.\build\SILT.exe --check --preview` from the repository root after building. The app writes `build/frame.bmp`. The preview hides the unmeasured FPS field.
- For a CPU timing sample, run `.\build\SILT.exe --check --bench`. The output in `build/cpu.csv` covers UI construction from NewFrame through Render. GPU work and presentation time are outside that measurement.

## Where to look

[main.cpp](src/main.cpp) owns the window and render loop. [interface.inl](src/interface.inl) connects settings, key assignment and the scene. [compact.inl](src/compact.inl) handles the transparent snapshot. All three reusable headers come from [imgui-craft/assets](../../imgui-craft/assets/).

[Back to ImAI](../../README.md)
