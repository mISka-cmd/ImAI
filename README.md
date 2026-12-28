# ImAI · ImGui Craft

An agent skill for designing, matching and porting **Dear ImGui** menus and overlays.

[Read the skill](imgui-craft/SKILL.md) · [Short prompt](https://raw.githubusercontent.com/mISka-cmd/ImAI/main/prompts/lite.md) · [Full guide](prompts/portable.md) · [Download ZIP](https://github.com/mISka-cmd/ImAI/archive/refs/heads/main.zip) · [Russian guide](README.ru.md)

> **For agents.** Follow the user’s task. The examples below are illustrative. If the goal is missing, ask what to change. If a link fails, say so and request only missing essentials. Edit only the requested target. For a prompt edit, change only the text. Avoid unsolicited files, demos or features.
>
> Read images in context. Borrow only the requested trait. Turn visible faults into general checks. Copy only on request. Notice the even row spacing, aligned values and clear selection in SILT. Keep the project's palette and features unless asked to change them. Check for duplicate actions, clipped translations and an unreachable last row in the actual UI.

[![SILT, a Dear ImGui wave editor with a glass panel, shortcut list and sample viewers](examples/silt/preview.png)](examples/silt/README.md)

*Captured from [SILT](examples/silt/README.md), the included C++17 example. The waveform, controls and HUD are drawn by the app. The viewer names are sample data.*

## Try it

**In Codex**, download the repository and copy the entire [imgui-craft](imgui-craft/) folder into your project's `.agents/skills/` directory. The resulting path should be `.agents/skills/imgui-craft/SKILL.md`. For personal use across projects, put the folder in `~/.agents/skills/` instead. See [OpenAI's skill guide](https://learn.chatgpt.com/docs/build-skills) for discovery and setup.

Open your project and give the agent a concrete change.

```text
$imgui-craft Match the attached settings window at 900 × 560.
Keep the spacing and labels. Change only the accent to olive.
Use our existing renderer. Compare the result at 100% and 150% scale.
List any interactions you had to infer from the screenshot.
```

**In ChatGPT, Gemini or DeepSeek**, share the [plain text prompt](https://raw.githubusercontent.com/mISka-cmd/ImAI/main/prompts/lite.md) with your task. If the chat cannot open links, paste the [text](prompts/lite.md). Include the relevant source or images. The [single-file guide](prompts/portable.md) is available when you need more detail. A model needs project access and build tools to make and verify changes itself.

## Pick the task

| Goal | What the skill covers |
| --- | --- |
| [Design a new menu](imgui-craft/references/composition.md) | Choose a layout from the real content, preserve the requested palette and check the smallest supported window. |
| [Match a reference](imgui-craft/references/fidelity.md) | Align landmarks, text baselines, controls and colors. Check focus, dragging, long presses and numeric input separately. |
| [Port a project](imgui-craft/references/bindings.md) | Track each source file, port state and input semantics, and verify target APIs. Includes C++ and Java examples. |
| [Add a HUD](imgui-craft/references/hud.md) | Draw only the requested watermark, shortcut list or viewers. Keep passive indicators visible when settings close. |
| [Animate a panel](imgui-craft/references/motion.md) | Reverse smoothly mid-transition, finish the exit and respect reduced motion. |
| [Investigate dropped frames](imgui-craft/references/performance.md) | Measure the same workload before and after a change. Separate UI timing from rendering and presentation. |

A screenshot can establish visible geometry. It cannot reveal source files, exact key handling or off-screen states. For a full port, supply the source tree and target build configuration.

## Read less on the next pass

The [optional Python helper](imgui-craft/scripts/craft.py) uses the standard library on Python 3.9+. Run these examples from the repository root.

```sh
python imgui-craft/scripts/craft.py guide hud Watermark
python imgui-craft/scripts/craft.py show
python imgui-craft/scripts/craft.py show --at FPS --hops 2 --links-only
```

The first command prints a single reference section. The others read a saved project checkpoint and follow nearby links. A fresh project starts with no checkpoint. The agent records verified links at milestones using [save and step](imgui-craft/references/trace.md). Changes to linked files flag previous checks for review.

Checkpoints live under the user's local state directory, outside the project. The [port map](imgui-craft/references/fidelity.md) is a separate JSON file at a path you choose. The helper makes no network requests. Review notes before sharing them with another model. A chat without filesystem access needs the latest note pasted in.

## Code and checks

The instructions work on their own. The optional [C++ headers](imgui-craft/assets/) cover HUD drawing, reversible animation and adaptive quality. The [SILT example](examples/silt/README.md) includes Windows sources, Direct3D 11 and OpenGL backends, plus geometry and input checks.

Run the helper tests from the repository root.

```sh
python -m unittest discover -s tests -v
```
