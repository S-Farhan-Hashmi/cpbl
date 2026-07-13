# Election Booth Manager

## Overview

`ElectionBoothManager` is a college project that simulates an election-day queue management system for multiple voting booths. It includes:

- A console-based C application for managing booths, voters, and election-day simulation.
- A browser-based dashboard implemented with a Flask web UI.
- Persistent logs and reports for analytics and duplicate detection.

The system demonstrates data structures and algorithms such as queues, hash tables, load balancing, and priority handling.

## Project Structure

- `main.c` - Program entry point and interactive menu.
- `booth.c` / `booth.h` - Booth state and queue management.
- `queue.c` / `queue.h` - Generic queue operations used by booths and waitlists.
- `simulation.c` - Batch and interactive simulation logic.
- `analytics.c` / `analytics.h` - Tracking statistics, wait times, and reports.
- `filehandler.c` / `filehandler.h` - Log and report file I/O.
- `utils.c` / `utils.h` - Common helper functions.
- `voter.h` - Voter data definitions, including priority flag.
- `logs/` - Output files created during execution for system logs and reports.
- `web_ui/` - Flask dashboard frontend and backend for browser interaction.

## How the System Works

### Console Application

1. Start the program with `main.c`.
2. User selects the number of voting booths to initialise.
3. The system creates an `ElectionSystem` state object containing:
   - booth queues
   - a global waitlist
   - analytics counters
   - duplicate voter tracking
4. The main menu allows the user to:
   - add voters manually
   - run batch or interactive simulations
   - process one voting tick across all booths
   - view all queue contents
   - display analytics
   - generate a report file
   - open or close booths
   - reset the system
5. Voters are assigned to booths using a greedy load-balancing strategy that prefers the shortest available queue.
6. Priority voters are handled with higher service priority, and duplicate voter IDs are checked before assignment.
7. Log files are written to `logs/` to capture duplicate events, system operations, and report output.

### Web UI

The `web_ui/` folder contains a Flask application that mirrors the same queue management concepts in a browser dashboard. It includes:

- A dashboard that shows booth status, queue lengths, and analytics.
- Controls to initialise the system, add voters, process simulation ticks, and reset the system.
- A lightweight in-memory model that mirrors the C application using Python classes.

## Running the Console Application

### Using Make

From the project root:

```bash
make
```

Then run:

```bash
./election
```

On Windows with MinGW or Git Bash, the binary may be named `election.exe`.

### Common Make Targets

- `make` - build the executable
- `make run` - build and run immediately
- `make clean` - remove generated object files and binaries
- `make rebuild` - clean and build from scratch

### Without Make

If you do not have `make`, compile manually with GCC:

```bash
gcc -Wall -Wextra -std=c99 -g main.c queue.c booth.c utils.c simulation.c analytics.c filehandler.c -o election
```

Then run:

```bash
./election
```

## Running the Web Dashboard

### Install Dependencies

From the `web_ui/` folder:

```bash
cd web_ui
python -m venv venv
venv\Scripts\activate   # Windows PowerShell or cmd
pip install -r requirements.txt
```

### Start Flask

```bash
set FLASK_APP=app.py
flask run
```

On PowerShell use:

```powershell
$env:FLASK_APP = "app.py"
flask run
```

Open the browser at:

```text
http://127.0.0.1:5000
```

## Notes

- The Flask UI is a separate interface and does not currently share live state with the compiled C application.
- Logs are written to `logs/` when the console app runs.
- The web UI supports up to 5 booths and includes a visual queue dashboard with real-time-like updates.

## Features

- Multi-booth queue management
- Priority and regular voter handling
- Duplicate voter detection
- Batch and interactive simulation modes
- Analytics dashboard and report generation
- Browser-based UI for easier visualization

## License

This is a student project. Feel free to inspect and reuse the code for learning purposes.
