"""Run a RAM-only Nucleo test with the STM32CubeIDE GDB tools."""

import argparse
import math
from contextlib import contextmanager
from pathlib import Path
import statistics
import struct
import subprocess
import time


@contextmanager
def debug_server(server, programmer, port, log_path):
    with log_path.open("w") as log:
        process = subprocess.Popen(
            [server, "-d", "-k", "-p", str(port), "-cp", programmer.parent],
            stdout=log,
            stderr=log,
        )
        try:
            deadline = time.monotonic() + 8
            while time.monotonic() < deadline:
                if "Waiting for debugger connection" in log_path.read_text():
                    break
                if process.poll() is not None:
                    raise RuntimeError(log_path.read_text())
                time.sleep(0.1)
            else:
                raise RuntimeError(f"ST-Link GDB server did not become ready. See {log_path}")
            yield
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "demo", nargs="?", default="bringup", choices=(
            "bringup", "cooperative", "preemptive", "sleep", "benchmark",
            "workload-wheel", "workload-sorted", "workload-freertos",
            "slice-wheel", "slice-freertos",
        )
    )
    parser.add_argument("--tasks", type=int, default=4, help="workload task count")
    parser.add_argument("--time-slicing", action="store_true")
    parser.add_argument("--ide", type=Path, default=Path("/Applications/STM32CubeIDE.app"))
    parser.add_argument("--port", type=int, default=61321)
    args = parser.parse_args()

    plugins = args.ide / "Contents/Eclipse/plugins"
    server = next(plugins.glob("*/tools/bin/ST-LINK_gdbserver"))
    gdb = next(plugins.glob("*/tools/bin/arm-none-eabi-gdb"))
    programmer = next(plugins.glob("*/tools/bin/STM32_Programmer_CLI"))
    workload = args.demo.startswith("workload-")
    slice_test = args.demo.startswith("slice-")
    if args.time_slicing and not (workload or slice_test):
        parser.error("--time-slicing only applies to workload and slice demos")
    if args.tasks != 4 and (not workload or not 2 <= args.tasks <= 63):
        parser.error("--tasks accepts 2 through 63 for workload demos")
    name = args.demo if args.tasks == 4 else f"{args.demo}-{args.tasks}"
    if args.time_slicing:
        name += "-slice"
    raw_workload = Path(f"build/{name}-results.bin")
    elf = Path(f"build/{name}-ram.elf")
    binary = elf.with_suffix(".bin")
    if not elf.is_file() or not binary.is_file():
        target = "ram-demo" if args.demo == "bringup" else args.demo
        if target.startswith("workload-"):
            target = f"workload WORKLOAD_TASKS={args.tasks}"
        elif slice_test:
            target = "slice-test"
        if args.time_slicing:
            target += " TIME_SLICING=1"
        parser.error(f"Run make {target} before starting the test")

    commands = [
        f"target remote localhost:{args.port}",
        "monitor reset",
        f"restore {binary} binary 0x24000000",
        "set $sp = *(unsigned int *)0x24000000",
        "set $pc = (*(unsigned int *)0x24000004) & ~1",
        "set $xpsr = 0x01000000",
    ]
    if args.demo == "bringup":
        commands += [
            "hbreak bringup_checkpoint if bringup_error != 0 || led_transitions == 3",
            "continue",
            r'printf "SysTick interrupts: %u, LED transitions: %u, error: %u\n", ticks, led_transitions, bringup_error',
            "set $failed = (bringup_error != 0 || led_transitions != 3 || ticks != 750)",
        ]
    elif args.demo == "cooperative":
        commands += [
            "hbreak cooperative_checkpoint",
            "continue",
            r'printf "Turns: %u, task A resumes: %u, task B resumes: %u, error: %u\n", turns, resumes[0], resumes[1], cooperative_error',
            "set $failed = (cooperative_error != 0 || turns != 128 || resumes[0] != 64 || resumes[1] != 64)",
        ]

    elif args.demo == "preemptive":
        commands += [
            "hbreak preemption_checkpoint",
            "continue",
            r'printf "Preemptive wake-ups: %u, low-priority iterations: %u, error: %u\n", wakeups, low_iterations, preemption_error',
            "set $failed = (preemption_error != 0 || wakeups != 32 || low_iterations == 0)",
        ]

    elif args.demo == "sleep":
        commands += [
            "hbreak sleep_checkpoint",
            "continue",
            r'printf "Sleep checks: %u, elapsed ticks: %u %u %u %u, error: %u\n", sleep_checks, sleep_elapsed[0], sleep_elapsed[1], sleep_elapsed[2], sleep_elapsed[3], sleep_error',
            "set $failed = (sleep_error != 0 || sleep_checks != 4 || sleep_iterations == 0)",
        ]

    elif args.demo == "benchmark":
        commands += [
            "hbreak benchmark_done",
            "continue",
            r'printf "Benchmark complete: %u, error: %u\n", benchmark_complete, benchmark_error',
            "set $failed = (benchmark_complete != 1 || benchmark_error != 0)",
            "if !$failed",
            "  dump binary memory build/benchmark-results.bin &results (&results + 1)",
            "end",
        ]

    elif slice_test:
        commands += [
            "hbreak slice_checkpoint",
            "continue",
            r'printf "Worker iterations: %u %u, turns: %u %u, window: %u cycles, error: %u\n", slice_iterations[0], slice_iterations[1], slice_turns[0], slice_turns[1], slice_elapsed, slice_error',
            "set $failed = (slice_error != 0 || slice_elapsed == 0)",
        ]

    else:
        commands += [
            "hbreak workload_checkpoint",
            "continue",
            r'printf "Handoffs: %u, background jobs: %u, checksum: %u, error: %u\n", samples_captured, workload_results.total_background_jobs, workload_results.checksum, workload_error',
            "set $failed = (workload_complete != 1 || workload_error != 0 || samples_captured != sizeof(workload_results.handoff_cycles) / sizeof(workload_results.handoff_cycles[0]))",
            "if !$failed",
            f"  dump binary memory {raw_workload} &workload_results (&workload_results + 1)",
            "end",
        ]

    commands += [
        "monitor reset",
        "detach",
        "quit $failed",
    ]

    script = Path("build/ram-test.gdb")
    script.write_text("\n".join(commands) + "\n")
    with debug_server(server, programmer, args.port, Path("build/stlink.log")):
        subprocess.run([gdb, "-nx", "-batch", "-x", script, elf], timeout=20, check=True)

    if args.demo == "benchmark":
        print_benchmark(Path("build/benchmark-results.bin"))
    elif workload:
        print_workload(raw_workload)


