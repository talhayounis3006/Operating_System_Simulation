<<<<<<< HEAD
University Course Registration System (concurrent simulation)

Overview

This is an operating-systems project (POSIX / Linux) that implements a concurrent simulation of a university course registration system. It uses POSIX threads, semaphores and mutexes to model student threads requesting enrollment in courses with limited seats. The system demonstrates synchronization primitives, priority aging to avoid starvation, and a logging/statistics subsystem.

Key features

- Concurrent simulation using pthreads.
- Seat accounting using POSIX semaphores to prevent oversubscription.
- Per-course mutexes for metadata updates (successful/failed counts).
- Priority levels (NORMAL, HIGH). Priority aging increases effective priority after repeated failures.
- Three operating modes:
  - Mandatory test (reproduces a specific test case from Section 13 of the assignment).
  - Stress test (randomized students and requests; configurable student counts).
  - Custom interactive mode (teacher/student can set courses, seats, and requests).
- Colorized terminal logging and an on-disk logfile `registration.log`.
- Simple Makefile for building and test targets.

Build (Ubuntu / Linux)

Prerequisites

- gcc with pthreads support (install with: `sudo apt update && sudo apt install build-essential`)

Build steps

Open a terminal in the project root and run:

```sh
make
```

This produces the executable `registration_system`.

Run / Usage

- Interactive menu: `./registration_system`
- Mandatory auto-test: `./registration_system --test`
- Stress auto-test: `./registration_system --stress` (default 50 students)
- Stress with N students: `./registration_system -n 100 --stress`
- Help: `./registration_system -h`

Files (important)

- `main.c`        — CLI, scenarios, simulation driver, start-gate synchronization.
- `config.c/.h`   — command-line parsing and default configuration.
- `course.c/.h`   — course data model, seat semaphores, enroll function, cleanup.
- `student.c/.h`  — student thread logic, request processing, priority aging.
- `logger.c/.h`   — thread-safe logging, timestamping, statistics and file output.
- `Makefile`      — build and helper targets (`run`, `test`, `stress`, `clean`).
- `registration.log` — output log file created at runtime.

Design notes

- Semaphores (one per course) ensure atomic seat claiming. Metadata updates are protected by each course's `meta_mutex`.
- Student threads wait on a start-gate so the simulation can start all threads simultaneously.
- Priority aging: students that fail to enroll enough times get their `effective_priority` increased after `AGING_THRESHOLD` failed attempts to reduce starvation.
- Logging is performed under a logger mutex to keep console and file output consistent.

Suggested README additions / next steps

- Add a LICENSE (MIT or Apache-2.0 suggested) and include a short `CONTRIBUTING.md` if you want external contributions.
- Add unit tests or small harness scripts to validate corner cases (e.g. all seats zero, duplicate requests, max students).
- Add a GitHub Actions workflow to build and run basic smoke tests on push.

Suggested short repository description (for GitHub)

Concurrent university course registration simulation (POSIX threads, semaphores) — OS project demonstrating synchronization, priority aging and starvation prevention.

Suggested LinkedIn caption (short)

Built a concurrent university course registration simulator in C using pthreads and semaphores. Implemented priority aging to prevent starvation, per-course semaphores for seat accounting, and a logging/statistics module. Demonstrates practical synchronization patterns for OS coursework.

Suggested LinkedIn post (longer)

Excited to share my Operating Systems project: a concurrent course registration simulator written in C using POSIX threads, semaphores and mutexes. The simulator models students (threads) attempting to enroll in courses with limited seats. I implemented:

- Per-course semaphores to ensure seat allocation remains atomic and never over-commits.
- Per-course mutexes for updating metadata (success/failure counts) safely.
- Priority levels and "priority aging" so students who fail repeatedly gain priority and avoid starvation.
- Multiple scenarios: a strict mandatory test case (for correctness), a randomized stress test (50–200 students), and an interactive custom mode for live demonstrations.

The program produces a colorized console log and a persistent `registration.log` file with timestamps and statistics. The code is buildable via a Makefile and was tested on Ubuntu. If you'd like to see the repository, run instructions, or a demo video/gist, let me know!

---

I will now write this README into the repository root as `README.md`. If you want, I can also create a short `LICENSE` file (MIT) and a minimal `.github/workflows/ci.yml` that builds the project on push.
=======
# Operating_System_Simulation
Concurrent university course registration simulator (C, POSIX threads &amp; semaphores) synchronization patterns, priority aging, and stress-testing.
>>>>>>> 251f5af296b001bb90c2b87dc21420d52af64344
