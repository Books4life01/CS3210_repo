# Scheduling MiniLab

At this point in the course, you've built up your foundational knowledge in Operating Systems.
In this MiniLab, you'll build on Lab 3 to design your own scheduling policy, `SCHED_OTHER`.

Different workloads have different goals. This lab has two kinds of jobs:

1. Latency-sensitive jobs: measured by the 90th percentile latency job completion time.
2. Batch jobs: measured by the mean batch job completion time (JCT).

In both cases, lower is better. Batch jobs still need to make progress, so don't starve them!

We won't give you the workloads the autograder runs, but they will feature a mix of these two kinds of jobs. Consider writing your own workloads to test your scheduler before submitting.

For this MiniLab, we're adding a new "teammate" to the mix: you may use any LLM you like to help you design, implement, debug, and evaluate your scheduler. However, you have a limited number of autograder submissions (see [Submission](#submission)), so test thoroughly locally before you submit.

You'll also submit a final design document in a separate Gradescope assignment. Use `DESIGN.md` as your template.

This MiniLab also features extra credit (see [Grading and Extra Credit](#grading-and-extra-credit)) and a leaderboard (can you beat the TAs and instructor?). Your grade will not be affected by your position on the leaderboard.

This MiniLab will be done INDIVIDUALLY (besides your AI tool). NO PARTNERS!!!

## Logistics

You need Git, Bash, and Docker. On Windows, use WSL with Docker. From the
repository root on your host:

```bash
sh ./scripts/docker.sh --pull
sh ./scripts/docker.sh
```

Inside Docker, the repository is mounted at `/xv6`. Build and launch xv6:

```bash
cd /xv6
mkdir -p build
cd build
cmake .. -DCMAKE_BUILD_TYPE=Debug
make
./xv6-qemu
```

Exit QEMU with Ctrl-a, release both keys, then press x. Type `exit` at the
container prompt to leave Docker.

## Background

The starter uses round robin to give runnable processes turns on the CPU.
`scheduler()` in `kernel/src/proc.c` selects the next process. Timer interrupts
in `kernel/src/trap.c` call `yield()` so another process can run.

A short job may have to wait behind several long jobs before it gets enough
CPU time to finish. A job that wakes up after I/O may need only a brief turn
before it blocks again. Think about how your scheduler should handle these jobs
while still making progress on long-running work.

## Specification details

Replace round-robin process selection with your own `SCHED_OTHER` policy.
You may choose your selection rule, time slices, and preemption behavior. Your
scheduler must do the following.

- Allow runnable processes to make progress. Workloads that starve processes
  can time out.
- Preserve xv6's process behavior, locking, and context-switch rules. A
  process must never run on two CPUs at once.
- Use priorities as described below. Do not base decisions on program names,
  PIDs, or the supplied task sequence.

### setscheduler

```c
int setscheduler(int pid, int policy, int priority);
```

- `pid` identifies the caller or one of its direct children. Requests for
  unrelated processes or invalid targets must fail.
- `policy` must be `SCHED_OTHER`, defined in `include/sched.h`.
- `priority` must be non-negative. Larger values express a higher requested
  priority. Explain how you honor this while allowing other processes to make
  progress.

Return `0` on success and `-1` for invalid arguments, an invalid target, or
an unauthorized request. A failed request must leave the settings unchanged.
New processes default to `SCHED_OTHER` with priority `0`. Successful changes
must affect subsequent scheduling decisions, including any preemption
required by your design.

The user stub and syscall number are provided. Follow the TODOs in
`kernel/src/syscall.c`, `kernel/src/sysproc.c`, and `kernel/src/proc.c`
to connect the syscall to your implementation.

### Permitted files

Keep your changes within these files and helper-file patterns.

- `kernel/src/proc.c`, `kernel/include/proc.h`, and `kernel/src/trap.c`
- `kernel/src/sched*.c` and `kernel/include/sched*.h`
- `include/sched.h` and `kernel/Sources.cmake`
- `kernel/include/defs.h` and `include/syscall.h`
- `kernel/src/syscall.c` and `kernel/src/sysproc.c`
- `user/include/user.h` and `user/asm/usys.S`
- `DESIGN.md` and `model.txt`

Add new kernel helper sources to `kernel/Sources.cmake`. Leave the supplied
workload, benchmarks, timing code, and test scripts as provided.

## General advice and hints

- Think through what happens when a process blocks, wakes up, or changes
  priority. Which process should run next in each case?
- Test `setscheduler()` on the caller, a direct child, and an unrelated
  process. Try invalid arguments and check that a failed request leaves the
  process's settings unchanged.

## Test Case

From `/xv6` inside Docker, check that your kernel builds and boots.

```bash
sh ./scripts/correctness.sh
```

Once your scheduler and `setscheduler()` are working, run the public workload.

```bash
sh ./scripts/workload.sh --headless
```

The public workload runs 64 jobs, including matrix multiplication,
compression, and programs that sleep or communicate through pipes. The
benchmarks report their completion times from userspace. The script prints a
summary with the mean batch job completion time and the 90th percentile latency
job completion time, and saves the output to `build/workload-OTHER.log`.

Job completion time is measured from the job's scheduled arrival until it
finishes. When comparing schedulers, use the same build configuration and CPU
count and repeat your runs. Report your results in `DESIGN.md`.

Consider testing a different mix of latency-sensitive and batch jobs or
varying when jobs arrive.

## Submission

### Code submission

Before packaging your code, fill out `model.txt` at the repository root with
the AI models you used. Put each model name on its own line and include only
the model names. Leave out headings, bullets, and commentary. A file listing
two models looks like this.

```text
GPT-6.2 (Sol)
Claude Sonnet 5.5
```

The leaderboard displays the models from your ranked submission.

Run this command from the repository root and upload the resulting
`submission.zip` to the Gradescope code assignment.

```bash
sh ./scripts/submit.sh
```

You may make **at most five official code submissions**. Your best passing
code submission received before the deadline will be used.

### Final design document

The final design document is required. Use `DESIGN.md` as your template and
upload your completed document to the separate Gradescope assignment for the
final design document. Upload it there even if it is included in your code
archive.

Explain how your scheduler works, why you made your design choices, and what
you learned from testing it. Include your measurements and any limitations
you found. State whether you created any new workloads. If you did, describe
each workload, why you designed it, what you measured, and what the results
showed about your scheduler.

**Important:** The final design document should be a reasonable length.

If you use an LLM, record the tool and model name, what it helped you with,
and how you verified the suggestions you kept. You can share the note in
`DESIGN.md` with your coding agent so it can help keep the log. Review the
entries before you submit.

## Grading and Extra Credit

The autograder evaluates correctness and performance across additional
workloads. A submission is valid if it builds and boots, changes only permitted
files, and allows runnable processes to make progress. A crash, timeout, or
incorrect result makes a submission invalid.

The autograder uses **FIFO (first-in, first-out)** as its baseline. Each
metric is compared with FIFO on the same workload. Each workload runs three
times, and the metrics are averaged. A workload passes if a valid submission
meets all of the following thresholds on it.

| Metric | Passing threshold |
| --- | --- |
| Latency-sensitive jobs: 90th percentile (p90) completion time | At most 0.80× FIFO |
| Batch jobs: average completion time | At most 1.50× FIFO |
| Latency-sensitive jobs: slowest completion time | At most 1.25× FIFO |
| All jobs: average completion time, with higher-priority jobs counting more (when jobs have mixed priorities) | At most 1.30× FIFO |
| Lowest-priority jobs: slowest completion time (when jobs have mixed priorities) | At most 1.30× FIFO |

The p90 is the main target. The other checks make sure no job is starved,
even when the averages look fine.

A **passing code submission** passes every autograder workload.

Completing this MiniLab (i.e., making at least one passing code submission)
earns you full credit for the S-Lab. You'll also
receive a 1.50% bonus toward your final course grade if you do both of the
following:

1. Make at least one passing code submission.
2. Submit your [final design document](#final-design-document) (again!) to its separate
   Gradescope assignment.

### Leaderboard
The leaderboard can be found here: [https://github.gatech.edu/pages/cs3210-fall2026/course/leaderboard](https://github.gatech.edu/pages/cs3210-fall2026/course/minilab/leaderboard/)

Only passing code submissions appear on the leaderboard. Your score shows how
much faster your latency-sensitive jobs finish than under FIFO, using p90
completion time and averaged across workloads. FIFO scores 100, and twice as
fast scores 200 (each workload counts for at most 4× FIFO). Higher is better.
