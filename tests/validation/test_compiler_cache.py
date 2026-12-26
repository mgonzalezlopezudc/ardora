"""Check the compiler archives selected for upload and manual pruning."""
import os
from pathlib import Path
import runpy
import subprocess
import tempfile
import unittest


SCRIPTS = Path(__file__).resolve().parents[2] / "_scripts"
snapshot = runpy.run_path(str(SCRIPTS / "ci-retain-probes"))["snapshot"]
snapshot_group = runpy.run_path(str(SCRIPTS / "ci-prune-probes"))["snapshot_group"]


class CompilerCacheTest(unittest.TestCase):
    def test_worktree_paths_expand_in_each_build_directory(self):
        with tempfile.TemporaryDirectory() as directory:
            probe = Path(directory).resolve()
            result = subprocess.run(
                [SCRIPTS / "with-worktree-cache", "make", "-s", "-C", probe, "-f", "-"],
                env=dict(os.environ, CFLAGS_EXTRA="-DEXTRA", CCACHE_BASEDIR="/other"),
                input="all:\n\t@echo '$(CCACHE_BASEDIR)'\n\t@echo '$(CFLAGS_EXTRA)'\n",
                capture_output=True, text=True, check=True)
            self.assertEqual(result.stdout.splitlines(),
                             [str(SCRIPTS.parent), f"-DEXTRA -fdebug-prefix-map={probe}=."])

    def test_accumulated_changes_and_warm_replay(self):
        with tempfile.TemporaryDirectory() as directory:
            store = Path(directory)
            (store / "result").write_bytes(b"object")
            for changes in range(1, 6):
                # Only one object is new. The rest were restored from the
                # incremental archive and are now in the local cache too.
                stats = dict(local_storage_miss=changes, cache_miss=1, remote_storage_error=0)
                self.assertEqual(snapshot(stats, store), "incremental" if changes < 5 else "compact")
                self.assertEqual(snapshot(stats, store, exact=True), "incremental")
            self.assertEqual(snapshot(dict(local_storage_miss=4, cache_miss=0), store), "none")
            self.assertEqual(snapshot(dict(local_storage_miss=0, cache_miss=0), store, exact=True), "none")

    def test_fall_back_to_compact_for_missing_oversized_or_failed_store(self):
        stats = dict(local_storage_miss=1, cache_miss=1, remote_storage_error=0)
        with tempfile.TemporaryDirectory() as directory:
            store = Path(directory) / "incremental"
            self.assertEqual(snapshot(stats, store), "compact")
            store.mkdir()
            with (store / "result").open("wb") as stream:
                stream.truncate(16 * 1024 * 1024)
            self.assertEqual(snapshot(stats, store), "incremental")
            self.assertEqual(snapshot(dict(stats, remote_storage_error=1), store), "compact")
            (store / "another").write_bytes(b"x")
            self.assertEqual(snapshot(stats, store), "compact")
            self.assertEqual(snapshot(stats, store, exact=True), "none")

    def test_pruning_separates_batches_and_complete_snapshots(self):
        base = "ccache-v1-ubuntu24-X64-debug-omnet-inet-full-ardora-20261129.29.1-compact-" + "a" * 64
        first = f"ccache-v1-incremental-full-debug-1-{base}-123-1"
        second = first.replace("debug-1-", "debug-2-")
        newer = first.replace("a" * 64, "b" * 64).replace("-123-1", "-345-2")
        groups = [snapshot_group(key) for key in (base, first, second)]
        self.assertNotIn(None, groups)
        self.assertEqual(len(set(groups)), 3)
        self.assertEqual(snapshot_group(newer), snapshot_group(first))
        self.assertEqual(snapshot_group(base.replace("compact-", "")), snapshot_group(base))
        self.assertIsNone(snapshot_group(first.removesuffix("-123-1")))
        self.assertIsNone(snapshot_group(base + "-123-1"))
        self.assertIsNone(snapshot_group("ccache-v1-ubuntu24-X64-debug-dependencies-20261129.29.1"))
