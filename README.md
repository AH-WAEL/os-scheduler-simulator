# OS scheduler and memory simulator

A simulator in C for how an operating system shares the processor and memory between programs. It runs on Linux with real processes: a generator sends jobs to the scheduler as they arrive, and the scheduler starts and stops them.

Team project for the Operating Systems course at Cairo University, 2024.

## What it does

- Four scheduling algorithms: shortest job first, preemptive highest priority first, round robin, and a multilevel feedback queue with aging.
- Buddy memory allocation: a process starts only when a block of memory is free for it, and freed blocks are merged again.
- Linux message queues, shared memory and signals connect the processes.
- Logs every event and allocation, and reports processor use, average waiting time and average weighted turnaround time.

## Run it

You need Linux (or WSL), `gcc` and `make`.

```bash
make build
./process_generator.out example_processes.txt -sch 3 -q 3
```

`-sch` picks the algorithm: `1` shortest job first, `2` highest priority first, `3` round robin (`-q` sets the time slice), `4` multilevel feedback queue (also uses `-q`).

Results are written to `scheduler.log` (events), `memory.log` (allocations) and `scheduler.perf` (averages). The scheduler keeps waiting for new jobs, so press Ctrl+C when the last one finishes.

## Team

| Member | Part |
| --- | --- |
| Ahmed Wael | Round robin and its waiting times, circular queue, launching processes, performance report, inserting, removing and merging memory blocks |
| Adam El Masry | Highest priority first, comparison priority queue, process generator, finding memory blocks |
| Julia Emad | Multilevel feedback queue, event log, receiving processes, creating the allocator |
| Mohamed Ahmed Sayed | Shortest job first, priority queue, main program, splitting and freeing memory blocks |

`clk.c`, `headers.h` and the project skeleton were supplied by the course.

## Known issue

In round robin, the allocator keeps a pointer to a temporary copy of the process, so `memory.log` can show the wrong block being freed when several processes are in memory.
