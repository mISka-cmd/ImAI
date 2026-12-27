"""Build the English, single-file chat guide from the skill and C++ examples."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
SKILL = ROOT / "imgui-craft"
OUTPUT = ROOT / "prompts/portable.md"


def inline_links(text):
    def replace(match):
        name = Path(match.group(2)).name
        return f"{match.group(1)} ({name})"

    return re.sub(r"\[([^\]]+)\]\(([^)]*?\.(?:md|hpp))\)", replace, text)


def for_chat(path):
    body = path.read_text(encoding="utf-8")
    if path.name == "trace.md":
        first = body.index("From the same project root")
        last = body.index("## Follow one connection")
        body = (body[:first] +
                "Use the latest note for this task. Check the current request, changed files "
                "and next symbol. Retain unaffected work and discard stale checks. "
                "A new chat needs a supplied note.\n\n" + body[last:])
        body = body.split("Otherwise the optional local")[0].rstrip()
        body += (" Keep only the next relevant links in view. Review the note before sharing. "
                 "The repository also includes an optional local checkpoint tool.\n")
    if path.name == "fidelity.md":
        first = body.index("For a small or text-only job")
        last = body.index("Coverage alone")
        body = (body[:first] +
                "Record unchanged, adapted, replaced, excluded and blocked files separately. "
                "Reconcile against the current source tree. Add new paths, recheck changed ones "
                "and explain removals. Keep unaffected mappings and verify target paths.\n\n"
                + body[last:])
    return inline_links(body)


def render():
    entry = (SKILL / "SKILL.md").read_text(encoding="utf-8")
    refs = re.findall(r"\((references/[^)]+\.md)\)", entry)
    if sorted(refs) != sorted("references/" + p.name for p in (SKILL / "references").glob("*.md")):
        raise ValueError("Each guide needs one entry in SKILL.md")
    entry = entry[:entry.index(" For example, run `python")] + "\n\n" + entry[entry.index("- On resuming"):]
    sections = [inline_links(entry).rstrip(),
                "Use the guide names below to find only the relevant material. "
                "Three optional C++17 headers follow the guides."]
    for name in refs:
        path = SKILL / name
        sections.append("---\n\n" + path.name + "\n\n" + for_chat(path).strip())
    for path in sorted((SKILL / "assets").glob("*.hpp")):
        sections.append("## " + path.name + "\n\n```cpp\n" + path.read_text(encoding="utf-8").rstrip() + "\n```")
    return "\n\n".join(sections) + "\n"


if __name__ == "__main__":
    text = render()
    if sys.argv[1:] == ["--check"]:
        if OUTPUT.read_text(encoding="utf-8") != text:
            sys.exit("Refresh the portable guide with python tools/build_guide.py")
    elif not sys.argv[1:]:
        OUTPUT.write_bytes(text.encode("utf-8"))
    else:
        sys.exit("Usage: python tools/build_guide.py [--check]")
