"""Worker limits for independent ARDORA fixtures and simulation cases."""

import argparse
import os
import sys
from pathlib import Path


def physical_cores(cpus, root):
    """Count each package/core pair once, even with multiple hardware threads."""
    cores = set()
    for cpu in cpus:
        topology = root / f"cpu{cpu}" / "topology"
        package = int((topology / "physical_package_id").read_text())
        core = int((topology / "core_id").read_text())
        if package < 0 or core < 0:
            return 1
        cores.add((package, core))
    return max(1, len(cores))


def inactive_cache(group):
    """Estimate clean inactive file cache. Missing counters earn no credit."""
    try:
        stats = {key: int(value) for key, value in
                 (line.split() for line in (group / "memory.stat").read_text().splitlines())}
        # LRU list sizes and file accounting need not agree. Use the smaller
        # estimate and conservatively discount mapped and pending I/O pages.
        inactive = min(stats["inactive_file"], stats["file"] - stats["shmem"])
        return max(0, inactive - stats["file_dirty"] - stats["file_writeback"] - stats["file_mapped"])
    except (OSError, KeyError, ValueError):
        return 0


def resource_limits(proc, cgroup):
    # One GiB of available memory per worker is a scheduling heuristic. Probe
    # compilation and individual studies can require more.
    gib = 1024 ** 3
    try:
        for line in (proc / "meminfo").read_text().splitlines():
            if line.startswith("MemAvailable:"):
                yield "host memory", int(line.split()[1]) * 1024 // gib
                break
    except (OSError, ValueError, IndexError):
        pass

    # The cgroup v2 mount itself can carry limits in a container. On a host
    # each ancestor between the mount and our own group can also impose one.
    group = cgroup
    try:
        for line in (proc / "self/cgroup").read_text().splitlines():
            if line.startswith("0::/"):
                relative = Path(line[4:].lstrip("/"))
                if ".." not in relative.parts:
                    group /= relative
                break
    except OSError:
        pass
    while True:
        try:
            quota, period = (group / "cpu.max").read_text().split()
            if quota != "max" and int(period) > 0:
                yield f"CPU quota ({group.name})", int(quota) // int(period)
        except (OSError, ValueError):
            pass
        try:
            limit = (group / "memory.max").read_text().strip()
            if limit != "max":
                current = int((group / "memory.current").read_text())
                cache = min(current, inactive_cache(group))
                available = int(limit) - current + cache
                yield f"memory ({group.name}, {cache // 2**20} MiB cache credit)", available // gib
        except (OSError, ValueError):
            pass
        if group == cgroup:
            break
        group = group.parent


def report_jobs(count, reason):
    if os.environ.get("ARDORA_JOBS_VERBOSE") == "1":
        print(f"ARDORA jobs={count} ({reason})", file=sys.stderr)
    return count


def automatic_jobs():
    try:
        cores = physical_cores(os.sched_getaffinity(0), Path("/sys/devices/system/cpu"))
    except (AttributeError, OSError, ValueError):
        return report_jobs(1, "unknown CPU topology")
    limits = [("physical cores", cores), *resource_limits(Path("/proc"), Path("/sys/fs/cgroup"))]
    count = max(1, min(value for _, value in limits))
    return report_jobs(count, ", ".join(f"{name}={value}" for name, value in limits))


def add_jobs(parser, *, short=False):
    """Let argparse convert the environment default only if the CLI omits it."""
    def jobs(value):
        if value == "auto":
            return automatic_jobs()
        if not value.isdecimal() or int(value) < 1:
            raise argparse.ArgumentTypeError("jobs must be positive or 'auto' (check ARDORA_JOBS)")
        return report_jobs(int(value), "explicit worker count")

    options = ("-j", "--jobs") if short else ("--jobs",)
    parser.add_argument(*options, type=jobs, default=os.environ.get("ARDORA_JOBS", "auto"),
                        metavar="N|auto", help="worker limit (default ARDORA_JOBS or available physical cores)")


def make_options():
    """Choose compilation slots for private builds without overriding a parent Make."""
    value = os.environ.get("ARDORA_BUILD_JOBS")
    if value is None:
        for flag in os.environ.get("MAKEFLAGS", "").split():
            if flag.startswith(("-j", "--jobs=", "--jobserver-")) or flag == "--jobs":
                return []
        value = "auto"
    if value == "auto":
        return [f"-j{automatic_jobs()}"]
    if not value.isdecimal() or int(value) < 1:
        raise SystemExit("ARDORA_BUILD_JOBS must be positive or 'auto'")
    return [f"-j{int(value)}"]


if __name__ == "__main__":
    if sys.argv[1:2] != ["make"]:
        raise SystemExit("usage: ardora_jobs.py make [MAKE_OPTIONS...]")
    os.execvp("make", ["make", *make_options(), *sys.argv[2:]])
