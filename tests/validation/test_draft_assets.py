"""Exercise draft upload recovery without credentials or network access."""

import fcntl
import hashlib
import json
from pathlib import Path
import runpy
import subprocess
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch


run = runpy.run_path(str(Path(__file__).resolve().parents[2] / "_scripts/upload-draft-assets"))["run"]
ENDPOINT = "repos/mgonzalezlopezudc/ardora/releases/12"
URL = f"https://uploads.github.com/{ENDPOINT}/assets"


class DraftAssetsTest(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        root = Path(work.name)
        self.args = SimpleNamespace(directory=root, release_id=12, tag="v1", commit="a" * 40,
                                    check=False, min_rate=262144, max_time=900)
        self.manifest = root / "SHA256SUMS"
        self.files = {"source.tar.gz": b"source", "manual.zip": b"manual"}
        self.files["SHA256SUMS"] = "".join(f"{hashlib.sha256(data).hexdigest()}  {name}\n"
                                          for name, data in self.files.items()).encode()
        for name, data in self.files.items():
            (root / name).write_bytes(data)
        self.info = dict(id=12, draft=True, prerelease=False, tag_name="v1", target_commitish=self.args.commit,
                         upload_url=URL + "{?name,label}", assets=[])
        self.posts = []
        self.responses = []
        self.reads = 0
        self.enterContext(patch("subprocess.check_output", side_effect=self.gh))
        self.enterContext(patch("subprocess.run", side_effect=self.curl))
        self.enterContext(patch("builtins.print"))

    def asset(self, name):
        data = self.files[name]
        return dict(name=name, state="uploaded", size=len(data), digest="sha256:" + hashlib.sha256(data).hexdigest())

    def gh(self, command, timeout):
        self.assertEqual(timeout, 30)
        self.assertEqual(command[-2:], ["--hostname", "github.com"])
        if command[1:3] == ["auth", "token"]:
            return b"fake-token\n"
        self.assertEqual(command[:-2], ["gh", "api", ENDPOINT])
        self.reads += 1
        return json.dumps(self.info).encode()

    def curl(self, command, input, stdout, pass_fds):
        self.assertEqual(command[:4], ["curl", "--disable", "--request", "POST"])
        self.assertNotIn("fake-token", " ".join(command))
        self.assertEqual(input, b"Authorization: Bearer fake-token\n")
        for flag, value in [("--header", "@-"), ("--speed-limit", str(self.args.min_rate)),
                            ("--speed-time", "60"), ("--max-time", str(self.args.max_time))]:
            self.assertEqual(command[command.index(flag) + 1], value)
        path = Path(command[command.index("--upload-file") + 1])
        self.assertEqual(command[-1], URL + "?name=" + path.name)
        self.assertNotEqual(path.parent, self.args.directory)
        self.assertEqual(path.read_bytes(), self.files[path.name])
        self.assertEqual(self.reads, len(self.posts) + 1)
        self.posts.append(path.name)
        code, http, received = self.responses.pop(0) if self.responses else (0, b"201", True)
        if received:
            self.info["assets"].append(self.asset(path.name))
        return subprocess.CompletedProcess(command, code, http)

    def test_partial_draft_timeout_lost_reply_and_idempotent_rerun(self):
        self.info["assets"] = [self.asset("manual.zip")]
        self.responses = [(28, b"100", False), (52, b"100", True)]
        run(self.args)
        self.assertEqual(self.posts, ["source.tar.gz", "source.tar.gz", "SHA256SUMS"])
        self.assertEqual(self.reads, 4)
        run(self.args)
        self.args.check = True
        run(self.args)
        self.assertEqual(len(self.posts), 3)

    def test_verify_only_rejects_missing_files_without_writing(self):
        self.args.check = True
        with self.assertRaisesRegex(ValueError, "Missing draft assets"):
            run(self.args)
        self.assertFalse(self.posts)

    def test_failed_attempts_are_bounded_and_permanent_errors_stop(self):
        for code, http, count in [(28, b"000", 2), (52, b"100", 2), (0, b"503", 2), (0, b"403", 1),
                                  (0, b"422", 1), (0, b"201", 1), (60, b"000", 1)]:
            with self.subTest(code=code, http=http):
                self.posts.clear()
                self.reads = 0
                self.responses = [(code, http, False)] * 3
                with self.assertRaisesRegex(ValueError, "unconfirmed"):
                    run(self.args)
                self.assertEqual(self.posts, ["source.tar.gz"] * count)
                self.assertEqual(self.reads, count + 1)

    def test_refuses_wrong_or_published_release_before_upload(self):
        for field, value in [("id", 1), ("tag_name", "v2"), ("draft", False), ("prerelease", True),
                             ("target_commitish", "b" * 40), ("upload_url", URL.replace("github.com", "example.org"))]:
            with self.subTest(field=field), patch.dict(self.info, {field: value}), self.assertRaises(ValueError):
                run(self.args)
        self.assertFalse(self.posts)

    def test_conflicting_or_incomplete_assets_are_never_overwritten(self):
        asset = self.asset("manual.zip")
        for remote in [[asset, asset], [dict(asset, name="unknown")], [dict(asset, state="starter")],
                       [dict(asset, size=1)], [dict(asset, digest="sha256:wrong")], [dict(asset, digest=None)]]:
            self.info["assets"] = remote
            with self.subTest(remote=remote), self.assertRaises(ValueError):
                run(self.args)
        self.assertFalse(self.posts)

    def test_rechecks_draft_and_prior_assets_after_each_attempt(self):
        for change in [dict(draft=False), dict(assets=[]), dict(assets=[dict(self.asset("source.tar.gz"), size=0)])]:
            with self.subTest(change=change), patch.dict(self.info, assets=[self.asset("manual.zip")]):
                self.posts.clear()
                self.reads = 0
                def change_remote(*args, **kwargs):
                    result = self.curl(*args, **kwargs)
                    self.info.update(change)
                    return result
                with patch("subprocess.run", side_effect=change_remote), self.assertRaises(ValueError):
                    run(self.args)
                self.assertEqual(self.posts, ["source.tar.gz"])

    def test_bad_manifest_or_local_file_stops_before_network(self):
        original = self.manifest.read_bytes()
        for data in [b"", b"bad\n", original * 2, original.replace(b"manual.zip", b"../manual.zip"),
                     original.replace(b"manual.zip", b"SHA256SUMS"), original.replace(b"manual.zip", b"missing")]:
            self.manifest.write_bytes(data)
            with self.subTest(data=data), self.assertRaises(ValueError):
                run(self.args)
        self.manifest.write_bytes(original)
        (self.args.directory / "manual.zip").write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "Checksum mismatch"):
            run(self.args)
        self.assertEqual(self.reads, 0)
        self.assertFalse(self.posts)

    def test_same_manifest_cannot_have_two_uploaders(self):
        with self.manifest.open("rb") as owner:
            fcntl.flock(owner, fcntl.LOCK_EX)
            with self.assertRaisesRegex(ValueError, "already holds"):
                run(self.args)
        self.assertEqual(self.reads, 0)
