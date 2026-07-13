# Election Booth Manager

## Overview

`ElectionBoothManager` is a college project that simulates an election-day queue
management system for multiple voting booths. It demonstrates core data-structures
and algorithms concepts including:

- Circular array queues with O(1) enqueue/dequeue
- Priority-queue insertion for senior/disabled/pregnant voters
- Greedy load balancing across multiple booths
- Hash-table-based duplicate voter detection
- File I/O with structured text and JSON output

---

## Architecture

```
┌──────────────────────────────────┐        writes
│   C Console Application          │───────────────► logs/state.json
│   (election.exe)                 │
│                                  │
│  • All queue/booth logic         │
│  • Single source of truth        │
│  • Writes state.json on every    │
│    state-changing action         │
└──────────────────────────────────┘

                                             reads (every 1.5 s)
┌──────────────────────────────────┐◄───────────────  logs/state.json
│   Flask Web Dashboard            │
│   (web_ui/app.py)                │
│                                  │
│  • READ-ONLY view of C state     │
│  • No queue logic of its own     │
│  • Never writes to state.json    │
└──────────────────────────────────┘
```

### Design Note for Graders

> **The web UI is a live read-only view of the C application's state.**
>
> State bridging is implemented via a JSON snapshot file (`logs/state.json`).
> After every state-changing action in the C menu (add voter, process tick,
> open/close booth, reset, …) the C program calls `writeStateSnapshot()` in
> `filehandler.c`, which serialises the full `ElectionSystem` struct to
> `logs/state.json` using plain `fprintf` (no external library).
>
> Flask reads this file on every `/api/state` poll (1.5 s interval) and
> forwards it to the browser dashboard. Flask never mutates the file.
>
> This "snapshot file" pattern is a clean, low-coupling inter-process
> communication (IPC) approach:
> - One writer (C), one reader (Flask) — no locking required.
> - Atomicity guaranteed by write-to-temp-file then `rename()`.
> - Easy to explain, zero extra dependencies.

---

## Project Structure

```
ElectionBoothManager/
├── main.c            — Entry point, interactive menu, snapshot trigger
├── booth.c / .h      — Booth state and queue management
├── queue.c / .h      — Circular array queue operations
├── simulation.c      — Batch and interactive simulation logic
├── analytics.c / .h  — Wait-time tracking, dashboard display
├── filehandler.c / .h— Log I/O + writeStateSnapshot() (JSON bridge)
├── utils.c / .h      — Common helpers (timestamps, random names, …)
├── voter.h           — Voter struct + system constants
├── logs/
│   ├── state.json        ← Live state written by C, read by Flask
│   ├── system_log.txt    ← Timestamped voter events
│   ├── duplicate_log.txt ← Rejected duplicate IDs
│   └── report.txt        ← Session analytics report
├── web_ui/
│   ├── app.py            ← Flask read-only bridge
│   ├── templates/index.html
│   └── static/
│       ├── app.js        ← Polling + DOM rendering
│       └── style.css
└── Makefile
```

---

## Running the Console Application

### Using Make (recommended)

```bash
make          # compile
./election    # run  (election.exe on Windows)
```

### Without Make

```bash
gcc -Wall -Wextra -std=c99 -g \
    main.c queue.c booth.c utils.c simulation.c analytics.c filehandler.c \
    -o election
./election
```

### Common Make Targets

| Target          | Effect                          |
|-----------------|---------------------------------|
| `make`          | Build the executable            |
| `make run`      | Build and run immediately       |
| `make clean`    | Remove object files and binary  |
| `make rebuild`  | Clean + build from scratch      |

---

## Running the Web Dashboard

### Install dependencies (once)

```bash
cd web_ui
python -m venv venv
venv\Scripts\activate      # Windows PowerShell
# source venv/bin/activate  # Linux / macOS
pip install -r requirements.txt
```

### Start Flask

```bash
python app.py
```

Then open: **http://127.0.0.1:5000**

### Typical Demo Flow

1. Open **two terminals** side by side.
2. **Terminal 1** — run the C application:
   ```
   election.exe
   ```
3. **Terminal 2** — start Flask:
   ```
   cd web_ui && python app.py
   ```
4. In the browser, watch the dashboard update automatically as you
   interact with the C menu (add voters, run simulations, etc.).

---

## Features

- **Multi-booth queue management** — 1–5 configurable booths
- **Priority voter handling** — priority voters jump to the front of their queue
- **Duplicate voter detection** — O(1) hash-table lookup; duplicates logged to file
- **Greedy load balancing** — voters assigned to the shortest open queue
- **Central waitlist** — overflow queue when all booth queues are full
- **Batch and interactive simulation modes**
- **Analytics dashboard** — wait times, efficiency %, peak queue sizes
- **Report generation** — saved to `logs/report.txt`
- **Live browser dashboard** — reads real C-program state every 1.5 s

---

## License

This is a student project. Feel free to inspect and reuse the code for
learning purposes.
