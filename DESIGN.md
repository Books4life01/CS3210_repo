# MiniLab Design

## Scheduler

`SCHED_OTHER` uses three priority queues. Queue 0 is highest priority and has
a 2-tick CPU quantum, queue 1 has a 4-tick quantum, and queue 2 has an 8-tick
quantum. The scheduler scans from the highest queue to the lowest and selects
runnable processes in process-table order within each queue.

The requested priority determines the starting queue: priority 0 starts in
queue 2, priorities 1–15 start in queue 1, and priorities 16 or greater start
in queue 0. When a process blocks and wakes, it gets a responsive turn in
queue 1, except a priority-16-or-higher process wakes in queue 0. If a
process uses its queue quantum, it is demoted one queue, down to queue 2.
Runnable processes waiting for four ticks are promoted one queue, up to queue
0, regardless of their starting queue. This aging gives even priority-0
processes a chance to move ahead when they have waited.

Timer interrupts make the running process yield. The policy does not interrupt
a running process immediately when another process becomes runnable or has a
higher priority; the change affects subsequent scheduling decisions. Short
quanta at the higher queues and wakeup promotion aim to improve responsiveness,
while demotion and aging balance CPU-bound work and prevent indefinite
starvation.

## Implementation

The process table stores the requested priority, current queue, CPU ticks
consumed in that queue, and runnable wait ticks. These fields are initialized
for new processes. The scheduler state and process state changes are protected
by `ptable.lock`; timer-based aging also takes this lock. The process quantum
is accumulated across dispatches and reset when it expires, when a process
sleeps, or when its scheduling settings change.

`setscheduler()` accepts only `SCHED_OTHER` and non-negative priorities. It
allows the caller to update itself or a direct child, and rejects unrelated,
invalid, or non-live process targets without changing their settings. A
successful request updates the priority and starting queue and clears the
quantum and wait counters.

## Evaluation

The supplied public mixed workload was used; no additional workloads were
created. In the latest local run reported after the aging change, the output
was:

| Metric | Result (ticks) |
| --- | ---: |
| Makespan | 2195 |
| Mean batch job completion time | 1123.4 |
| Latency-sensitive p90 completion time | 1457 |
| Maximum launch lateness | 36 |

The workload also printed total runtime of 2240 ticks. The previous local run
reported a 2279-tick makespan, 1118.8-tick mean batch completion time,
1881-tick latency p90, and 53-tick maximum launch lateness. These local runs
suggest that the latest aging change improved latency p90 and launch lateness
while leaving batch completion time nearly unchanged. They are individual
local results, not FIFO comparisons or official autograder results.

The last reported autograder run before the latest aging change passed
Workloads 2–6 and failed Workload 1. The updated aging policy has not yet been
evaluated by the autograder, so a passing result is not established.

The supplied workload script defaults to one virtual CPU and a Debug build.
The exact command and any overrides for the latest recorded local run were
not included with its output; confirm these settings before treating the run
as a reproducible measurement.

The main tradeoff is that priority is mapped to only three starting levels,
and priority-based queue selection can delay lower queues until aging raises
their service. Wakeup promotion also favors I/O-bound processes, potentially
at the expense of CPU-bound jobs.

## LLM use log

| Tool | Model name or version | What I used it for | What I used or left out, and how I checked it |
| --- | --- | --- | --- |
| Copilot SDK in VS Code | mai-code-2-flash | Discussed MLFQ design and implemented scheduler metadata, queue selection, wakeup handling, priority validation, and syscall wiring. | Used the three-queue policy and syscall changes. Reviewed the code and diff; the attempted native build could not use the existing container-generated CMake cache, and no successful build was run by the assistant. |
| Copilot SDK in VS Code | gpt-6-luna | Reviewed autograder results, corrected quantum accounting, and changed aging so all waiting runnable processes can be promoted. | Kept the general aging change rather than workload-specific behavior. `git diff --check` passed; the user then ran the local public workload and supplied the metrics above. The updated code has not been rechecked by the autograder. |

## Other resources

The project `README.md` supplied the scheduler requirements, workload
instructions, and FIFO-relative autograder thresholds. The repository's
`scripts/workload.sh` and `scripts/stats.py` describe the public workload's
default run settings and metric calculations.
