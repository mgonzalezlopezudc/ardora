"""Reject damaged exports even when a pair of archives is identical."""

from hashlib import sha1
from io import BytesIO
from pathlib import Path
import runpy
import tarfile
import tempfile
import unittest


verify = runpy.run_path(str(Path(__file__).resolve().parents[2] / "_scripts/check-reference-archive"))["verify"]


class ReferenceArchive(unittest.TestCase):
    def test_members(self):
        tree = "a" * 40
        oid = sha1(b"blob 3\0run").hexdigest()
        listing = f"100755 blob {oid}\ttool\0".encode()
        tool = ("tool", b"run", 0o775)
        marker = ("ARDORA-TREE", tree.encode(), 0o664)
        cases = [
            ([tool, marker], None),
            ([tool], "Missing"),
            ([tool, tool, marker], "repeated"),
            ([tool, ("ARDORA-TREE", b"wrong", 0o664)], "Incorrect"),
            ([("tool", b"bad", 0o775), marker], "Content differs"),
            ([("tool", b"run", 0o664), marker], "executable mode"),
            ([("../tool", b"run", 0o775), marker], "Unexpected"),
        ]
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "export.tar.gz"
            for entries, error in cases:
                with self.subTest(error=error):
                    with tarfile.open(path, "w:gz") as archive:
                        for name, data, mode in entries:
                            info = tarfile.TarInfo("ardora/" + name)
                            info.mode = mode
                            info.size = len(data)
                            archive.addfile(info, BytesIO(data))
                    if error is None:
                        self.assertEqual(verify(path, tree, listing), 1)
                    else:
                        with self.assertRaisesRegex(ValueError, error):
                            verify(path, tree, listing)
