"""Re-run the feedback fixture with alternate receiver placement and power."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
# Pair each new run with the same seed, power profile and impairment as Feedback.test.
ARMS = {"far": (3.125, True), "half": (1.5625, False), "half_far": (1.5625, True)}


def replace_once(text, before, after):
    if text.count(before) != 1:
        raise ValueError(f"Expected one fixture setting: {before}")
    return text.replace(before, after)


def fixture(watts, far):
    source = (HERE / "Feedback.test").read_text()
    source = replace_once(source, "python3 ../../analyze.py test.out",
                          'python3 -c "import os,shutil; shutil.copyfile(\'test.out\',os.environ[\'PLACEMENT_LOG\'])"')
    source = replace_once(source, "satMac.transmitPower = 3.125W", f"satMac.transmitPower = {watts}W")
    if far:
        source = replace_once(source, '${coverage=0,1} == 1 ? "^.^.vessel[2]', '${coverage=1} == 1 ? "^.^.vessel[4]')
        source = replace_once(source, "0..575", "0..287")
        source = replace_once(source, "total 576, successful 576", "total 288, successful 288")
    return source


def run(name, out, mode):
    diagnostic = name == "threshold"
    watts, far = ARMS["half" if diagnostic else name]
    out.mkdir(parents=True)
    # Keep the relative NED path and C++ includes at the depth of Feedback.test.
    with tempfile.TemporaryDirectory(dir=HERE.parent) as tmp:
        probe = Path(tmp) / "FeedbackProbe.h"
        probe.write_text(replace_once((HERE / probe.name).read_text(), "W(3.125)", f"W({watts})"))
        case = Path(tmp) / "Placement.test"
        settings = fixture(watts, far)
        if diagnostic:
            settings = replace_once(settings, "0..575", "0..3")
            settings = replace_once(settings, "total 576, successful 576", "total 4, successful 4")
            settings = replace_once(settings, "[General]",
                                    "[General]\n*.vessel[0].satRadio.sharedReceiver.receiver.snirThreshold = 3dB")
        case.write_text(settings)
        log = out / "test.out"
        with (out / "runner.log").open("w") as stream:
            subprocess.run([ROOT / "tests/run-test", case], check=True, stdout=stream, stderr=subprocess.STDOUT,
                           env=dict(os.environ, MODE=mode, PLACEMENT_LOG=str(log)))
        with log.open() as stream, (out / "trace.events").open("x") as trace:
            trace.writelines(row for row in stream if row.startswith("Feedback "))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("arm", choices=[*ARMS, "threshold"])
    parser.add_argument("output", type=Path)
    parser.add_argument("--mode", choices=["release", "debug"], default="release")
    args = parser.parse_args()
    run(args.arm, args.output.resolve(), args.mode)
