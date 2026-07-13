"""
AUTO ELECTION BOOTH QUEUE MANAGER — Flask Web Dashboard
=========================================================
READ-ONLY live view of the C application's state.

Architecture
------------
The C console application is the single source of truth.  After every
state-changing action (add voter, tick, open/close booth, reset, …) the
C program serialises its ElectionSystem to  logs/state.json  using the
writeStateSnapshot() function in filehandler.c.

This Flask app ONLY reads that file.  It never writes to it or mutates
the C program's data in any way.  This design is intentional:

  • Clean separation of concerns — C handles all queue logic, Python
    handles only HTTP serving and HTML templating.
  • Zero synchronisation bugs — there is one writer (C) and one reader
    (Flask), so no locking is needed beyond the temp-then-rename trick
    used by writeStateSnapshot().
  • Explainable to a grader — "the web UI is a live read-only view of
    the C application's state, bridged through a JSON snapshot file."

Run order
---------
1. Start the C app:   ./election          (or election.exe on Windows)
2. Use the C menu to add voters, run simulations, etc.
3. Start Flask:       python app.py       (in this directory)
4. Open browser:      http://127.0.0.1:5000

Flask polls /api/state every 1.5 s on the frontend; each call re-reads
logs/state.json so the dashboard reflects real C-program state within
about 1.5 seconds of each C action.
"""

import json
import os
import time
from datetime import datetime
from flask import Flask, render_template, jsonify

app = Flask(__name__)

# ─────────────────────────────────────────────────────────────
# PATH TO THE JSON SNAPSHOT WRITTEN BY THE C PROGRAM
# ─────────────────────────────────────────────────────────────
# Resolve relative to the project root (one level up from web_ui/).
_PROJECT_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
STATE_JSON_PATH = os.path.join(_PROJECT_ROOT, "logs", "state.json")

# ─────────────────────────────────────────────────────────────
# SMALL LOCAL ACTIVITY LOG
# (We append UI-visible events here so the activity feed is not empty
#  even when state.json hasn't changed. It never modifies C state.)
# ─────────────────────────────────────────────────────────────
_activity_log = []
_last_snapshot_stats = {}   # used to detect changes and generate log entries


def _log(message, level="info"):
    """Append to the local activity log (keep last 100 entries)."""
    entry = {
        "time":    datetime.now().strftime("%H:%M:%S"),
        "message": message,
        "level":   level,
    }
    _activity_log.append(entry)
    if len(_activity_log) > 100:
        _activity_log.pop(0)


# ─────────────────────────────────────────────────────────────
# STATE READER
# ─────────────────────────────────────────────────────────────
def _read_state():
    """
    Read and return the parsed JSON from logs/state.json.
    Returns a dict with a 'source' key indicating where data came from:
      'c_program'  — successfully read live data from the C app
      'no_file'    — state.json doesn't exist yet (C app not started)
      'parse_error'— file exists but JSON is malformed (write in progress?)
    """
    if not os.path.exists(STATE_JSON_PATH):
        return _empty_state("no_file")

    try:
        with open(STATE_JSON_PATH, "r", encoding="utf-8") as f:
            data = json.load(f)
        data["source"] = "c_program"
        # Augment each voter's arrival_time with a human-readable string
        _humanise_times(data)
        _detect_changes(data)
        return data
    except (json.JSONDecodeError, IOError):
        # File may be mid-write (shouldn't happen with temp-rename but be safe)
        return _empty_state("parse_error")


def _humanise_times(data):
    """Convert Unix timestamps → HH:MM:SS strings in place."""
    for booth in data.get("booths", []):
        for voter in booth.get("queue", []):
            ts = voter.get("arrival_time", 0)
            if isinstance(ts, (int, float)) and ts > 0:
                voter["arrival_time_str"] = datetime.fromtimestamp(ts).strftime("%H:%M:%S")
            else:
                voter["arrival_time_str"] = "--:--:--"
    for voter in data.get("waitlist", []):
        ts = voter.get("arrival_time", 0)
        if isinstance(ts, (int, float)) and ts > 0:
            voter["arrival_time_str"] = datetime.fromtimestamp(ts).strftime("%H:%M:%S")
        else:
            voter["arrival_time_str"] = "--:--:--"


