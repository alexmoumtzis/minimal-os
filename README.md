
# Minimal OS

A minimal operating system built on top of a simple virtual machine for educational purposes. Based on [TinyOS v.3](https://github.com/vsamtuc/tinyos3) by the Technical University of Crete.

## Features

- Multicore preemptive scheduler with priority scheduling and round-robin
- Kernel-level threads (multithreading within processes)
- Inter-process communication via pipes
- Serial terminal devices
- Unix-like process model (fork, exec, wait, exit)
- Socket-based communication

## Project Structure

| File | Description |
|------|-------------|
| `kernel_sched.c/h` | Scheduler and thread context switching |
| `kernel_threads.c` | Kernel thread creation, join, and lifecycle |
| `kernel_pipe.c/h` | Pipe implementation for IPC |
| `kernel_proc.c/h` | Process management (PCB, fork, exec, wait) |
| `kernel_socket.c` | Socket layer |
| `kernel_streams.c/h` | Stream and file descriptor management |
| `kernel_dev.c/h` | Device driver framework |
| `bios.c/h` | Hardware abstraction / virtual machine |
| `tinyos.h` | Public system call API |

## Quick Start

```bash
make
```

Run Dijkstra's Dining Philosophers simulation:

```bash
./mtask 1 0 5 5
```

Build and view the documentation (requires `doxygen`):

```bash
make doc
# Open doc/html/index.html in your browser
```

## Build Dependencies

- **Platform**: Linux (uses Linux-specific system calls in `bios.c`)
- **Compiler**: GCC with C11 support
- **Tools**: `doxygen`, `valgrind`, `graphviz`, `gdb`



