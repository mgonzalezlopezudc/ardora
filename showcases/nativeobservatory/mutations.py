#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Exercise replay rejection and loss semantics without changing the saved run."""
import argparse
import csv
from pathlib import Path
import tempfile

from check import FIELDS, decode, read_sites, require, verify


def rejected(function, *args):
    try:
        function(*args)
    except ValueError:
        return
    raise RuntimeError(f"{function.__name__} accepted a damaged input")


def test(out):
    verify(out)
    rows = read_sites(out / "sites.csv")
    with tempfile.TemporaryDirectory() as work:
        path = Path(work) / "sites.csv"

        def write(records):
            with path.open("w", newline="") as stream:
                writer = csv.DictWriter(stream, fieldnames=FIELDS)
                writer.writeheader()
                writer.writerows(records)

        write(rows[:-1])
        rejected(read_sites, path)
        write([rows[1], *rows[1:]])
        rejected(read_sites, path)
        for key, value in (("gateway", "2"), ("vehicle", "8"), ("fix_error_m", "nan"),
                           ("collected_s", ""), ("offloaded_s", "90.428516168"),
                           ("delivered_s", "nan"), ("wire_hex", rows[1]["wire_hex"]),
                           ("wire_hex", rows[0]["wire_hex"][:-2])):
            write([{**rows[0], key: value}, *rows[1:]])
            rejected(read_sites, path)

        # A replay can mask a failed stage and all subsequent stages while
        # preserving the offer. Keep the remaining measured times unchanged.
        for start in (4, 5, 6):
            masked = {**rows[0], **dict.fromkeys(FIELDS[start:7], "")}
            write([masked, *rows[1:]])
            replay = read_sites(path)
            require(replay == [masked, *rows[1:]], "loss shifted an identity or recovered a delivery")

    trace = (out / "Fleet.log").read_text()
    delivery = next(line for line in trace.splitlines() if line.startswith("CONTACT deliver "))
    rejected(decode, "Fleet", trace.replace(delivery + "\n", ""))
    rejected(decode, "Fleet", trace + delivery + "\n")
    rejected(decode, "Fleet", trace.replace(delivery, delivery[:-1] + "2"))
    rejected(decode, "Fleet", trace.replace("CONTACT range 1 ", "CONTACT range 2 ", 1))
    print("Rejected 10 invalid inventories and 4 trace mutations. Preserved three loss masks.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    test(parser.parse_args().output)