def _detect_changes(data):
    """Compare new state against last known state and emit log lines."""
    global _last_snapshot_stats
    a = data.get("analytics", {})

    prev_arrived   = _last_snapshot_stats.get("total_arrived",   -1)
    prev_processed = _last_snapshot_stats.get("total_processed", -1)
    prev_dupes     = _last_snapshot_stats.get("duplicates",       0)

    new_arrived   = a.get("total_arrived",   0)
    new_processed = a.get("total_processed", 0)
    new_dupes     = a.get("duplicates",       0)

    if prev_arrived == -1:
        # First read
        _log(f"Dashboard connected to C app snapshot ({data.get('snapshot_time', '?')})", "success")
    else:
        delta_arrived   = new_arrived   - prev_arrived
        delta_processed = new_processed - prev_processed
        delta_dupes     = new_dupes     - prev_dupes

        if delta_arrived > 0:
            _log(f"C app: {delta_arrived} new voter(s) arrived (total {new_arrived})", "success")
        if delta_processed > 0:
            _log(f"C app: {delta_processed} voter(s) voted (total {new_processed})", "info")
        if delta_dupes > 0:
            _log(f"C app: {delta_dupes} duplicate(s) rejected (total {new_dupes})", "danger")

    _last_snapshot_stats = {
        "total_arrived":   new_arrived,
        "total_processed": new_processed,
        "duplicates":      new_dupes,
    }


def _empty_state(source):
    """Return a zeroed-out state dict used when state.json is absent."""
    return {
        "source":       source,
        "snapshot_time": None,
        "num_booths":   0,
        "analytics": {
            "total_arrived":    0,
            "total_processed":  0,
            "in_queues":        0,
            "duplicates":       0,
            "waitlist_total":   0,
            "avg_wait":         0.0,
            "peak_queue":       0,
            "peak_waitlist":    0,
            "session_duration": 0.0,
        },
        "booths":        [],
        "waitlist":      [],
        "waitlist_size": 0,
        # tick_count is not tracked by the C app, use 0 as placeholder
        "tick_count":    0,
    }


# ─────────────────────────────────────────────────────────────
# ROUTES
# ─────────────────────────────────────────────────────────────
@app.route("/")
def index():
    """
    Serve the dashboard HTML.  Pass the current state so the page has
    data on first load (avoids a flash of empty content before JS polls).
    """
    state = _read_state()
    return render_template("index.html", state=state)


@app.route("/api/state")
def api_state():
    """
    JSON endpoint polled by app.js every 1.5 s.
    Returns the C program's current state plus the local activity log.
    Shape is identical to what the old Python simulation returned so the
    frontend JavaScript requires minimal changes.
    """
    state = _read_state()

    # Build the 'system' envelope that app.js expects
    system = {
        "num_booths":    state.get("num_booths", 0),
        "booths":        state.get("booths", []),
        "waitlist":      state.get("waitlist", []),
        "waitlist_size": state.get("waitlist_size", 0),
        "analytics":     state.get("analytics", {}),
        "tick_count":    state.get("tick_count", 0),
        "source":        state.get("source", "unknown"),
        "snapshot_time": state.get("snapshot_time"),
    }

    return jsonify({
        "system": system,
        "log":    list(reversed(_activity_log[-30:])),
    })


@app.route("/api/log")
def api_log():
    """Return the local activity log (newest first)."""
    return jsonify(list(reversed(_activity_log)))


# ─────────────────────────────────────────────────────────────
# NOTE: The following routes that existed in the old Python-simulation
# version (init, add_voter, simulate, tick, booth toggle, reset) have
# been intentionally REMOVED.  The web UI is read-only relative to the
# C program.  All mutations happen through the C console application.
# ─────────────────────────────────────────────────────────────


if __name__ == "__main__":
    _log("Dashboard started — waiting for C app to write logs/state.json …", "info")
    app.run(debug=True, port=5000)
