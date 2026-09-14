# Implementation Summary

## Makefile / `SCHEDULER` Macro
A conditional block was added to the `Makefile` to define `SCHEDULER := RR` if it is not already provided by the user. The `SCHEDULER` variable is then appended to `CFLAGS` using `-D$(SCHEDULER)`. This passes the scheduler type as a preprocessor macro (e.g., `-DMLFQ`, `-DRR`, `-DFIFO`) to the C code, allowing the kernel to conditionally compile the correct scheduling logic without manual code edits.

## `struct proc` Changes
Several fields were added to `struct proc` in `kernel/proc.h`:
- **Queue Management**: `priority` (0-3) tracks the current queue level i.e. which queue the current process is in is stored in `struct proc` instead of explicitely creating queues. `ticks_in_slice` tracks the number of ticks consumed in the current time slice. `enter_seq` acts as a timestamp to maintain FIFO insertion order within the same queue.
- **Metrics**: `creation_time`, `start_time`, `end_time`, `rtime` (total run time), `wtime` (total wait time), and `last_runnable_time` were added to calculate turnaround time, waiting time, and response time.

## `allocproc()` Changes
In `kernel/proc.c`, when a new process is allocated, its scheduling and metric fields are initialized. `priority` is set to 0, `ticks_in_slice` to 0, and `enter_seq` is assigned via `get_next_seq()` function that place it at the end of queue 0. The `creation_time` is recorded as the current global `ticks`, and `start_time` is initialized to `-1` indicating it hasn't run yet.

## Queue Selection / Preemption Logic
The `scheduler()` loop in `kernel/proc.c` scans the entire process table and finds the process which is `RUNNABLE` and has lowest numerical `priority`. Ties within the same priority level are broken by selecting the process with the lowest `enter_seq` i.e. the one that entered the queue earlier.

**Preemption Logic.** When a timer interrupt forces a running process to `yield()`, the scheduler automatically re-scans the table and instantly switches to a newly arrived process if it resides in a higher-priority queue.

## Time-Slice Handling
Time-slice exhaustion is checked inside `yield()` in `kernel/proc.c`. Each time `yield()` is called by a timer interrupt, the running process's `ticks_in_slice` is incremented. If it reaches the maximum allowed ticks for its current priority queue, the process is demoted and its `priority` is incremented by 1, capped at 3, `ticks_in_slice` is reset to 0, and it receives a new `enter_seq` to place it at the tail of the new, lower-priority queue.

## Voluntary Yield Handling
When a process voluntarily gives up the CPU for I/O, it calls `sleep()`, entering the `SLEEPING` state and leaving the ready queue. When it becomes ready again and `wakeup()` is called, its state changes back to `RUNNABLE`. At this point, it is given a new `enter_seq` and its `ticks_in_slice` is reset to 0 and re-inserted at the tail of its current queue with a fresh time slice.

## Priority Boosting
Priority boosting is triggered in `trap.c` within the timer interrupt handler (`clockintr`). If exactly 48 ticks have passed (`ticks % 48 == 0`), a flag is set, and a helper function `boost_priorities()` is called. This function iterates through all active processes, elevating their `priority` back to 0, resetting their `ticks_in_slice` to 0, and assigning a new `enter_seq`.

## `procdump` Changes
The `procdump()` function in `kernel/proc.c` when compiled with `MLFQ`, it prints the standard state and name, but also appends the process's current `priority`, the `ticks_in_slice` it has consumed, and `ticks_since_boost` (calculated as `ticks % 48`) to verify correct movement between queues and global boosting.

## `schedulertest` and Metrics
In the example `schedulertest.c`, there are total 8 processes with PIDs as follows:

| PID | Process |
|-----|---------|
| 1 | `init` (One that boots xv6) |
| 2 | `sh` (xv6 terminal) |
| 3 | `schedulertest` process itself |
| 4,5,6 | First 3 forked (Long CPU Bound Jobs) |
| 7,8 | Last 2 forked (Short CPU Bound Jobs) |

To gather the required metrics (Turnaround Time, Waiting Time, Response Time), the `kexit()` function in `kernel/proc.c` was modified to also calculate these values when exiting and print them to the console when a process terminates. `waiting_time` strictly tracks ticks spent in the `RUNNABLE` state by recording `last_runnable_time` on every transition to `RUNNABLE` and accumulating it in `wtime` when transitioning to `RUNNING`.

---

# MLFQ Analysis
The Python code used for plot generation is at `xv6/plot.py`.

The graph shows that the long CPU-bound process (PID 4) quickly demotes to Queue 3 as it exhausts its initial time slices and the other processes (PID 5-8) enter later due to a delay in the parent process, and they also rapidly demote since they are performing intensive computation without yielding. A global priority boosts are depicted by vertical dotted lines at tick 48 and tick 96, where all active processes are instantly elevated back to Queue 0. This mechanism successfully ensures fairness and prevents starvation for lower-priority jobs that have dropped to the bottom queues.

## Comparison Results
The average metrics gathered for the child processes (PID 4-8) under each scheduler are as follows:

| Scheduler | Avg Turnaround Time | Avg Waiting Time | Avg Response Time |
|-----------|---------------------|------------------|-------------------|
| FIFO      | 104.6               | 40.6             | 40.6              |
| RR        | 65.2                | 8.0              | 1.0               |
| MLFQ      | 66.4                | 15.0             | 0.2               |

**Analysis:**
This results indicates a major disadvantage of **FIFO**. Because the 3 long CPU-bound tasks immediately occupy the CPU, the 2 short tasks are completely starved in FIFO until the long tasks finish (~100 ticks later). This results in terrible average waiting time (40.6) and response time (40.6) across the workload, with the short tasks individually waiting over 100 ticks just to start.

In contrast, **Round Robin (RR)** and **MLFQ** effectively mitigate this starvation through preemption. RR gives the short tasks CPU access almost immediately (Avg Response Time = 1.0) and allows them to finish in a fraction of the time, dropping the overall Average Turnaround Time to 65.2. 

**MLFQ** performs even better than RR for initial responsiveness because new jobs are placed in the highest priority queue (Queue 0). The long jobs quickly exhaust their time slices and are demoted to lower queues, leaving Queue 0 free for the short jobs to execute rapidly.
