"""Regression checks for the public skill. No network or personal state required."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SKILL = ROOT / "imgui-craft"
SCRIPT = SKILL / "scripts/craft.py"


class HelperTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.project = self.root / "sample project"
        self.project.mkdir()
        state = str(self.root / "state")
        self.env = dict(os.environ, LOCALAPPDATA=state, XDG_STATE_HOME=state)

    def cli(self, *args, status=0):
        proc = subprocess.run(
            [sys.executable, "-X", "utf8", str(SCRIPT), *args],
            cwd=self.project, env=self.env, capture_output=True, encoding="utf-8"
        )
        self.assertEqual(proc.returncode, status, proc.stdout + proc.stderr)
        return proc.stdout + proc.stderr

    def put(self, name, content="example"):
        path = self.project / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content, encoding="utf-8")
        return path

    def save(self, *args, status=0):
        return self.cli("save", "--goal", "Keep HUD visible", "--keep", "Spacing",
                        "--stack", "C++17 DX11", "--done", "Found frame",
                        "--test", "Initial check passed", "--next", "Resize",
                        *args, status=status)

    def test_scoped_guide(self):
        result = self.cli("guide", "hud", "Watermark")
        self.assertIn("## Watermark", result)
        self.assertNotIn("## Observers", result)
        self.assertLess(len(result), (SKILL / "references/hud.md").stat().st_size)

    def test_resume_cycle_and_task_isolation(self):
        self.assertIn("No checkpoint", self.cli("show"))
        for path in ("a.cpp", "b.cpp", "c.cpp", "d.cpp"):
            self.put(path)
        self.save("--edge", "a.cpp#frame|FPS|b.cpp#meter",
                  "--edge", "b.cpp#meter|calls|c.cpp#text",
                  "--edge", "c.cpp#text|updates|a.cpp#frame",
                  "--edge", "d.cpp#theme|reads|d.cpp#color")
        self.assertIn("No checkpoint", self.cli("show", "--task", "other"))
        links = self.cli("show", "--at", "FPS", "--hops", "3", "--links-only")
        self.assertEqual(len(links.splitlines()), 3)
        self.assertEqual(links.count("FPS"), 1)
        self.assertNotIn("d.cpp", links)
        self.assertNotIn("Keep HUD visible", links)
        self.assertFalse(list(self.project.glob("**/*.json")))

    def test_changed_inputs_require_review(self):
        old = self.put("panel.cpp")
        self.put("build.txt")
        self.save("--edge", "panel.cpp#draw|uses|panel.cpp#color", "--watch", "build.txt")
        old.rename(self.project / "menu.cpp")
        self.put("build.txt", "release")
        stale = self.cli("show")
        for marker in ("STALE", "panel.cpp", "build.txt", "historical test"):
            self.assertIn(marker, stale)
        self.cli("step", "--next", "Finish", status=2)
        self.cli("step", "--reviewed", "--rename", "panel.cpp", "menu.cpp",
                 "--test", "Resize passed")
        updated = self.cli("show")
        self.assertIn("menu.cpp#draw", updated)
        self.assertNotIn("STALE", updated)

    def test_invalid_paths_do_not_replace_notes(self):
        self.put("panel.cpp")
        (self.root / "outside.txt").write_text("outside", encoding="utf-8")
        self.save("--watch", "panel.cpp")
        self.save("--watch", "../outside.txt", status=2)
        self.assertIn("watch: panel.cpp", self.cli("show", "--all"))

    def test_port_split_and_target_drift(self):
        self.put("old/font.txt")
        self.put("new/font.txt")
        self.put("old/view.cpp")
        self.put("new/View.java")
        self.put("new/State.java")
        self.assertIn("Mapped 1/2", self.cli("inventory", "old", "new", "map.json"))
        self.cli("mark", "map.json", "view.cpp", "--as", "ported", "--to",
                 "View.java", "--to", "State.java", "--why", "Checked state and view")
        self.assertIn("Mapped 2/2", self.cli("audit", "map.json"))
        self.put("new/State.java", "edited")
        self.assertIn("target missing or changed", self.cli("audit", "map.json", "--sync", status=1))

    def test_sync_and_retire(self):
        first = self.put("old/a")
        self.put("new/a")
        self.cli("inventory", "old", "new", "map.json")
        self.put("old/b")
        self.put("new/b")
        self.assertIn("source added", self.cli("audit", "map.json", status=1))
        self.assertIn("Mapped 2/2", self.cli("audit", "map.json", "--sync"))
        self.cli("mark", "map.json", "a", "--as", "retired", "--why", "Moved", status=2)
        first.unlink()
        self.assertIn("source removed", self.cli("audit", "map.json", status=1))
        self.cli("mark", "map.json", "a", "--as", "retired", "--why", "Moved")
        self.assertIn("Mapped 1/1", self.cli("audit", "map.json"))
        self.assertTrue((self.project / "new/a").exists())
        self.put("old/a")
        self.assertIn("source returned", self.cli("audit", "map.json", status=1))


class PackageTests(unittest.TestCase):
    def test_portable_guide_is_current(self):
        subprocess.run([sys.executable, str(ROOT / "tools/build_guide.py"), "--check"],
                       cwd=ROOT, check=True)

    def test_document_links(self):
        docs = [ROOT / "README.md", ROOT / "README.ru.md", ROOT / "examples/silt/README.md"]
        docs.extend(SKILL.rglob("*.md"))
        docs.extend((ROOT / "prompts").glob("*.md"))
        for page in docs:
            prose = re.sub(r"```.*?```", "", page.read_text(encoding="utf-8"), flags=re.S)
            for link in re.findall(r"\]\(([^)]+)\)", prose):
                if link.startswith(("https://", "#")):
                    continue
                target = (page.parent / link.split("#", 1)[0]).resolve()
                with self.subTest(page=page.name, link=link):
                    self.assertIn(ROOT, target.parents)
                    self.assertTrue(target.exists())


if __name__ == "__main__":
    unittest.main()
