#!/usr/bin/env python3
"""Local regression tests with fake provider responses and disposable Git repos."""
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("agent_pipeline", Path(__file__).with_name("agent_pipeline.py"))
p = importlib.util.module_from_spec(spec)
spec.loader.exec_module(p)

class GuardTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.old = os.getcwd()
        os.chdir(self.temp.name)
        self.env = patch.dict(os.environ, {
            "ALLOW_CODE": "false", "GITHUB_OUTPUT": str(Path(self.temp.name).parent / ("test-output-" + Path(self.temp.name).name)),
            "GEMINI_MODEL": "test-gemini", "ASTRA_MODEL": "test-astra", "CLAUDE_MODEL": "test-claude",
            "GEMINI_API_KEY": "fake", "OPENAI_API_KEY": "fake", "ANTHROPIC_API_KEY": "fake"})
        self.env.start()
        self.addCleanup(self.env.stop)
        self.addCleanup(self.temp.cleanup)
        self.addCleanup(os.chdir, self.old)
        self.addCleanup(lambda: Path(os.environ["GITHUB_OUTPUT"]).unlink(missing_ok=True))
        self.git("init", "-q")
        self.git("config", "user.name", "Test")
        self.git("config", "user.email", "test@example.invalid")
        for f, data in {"AGENTS.md": "rules\n", "README.md": "readme\n",
                        "docs/architecture.md": "architecture\n", "docs/note.md": "old\n",
                        "drone-os/source.cpp": "int old;\n", "tests/test.cpp": "test\n"}.items():
            target = Path(f)
            target.parent.mkdir(exist_ok=True, parents=True)
            target.write_text(data)
        self.git("add", ".")
        self.git("commit", "-qm", "base")
        self.base = self.git("rev-parse", "HEAD").decode().strip()
        self.m = {"task": "Correct note", "files": ["docs/note.md"], "context": [], "public_research": ""}
        self.c = {"edits": [{"path": "docs/note.md", "content": "new\n"}], "summary": "Corrected"}
        self.set_manifest()
        os.environ["BASE_SHA"] = self.base

    def git(self, *args):
        return subprocess.check_output(["git", *args], stderr=subprocess.DEVNULL)

    def set_manifest(self):
        os.environ["ISSUE_BODY"] = json.dumps(self.m)

    def reject(self, fn, *args, **kwargs):
        with self.assertRaises(p.Reject):
            fn(*args, **kwargs)

    def test_normal(self):
        self.assertEqual(p.base(), self.base)
        m = p.manifest()
        self.assertEqual(p.context(m)["docs/note.md"], "old\n")
        tree = p.apply(self.c, m)
        self.assertEqual(tree, self.git("write-tree").decode().strip())
        self.assertEqual(self.git("show", ":docs/note.md"), b"new\n")
        self.assertEqual(self.git("show", "HEAD:docs/note.md"), b"old\n")

    def test_protected_paths(self):
        for path in (".github/workflows/ci.yml", ".github/a\tb.yml", "docs/a\nb.md",
                     "docs/../README.md", "/docs/note.md", "docs/.mcp.json",
                     "docs/.claude/settings.json", "docs/AGENTS.md", "docs/agent-pipeline.md",
                     "docs/architecture.md", "docs/Makefile", "tests/test.cpp",
                     "drone-os/tests/guard.cpp", "docs/unknown.json", "docs/a//b.md",
                     "docs/é.md", "docs/./x.md"):
            with self.subTest(path=path):
                self.reject(p.path_ok, path, edit=True, allow_code=True)

    def test_code_default_disabled(self):
        self.m["files"] = ["drone-os/source.cpp"]
        self.set_manifest()
        self.reject(p.manifest)
        os.environ["ALLOW_CODE"] = "true"
        self.assertEqual(p.manifest()["files"], self.m["files"])

    def test_owner_scope_and_duplicates(self):
        self.c["edits"][0]["path"] = "docs/other.md"
        self.reject(p.validate_candidate, self.c, self.m)
        self.c["edits"][0]["path"] = "docs/note.md"
        self.m["files"].append("docs/other.md")
        self.c["edits"].append(self.c["edits"][0].copy())
        self.reject(p.validate_candidate, self.c, self.m)

    def test_missing_context(self):
        self.m["context"] = ["docs/nope.md"]
        self.reject(p.context, self.m)

    def test_invalid_json(self):
        self.reject(p.parse, '{"x": 1, "x":2}')
        self.reject(p.parse, '{"x":NaN}')
        self.m["unexpected"] = True
        self.set_manifest()
        self.reject(p.manifest)

    def test_noop_noncanonical_oversized(self):
        for content in ("", "  \n", "old\n", "no newline", "bad\r\n", "x\x00\n", "a" * 25_000 + "\n"):
            with self.subTest(content=content[:15]):
                self.c["edits"][0]["content"] = content
                self.reject(p.validate_candidate, self.c, self.m)

    def test_new_file(self):
        self.m["files"] = ["docs/new/sub.md"]
        self.c["edits"][0]["path"] = self.m["files"][0]
        p.apply(self.c, self.m)
        self.assertEqual(self.git("show", ":docs/new/sub.md"), b"new\n")

    def test_symlink_parent(self):
        Path("docs/link").symlink_to("..")
        self.git("add", ".")
        self.git("commit", "-qm", "symlink")
        self.m["files"] = ["docs/link/note.md"]
        self.c["edits"][0]["path"] = self.m["files"][0]
        self.reject(p.apply, self.c, self.m)

    def test_tracked_symlink(self):
        Path("docs/link.md").symlink_to("note.md")
        self.git("add", ".")
        self.git("commit", "-qm", "symlink")
        self.reject(p.tracked, "docs/link.md")

    def test_dirty_checkout(self):
        Path("docs/note.md").write_text("untrusted\n")
        self.reject(p.apply, self.c, self.m)

    def test_artifact_integrity(self):
        f = Path("artifact.json")
        digest = p.write_file(f, self.c, p.MAX_CANDIDATE)
        self.assertEqual(p.load_file(f, digest, p.MAX_CANDIDATE), self.c)
        f.write_bytes(f.read_bytes() + b" ")
        self.reject(p.load_file, f, digest, p.MAX_CANDIDATE)
        self.reject(p.load_file, f, "bad", p.MAX_CANDIDATE)

    def test_wrong_base(self):
        os.environ["BASE_SHA"] = "0" * 40
        self.reject(p.base)

    def test_bad_verdict(self):
        for v in ("pass\nother=evil", "PASS", None, ["pass"]):
            self.reject(p.validate_audit, {"verdict": v, "report": "text"})
        self.reject(p.validate_audit, {"verdict": "pass", "report": " "})

    def test_output_restrictions(self):
        self.reject(p.output, verdict="pass\nother=evil")
        p.output(verdict="changes")
        self.assertIn("verdict=changes\n", Path(os.environ["GITHUB_OUTPUT"]).read_text())

    def test_no_research_without_opt_in(self):
        with patch.object(p, "api") as api:
            self.assertIn("no external research", p.research(self.m)["notes"])
            api.assert_not_called()

    def test_gemini_only_public_question(self):
        self.m["public_research"] = "public question"
        response = {"candidates": [{"finishReason": "STOP", "content": {"parts": [{"text": "notes"}]}}]}
        with patch.object(p, "api", return_value=response) as api:
            self.assertEqual(p.research(self.m)["notes"], "notes")
            payload = api.call_args.args[2]
            self.assertEqual(payload["contents"][0]["parts"][0]["text"], "public question")
            self.assertNotIn(self.m["task"], json.dumps(payload))
        with patch.object(p, "api", return_value={"candidates": []}):
            self.reject(p.research, self.m)

    def test_openai_structured_output(self):
        answer = {"status": "completed", "output": [{"type": "message",
                  "content": [{"type": "output_text", "text": json.dumps(self.c)}]}]}
        with patch.object(p, "api", return_value=answer) as api:
            self.assertEqual(p.propose(self.m, {"notes": ""}), self.c)
            body = api.call_args.args[2]
            self.assertNotIn("tools", body)
            self.assertFalse(body["store"])
            self.assertEqual(body["max_output_tokens"], 16384)
        answer["status"] = "incomplete"
        with patch.object(p, "api", return_value=answer):
            self.reject(p.propose, self.m, {})

    def test_claude_test_failure_overrides_pass(self):
        answer = {"stop_reason": "end_turn", "content": [{"type": "text",
                  "text": '{"verdict":"pass","report":"a report"}'}]}
        with patch.object(p, "api", return_value=answer) as api:
            self.assertEqual(p.audit(self.m, self.c, {}, [], "failure")["verdict"], "changes")
            self.assertEqual(p.audit(self.m, self.c, {}, [], "success")["verdict"], "pass")
            self.assertNotIn("tools", api.call_args.args[2])
        answer["stop_reason"] = "max_tokens"
        with patch.object(p, "api", return_value=answer):
            self.reject(p.audit, self.m, self.c, {}, [], "success")

    def test_model_name_cannot_redirect(self):
        os.environ["GEMINI_MODEL"] = "x/y?redirect=https://other.example"
        self.reject(p.model, "GEMINI_MODEL")

if __name__ == "__main__":
    unittest.main()