def print_workload(path):
    words = [word for (word,) in struct.iter_unpack("<I", path.read_bytes())]
    if len(words) < 4 or len(words) % 2 != 0:
        raise ValueError("Invalid workload result size")
    samples = (len(words) - 2) // 2
    handoffs, interference = words[2:2 + samples], words[2 + samples:]
    quiet = [cycles for cycles, jobs in zip(handoffs, interference) if jobs == 0]
    for label, values in (("All", handoffs), ("No intervening worker jobs", quiet)):
        if not values:
            continue
        ordered = sorted(values)
        p99 = ordered[math.ceil(0.99 * len(ordered)) - 1]
        print(f"{label}: {len(ordered)} samples, median {statistics.median(ordered):g}, "
              f"p99 {p99}, max {ordered[-1]} cycles")


def print_benchmark(path):
    samples_per_queue = 32
    row_format = struct.Struct(f"<{2 + 2 * samples_per_queue}I")
    rows = list(row_format.iter_unpack(path.read_bytes()))
    if len(rows) != 24:
        raise ValueError("Expected 24 queue benchmark rows")

    print("sleepers,entries_before_insert,freertos_median_cycles,wheel_median_cycles")
    previous = None
    for sleepers, position, *samples in rows:
        if (sleepers, position) == previous:
            continue
        previous = (sleepers, position)
        list_median = statistics.median(samples[:samples_per_queue])
        wheel_median = statistics.median(samples[samples_per_queue:])
        print(f"{sleepers},{position},{list_median:g},{wheel_median:g}")


if __name__ == "__main__":
    main()
