# Multi-Level Feedback Queue (MLFQ) Scheduler Simulation

This project implements a simulation of a Multi-Level Feedback Queue (MLFQ) CPU scheduler in C. It demonstrates how an operating system manages processes with varying CPU and I/O requirements to optimize for both responsiveness (for interactive tasks) and throughput (for CPU-bound tasks).

## Table of Contents

- [What is MLFQ?](#what-is-mlfq)
- [Project Overview](#project-overview)
- [How it Works](#how-it-works)
  - [Queues and Time Quanta](#queues-and-time-quanta)
  - [Process States](#process-states)
  - [Scheduling Rules](#scheduling-rules)
  - [Priority Boost](#priority-boost)
  - [I/O Handling and Promotion](#io-handling-and-promotion)
- [Process Definition](#process-definition)
- [Simulation Details](#simulation-details)
- [Compilation and Execution](#compilation-and-execution)
- [Example Output](#example-output)
- [Key Features](#key-features)

## What is MLFQ?

A Multi-Level Feedback Queue (MLFQ) is a sophisticated CPU scheduling algorithm that attempts to satisfy multiple goals. It divides processes into different priority queues, and processes can move between these queues based on their behavior (e.g., CPU usage, I/O requests).

The primary goals of MLFQ are:

- **Prioritize short jobs/I/O-bound jobs:** Quickly complete interactive tasks to provide a good user experience.
- **Fairness:** Prevent starvation of long-running (CPU-bound) jobs.
- **Adaptability:** Dynamically adjust process priorities without requiring explicit hints from users or programmers.

## Project Overview

This C program simulates an MLFQ scheduler with three priority queues (Q0, Q1, Q2), where Q0 has the highest priority and Q2 the lowest. Processes are initially placed in the highest priority queue (Q0) and are demoted to lower priority queues if they consume their entire time quantum. Processes that complete I/O operations are promoted back to the highest priority queue (Q0). A periodic priority boost mechanism further prevents starvation.

## How it Works

### Queues and Time Quanta

The scheduler uses three queues:

- **Q0 (Highest Priority):** Time quantum of 8 time units.
- **Q1 (Medium Priority):** Time quantum of 16 time units.
- **Q2 (Lowest Priority):** Uses `INT_MAX` as its time quantum, effectively making it a First-Come, First-Served (FCFS) queue.

The scheduler always picks a process from the highest-priority non-empty queue.

### Process States

Each process can be in one of the following states:

- `NEW`: Process has been created but has not yet arrived in the system.
- `READY`: Process is in a priority queue, waiting for CPU time.
- `RUNNING`: Process is currently executing on the CPU.
- `BLOCKED`: Process is performing an I/O operation.
- `TERMINATED`: Process has completed its execution.

### Scheduling Rules

1.  **Rule 1 (Priority):** If `Priority(A) > Priority(B)`, A runs.
2.  **Rule 2 (Quantum):** If `Priority(A) == Priority(B)`, A and B run round-robin using the time quantum for their queue.
3.  **Rule 3 (Demotion):** When a process uses up its entire time quantum in a given queue, its priority is reduced (it is moved to the next lower-priority queue).
4.  **Rule 4 (Promotion - I/O):** When a process performs an I/O operation, it is moved to the `BLOCKED` list. Upon completion of I/O, it is **promoted** back to the highest priority queue (Q0).
5.  **Rule 5 (Priority Boost):** After a fixed interval (`BOOST_INTERVAL`), all processes are moved to the highest priority queue (Q0) to prevent starvation.

### Priority Boost

Every `BOOST_INTERVAL` (set to 100 time units), all processes (including the currently running one and those in lower priority queues, and even those in the blocked list) are moved to the highest priority queue (Q0). This ensures that no process starves indefinitely in a lower priority queue.

### I/O Handling and Promotion

Processes can specify `io_bursts_at` CPU times where they will block for I/O. When a process hits an I/O burst point:

- It transitions to the `BLOCKED` state.
- It is moved to the `blocked_list`.
- Its `io_wake_up_time` is calculated (`current_time + IO_DURATION`).
- Once `current_time` matches `io_wake_up_time`, the process is moved from the `blocked_list` back to the highest priority queue (Q0), regardless of its previous priority.

## Process Definition

Each process (`struct Process`) in the simulation has the following attributes:

- `pid`: Process ID.
- `state`: Current state of the process (NEW, READY, RUNNING, BLOCKED, TERMINATED).
- `priority_level`: The current priority queue level (0 for Q0, 1 for Q1, 2 for Q2).
- `arrival_time`: The time at which the process enters the system.
- `cpu_time_needed`: Total CPU time required for the process to complete.
- `cpu_time_run`: Total CPU time the process has received so far.
- `time_in_current_queue`: CPU time spent in the current priority queue (used to track quantum usage).
- `io_bursts_at`: Array of CPU times when the process will perform I/O.
- `io_durations`: Array of durations for each I/O burst (fixed at `IO_DURATION`).
- `num_io_bursts`: Total number of I/O bursts for the process.
- `current_io_burst_index`: Index of the next I/O burst to occur.
- `io_wake_up_time`: The time when a blocked process will complete its I/O and become ready again.
- `completion_time`: The time at which the process finishes execution.
- `first_run_time`: The time at which the process first started running (for response time calculation).
- `total_wait_time`: Total time spent waiting in ready queues.
- `next`, `prev`: Pointers for the doubly-linked list implementation of queues.

## Simulation Details

The `main` function orchestrates the simulation:

1.  **Initialization:**
    - Initializes predefined test processes (`initialize_processes`).
    - Initializes the three priority queues (Q0, Q1, Q2) and a `blocked_list`.
2.  **Main Loop:** Continues as long as there are processes that have not yet terminated. In each time unit (`current_time`):
    - **Handle Arrivals:** New processes arriving at `current_time` are added to Q0.
    - **Handle I/O Completions:** Processes in the `blocked_list` that have finished I/O are moved back to Q0.
    - **Handle Priority Boost:** If `current_time` is a multiple of `BOOST_INTERVAL`, all processes are moved to Q0.
    - **Update Running Process:** If a process is running:
      - Its `cpu_time_run` and `time_in_current_queue` are incremented.
      - Checks for termination, I/O blocking, or quantum expiry.
      - Demotion occurs if quantum expires in Q0 or Q1.
    - **Select New Process:** If the CPU is idle (`running_process` is NULL), the highest priority job from the ready queues is selected.
    - **Handle Preemption:** If a higher priority job becomes ready while a lower priority job is running, the running job is preempted and put back in its queue, and the higher priority job starts running.
    - **Update Wait Times:** `total_wait_time` is incremented for all processes in the READY state.
    - **Advance Time:** `current_time` is incremented.
3.  **Statistics:** After the simulation, `print_stats` calculates and displays turnaround time, response time, and total wait time for each process, along with averages.

## Compilation and Execution

To compile and run the simulation:

1.  **Save:** Ensure the code is saved as `MLFQ_Scheduler.c`.
2.  **Compile:** Use a C compiler (like GCC) to compile the source file.
    ```bash
    gcc -o mlfq_scheduler MLFQ_Scheduler.c
    ```
3.  **Execute:** Run the compiled executable.
    ```bash
    ./mlfq_scheduler
    ```

## Example Output

The simulation will print detailed logs of process arrivals, CPU allocation, I/O operations, preemptions, demotions, promotions, and priority boosts. At the end, it will provide a summary of performance metrics.

```
--- MLFQ Scheduler Simulation Starting ---
Processes: 5
Q0 Quantum: 8 | Q1 Quantum: 16 | Q2 Quantum: FCFS
Priority Boost: Every 100 time units.

[Time 0] Process 1 ARRIVES. Enqueuing to Q0.
[Time 0] Process 1 RUNNING from Q0.
[Time 5] Process 1 BLOCKED for I/O (ran for 5ms).
[Time 5] Process 2 ARRIVES. Enqueuing to Q0.
[Time 5] Process 4 ARRIVES. Enqueuing to Q0.
[Time 5] Process 2 RUNNING from Q0.
[Time 7] Process 2 PREEMPTED by P4 from Q0.
[Time 7] Process 4 RUNNING from Q0.
[Time 7] Process 4 BLOCKED for I/O (ran for 0ms).
[Time 7] Process 2 RUNNING from Q0.
[Time 10] Process 3 ARRIVES. Enqueuing to Q0.
[Time 13] Process 2 DEMOTED to Q1 (used full 8ms quantum in Q0).
[Time 13] Process 3 RUNNING from Q0.
[Time 15] Process 5 ARRIVES. Enqueuing to Q0.
[Time 15] Process 3 PREEMPTED by P5 from Q0.
[Time 15] Process 5 RUNNING from Q0.
[Time 25] Process 1 FINISHED I/O. Promoting to Q0.
[Time 25] Process 5 PREEMPTED by P1 from Q0.
[Time 25] Process 1 RUNNING from Q0.
[Time 27] Process 4 FINISHED I/O. Promoting to Q0.
[Time 27] Process 1 PREEMPTED by P4 from Q0.
[Time 27] Process 4 RUNNING from Q0.
[Time 30] Process 4 DEMOTED to Q1 (used full 8ms quantum in Q0).
[Time 30] Process 1 RUNNING from Q0.
[Time 35] Process 1 BLOCKED for I/O (ran for 8ms).
[Time 35] Process 3 RUNNING from Q0.
[Time 43] Process 3 DEMOTED to Q1 (used full 8ms quantum in Q0).
[Time 43] Process 5 RUNNING from Q0.
[Time 51] Process 5 DEMOTED to Q1 (used full 8ms quantum in Q0).
[Time 51] Process 2 RUNNING from Q1.
[Time 55] Process 1 FINISHED I/O. Promoting to Q0.
[Time 55] Process 2 PREEMPTED by P1 from Q0.
[Time 55] Process 1 RUNNING from Q0.
[Time 58] Process 4 RUNNING from Q1.
[Time 63] Process 1 TERMINATED.
[Time 63] Process 4 RUNNING from Q1.
[Time 63] Process 4 TERMINATED.
[Time 63] Process 3 RUNNING from Q1.
[Time 71] Process 3 BLOCKED for I/O (ran for 8ms).
[Time 71] Process 2 RUNNING from Q1.
[Time 87] Process 2 DEMOTED to Q2 (used full 16ms quantum in Q1).
[Time 87] Process 5 RUNNING from Q1.
[Time 91] Process 3 FINISHED I/O. Promoting to Q0.
[Time 91] Process 5 PREEMPTED by P3 from Q0.
[Time 91] Process 3 RUNNING from Q0.
[Time 99] Process 3 DEMOTED to Q1 (used full 8ms quantum in Q0).
[Time 99] Process 5 RUNNING from Q1.

[Time 100] *** PRIORITY BOOST *** Moving all jobs to Q0.

[Time 100] Process 2 RUNNING from Q0.
[Time 108] Process 2 DEMOTED to Q1 (used full 8ms quantum in Q0).
[Time 108] Process 3 RUNNING from Q0.
[Time 116] Process 3 DEMOTED to Q1 (used full 8ms quantum in Q0).
[Time 116] Process 5 RUNNING from Q0.
[Time 124] Process 5 DEMOTED to Q1 (used full 8ms quantum in Q0).
[Time 124] Process 2 RUNNING from Q1.
[Time 140] Process 2 DEMOTED to Q2 (used full 16ms quantum in Q1).
[Time 140] Process 3 RUNNING from Q1.
[Time 156] Process 3 DEMOTED to Q2 (used full 16ms quantum in Q1).
[Time 156] Process 5 RUNNING from Q1.
[Time 172] Process 5 DEMOTED to Q2 (used full 16ms quantum in Q1).
[Time 172] Process 2 RUNNING from Q2.
[Time 200] Process 2 TERMINATED.
[Time 200] Process 3 RUNNING from Q2.
[Time 240] Process 3 TERMINATED.
[Time 240] Process 5 RUNNING from Q2.
[Time 300] Process 5 TERMINATED.

--- Simulation Complete ---
Total Time: 300

Process | Turnaround | Response | Wait Time
--------------------------------------------
   P1   |    63      |    0       |    25
   P2   |    195     |    0       |    107
   P3   |    230     |    33      |    155
   P4   |    58      |    22      |    36
   P5   |    285     |    0       |    195
--------------------------------------------
Average |   166.20    |   11.00     |   103.60
```

## Key Features

- **Multi-Level Queueing:** Implements three distinct priority queues with different time quanta.
- **Dynamic Priority Adjustment:** Processes are demoted based on CPU usage and promoted upon I/O completion.
- **Preemption:** Higher-priority processes can preempt currently running lower-priority processes.
- **Priority Boosting:** Prevents starvation by periodically moving all processes to the highest priority.
- **I/O Simulation:** Models I/O bursts and their impact on scheduling.
- **Performance Metrics:** Calculates and displays turnaround time, response time, and total wait time.
- **Doubly-Linked Lists:** Queues are implemented using doubly-linked lists for efficient process management.
