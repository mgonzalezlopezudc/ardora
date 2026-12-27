# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check synthetic complex field inputs and reference predictions before replay."""
import csv
import math
from pathlib import Path


DATA = Path(__file__).resolve().parents[2] / "module" / "data"


def snapshot(name):
    with (DATA / name / "links.csv").open() as stream:
        return {int(row["frequency_hz"]): float(row["power_gain"])
                for row in csv.DictReader(stream)
                if (row["tx_id"], row["rx_id"], row["time_s"]) == ("a", "b", "5")}


def check_inputs():
    flat = snapshot("reversed-arrival")
    faded = snapshot("bpsk-bands")
    if sorted(flat) != [9440, 13600] or sorted(faded) != [9440, 11520, 13600]:
        raise ValueError("Unexpected frequency grid")
    with (DATA / "bpsk-bands" / "source.txt").open() as stream:
        rows = list(csv.DictReader(stream))
    if [int(row["frequency_hz"]) for row in rows] != sorted(faded):
        raise ValueError("Complex gain grid differs from replay")
    for row in rows:
        f = int(row["frequency_hz"])
        direct = complex(float(row["direct_real"]), float(row["direct_imag"]))
        echo = complex(float(row["echo_real"]), float(row["echo_imag"]))
        control = complex(float(row["control_echo_real"]), float(row["control_echo_imag"]))
        if control != 0:
            raise ValueError(f"{f} Hz nonzero control echo")
        for signal, expected in [(direct, 4e-5), (direct + control, 4e-5), (direct + echo, faded[f])]:
            if not math.isclose(abs(signal)**2, expected, rel_tol=1e-14):
                raise ValueError(f"{f} Hz complex gain mismatch")
    if set(flat.values()) != {4e-5}:
        raise ValueError("Single-path gain differs from zero-echo control")
    # Integrate linear power and divide by -90 dBm noise for a 1 uW source.
    for index, (left, right) in enumerate([(9440, 11520), (11520, 13600)]):
        ratio = (faded[left] + faded[right]) * 5e5
        if not math.isclose(ratio, (2, 78)[index], rel_tol=1e-14):
            raise ValueError(f"Unexpected linear SNIR {ratio}")


def check_table():
    with (DATA / "bpsk-bands" / "flat.csv").open() as stream:
        if list(csv.reader(stream)) != [["snir_db", "per"], ["0", "1"], ["10", "0.5"], ["20", "0"]]:
            raise ValueError("Unexpected synthetic curve")
    for left, right, expected in [(40, 40, 0.19897000433601875), (2, 78, 0.6226482973260365),
                                  (680 / 81, 680 / 81, 0.5379880530862067)]:
        # Invert the flat success curve into a bit success probability,
        # then account for each of the 136 bits independently.
        success = 1.0
        for snir in [left] * 68 + [right] * 68:
            success *= (math.log10(snir) / 2) ** (1 / 136)
        if abs(1 - success - expected) > 1e-13:
            raise ValueError("Band prediction disagrees with bit product")
        print(left, right, expected)


if __name__ == "__main__":
    check_inputs()
    check_table()
