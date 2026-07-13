"""
AUTO ELECTION BOOTH QUEUE MANAGER — Flask Web UI
==================================================
Python backend that mirrors the C data structures and logic,
rendered beautifully in a browser-based dashboard.
"""

from flask import Flask, render_template, request, jsonify, redirect, url_for
import random
import string
import time
import math
from datetime import datetime
from collections import deque

app = Flask(__name__)

# ─────────────────────────────────────────────────────────────
# CONSTANTS (mirrors voter.h)
# ─────────────────────────────────────────────────────────────
MAX_BOOTHS     = 5
MAX_QUEUE_SIZE = 20
MAX_WAITLIST   = 100
MAX_VOTERS     = 500

DEFAULT_OFFICERS = [
    "Officer Ramesh",
    "Officer Kavitha",
    "Officer Suresh",
    "Officer Anjali",
    "Officer Vikas"
]

FIRST_NAMES = [
    "Aarav", "Aisha", "Arjun", "Priya", "Rohan", "Sita", "Vikram", "Meera",
    "Karan", "Ananya", "Suresh", "Pooja", "Rahul", "Neha", "Amit", "Divya",
    "Ravi", "Sunita", "Manoj", "Kavya", "Deepak", "Sonal", "Ajay", "Ritika",
    "Vishal", "Anjali", "Pankaj", "Shreya", "Nikhil", "Pallavi"
]

LAST_NAMES = [
    "Sharma", "Verma", "Singh", "Patel", "Gupta", "Mehta", "Kumar", "Joshi",
    "Rao", "Nair", "Iyer", "Reddy", "Tiwari", "Malhotra", "Bose", "Das",
    "Chatterjee", "Mishra", "Pandey", "Kapoor", "Shah", "Desai", "Pillai", "Naidu"
]

# Activity log for the UI
activity_log = []

# ─────────────────────────────────────────────────────────────
# TIME-SERIES HISTORY (rolling, in-memory — for charts)
# Keeps the last HISTORY_MAX snapshots (one per tick)
# ─────────────────────────────────────────────────────────────
HISTORY_MAX = 60   # rolling window of 60 ticks

class HistoryStore:
    def __init__(self):
        self.snapshots = deque(maxlen=HISTORY_MAX)  # [{tick, queues, timestamp}]
        self.wait_samples = []                       # raw wait-time values (all-time)

    def record_tick(self, system: 'ElectionSystem'):
        self.snapshots.append({
            "tick":      system.tick_count,
            "timestamp": datetime.now().strftime("%H:%M:%S"),
            "queues":    [b.queue_size() for b in system.booths],
        })

    def record_processed(self, wait_min: float):
        self.wait_samples.append(round(wait_min, 1))
        if len(self.wait_samples) > 500:
            self.wait_samples = self.wait_samples[-500:]

    def queue_history(self, num_booths):
        """Returns {labels:[...], datasets:[{label, data:[...]}]}"""
        labels   = [s["timestamp"] for s in self.snapshots]
        datasets = []
        for i in range(num_booths):
            datasets.append({
                "label": f"Booth {i+1}",
                "data":  [s["queues"][i] if i < len(s["queues"]) else 0
                          for s in self.snapshots]
            })
        return {"labels": labels, "datasets": datasets}

    def wait_distribution(self):
        """Returns histogram buckets {labels, counts}."""
        buckets = [0, 5, 10, 15, 20, 30, 45, 60]
        labels  = [f"{buckets[i]}-{buckets[i+1]}m" for i in range(len(buckets)-1)] + ["60m+"]
        counts  = [0] * len(labels)
        for w in self.wait_samples:
            placed = False
            for i in range(len(buckets)-1):
                if w < buckets[i+1]:
                    counts[i] += 1
                    placed = True
                    break
            if not placed:
                counts[-1] += 1
        return {"labels": labels, "counts": counts}

history = HistoryStore()

# ─────────────────────────────────────────────────────────────
# ELECTION SYSTEM STATE (In-Memory, mirrors C structs)
# ─────────────────────────────────────────────────────────────
class Voter:
    def __init__(self, voter_id, name, priority=False):
        self.voter_id      = voter_id
        self.name          = name
        self.priority      = priority   # True = senior/disabled/pregnant
        self.arrival_time  = time.time()
        self.assigned_booth = -1
        self.wait_time     = 0.0
        self.processed     = False

    def to_dict(self):
        return {
            "voter_id":      self.voter_id,
            "name":          self.name,
            "priority":      self.priority,
            "arrival_time":  datetime.fromtimestamp(self.arrival_time).strftime("%H:%M:%S"),
            "assigned_booth": self.assigned_booth,
            "wait_time":     round(self.wait_time, 1),
            "processed":     self.processed
        }


class BoothStats:
    def __init__(self):
        self.voters_processed   = 0
        self.total_wait_time    = 0.0
        self.peak_queue_size    = 0
        self.priority_processed = 0

    def avg_wait(self):
        if self.voters_processed == 0:
            return 0.0
        return self.total_wait_time / self.voters_processed


class Booth:
    def __init__(self, booth_id, officer_name):
        self.booth_id     = booth_id
        self.officer_name = officer_name
        self.is_open      = True
        self.queue        = deque()   # front = left, rear = right
        self.stats        = BoothStats()

    def queue_size(self):
        return len(self.queue)

    def is_full(self):
        return len(self.queue) >= MAX_QUEUE_SIZE

    def is_empty(self):
        return len(self.queue) == 0

    def efficiency(self):
        processed = self.stats.voters_processed
        in_queue  = self.queue_size()
        total     = processed + in_queue
        if total == 0:
            return 0.0
        return (processed / total) * 100.0

    def to_dict(self):
        return {
            "booth_id":     self.booth_id,
            "officer_name": self.officer_name,
            "is_open":      self.is_open,
            "queue_size":   self.queue_size(),
            "queue":        [v.to_dict() for v in self.queue],
            "max_queue":    MAX_QUEUE_SIZE,
            "stats": {
                "voters_processed":   self.stats.voters_processed,
                "avg_wait":           round(self.stats.avg_wait(), 1),
                "peak_queue_size":    self.stats.peak_queue_size,
                "priority_processed": self.stats.priority_processed,
                "efficiency":         round(self.efficiency(), 1)
            }
        }


class Analytics:
    def __init__(self):
        self.total_voters_arrived   = 0
        self.total_voters_processed = 0
        self.duplicates_detected    = 0
        self.waitlist_count         = 0
        self.total_wait_time_all    = 0.0
        self.peak_queue_size        = 0
        self.peak_waitlist_size     = 0
        self.session_start          = time.time()

    def avg_wait(self):
        if self.total_voters_processed == 0:
            return 0.0
        return self.total_wait_time_all / self.total_voters_processed

    def session_duration_min(self):
        return (time.time() - self.session_start) / 60.0

    def to_dict(self):
        return {
            "total_arrived":   self.total_voters_arrived,
            "total_processed": self.total_voters_processed,
            "duplicates":      self.duplicates_detected,
            "waitlist_total":  self.waitlist_count,
            "avg_wait":        round(self.avg_wait(), 2),
            "peak_queue":      self.peak_queue_size,
            "peak_waitlist":   self.peak_waitlist_size,
            "session_start":   datetime.fromtimestamp(self.session_start).strftime("%Y-%m-%d %H:%M:%S"),
            "session_duration": round(self.session_duration_min(), 1),
            "in_queues":       self.total_voters_arrived - self.total_voters_processed,
        }


class ElectionSystem:
    def __init__(self, num_booths):
        self.num_booths = min(max(num_booths, 1), MAX_BOOTHS)
        self.booths     = [
            Booth(i + 1, DEFAULT_OFFICERS[i])
            for i in range(self.num_booths)
        ]
        self.waitlist   = deque()
        self.analytics  = Analytics()
        self.voted_ids  = set()   # Hash table (Python set = O(1) lookup)
        self.tick_count = 0

    def find_best_booth(self):
        """Greedy load balancing — pick the open booth with shortest queue."""
        best      = -1
        min_size  = MAX_QUEUE_SIZE + 1
        min_wait  = float('inf')

        for i, booth in enumerate(self.booths):
            if not booth.is_open or booth.is_full():
                continue
            sz = booth.queue_size()
            wt = booth.stats.total_wait_time
            if sz < min_size or (sz == min_size and wt < min_wait):
                best     = i
                min_size = sz
                min_wait = wt

        return best

    def assign_voter(self, voter):
        """
        Returns:
          1  = assigned to booth
          2  = placed in waitlist
          0  = duplicate
         -1  = system full
        """
        # Duplicate check
        if voter.voter_id in self.voted_ids:
            self.analytics.duplicates_detected += 1
            _log(f"DUPLICATE: {voter.name} ({voter.voter_id}) rejected", "danger")
            return 0

        best = self.find_best_booth()

        if best != -1:
            voter.assigned_booth = best
            self.booths[best].queue.append(voter)
            self.voted_ids.add(voter.voter_id)

            sz = self.booths[best].queue_size()
            if sz > self.booths[best].stats.peak_queue_size:
                self.booths[best].stats.peak_queue_size = sz
            if sz > self.analytics.peak_queue_size:
                self.analytics.peak_queue_size = sz

            self.analytics.total_voters_arrived += 1
            _log(f"ASSIGNED: {voter.name} ({voter.voter_id}) -> Booth {best+1} [Queue: {sz}]",
                 "success", "priority" if voter.priority else "normal")
            return 1

        # Try waitlist
        if len(self.waitlist) < MAX_WAITLIST:
            voter.assigned_booth = -1
            self.waitlist.append(voter)
            self.voted_ids.add(voter.voter_id)

            self.analytics.total_voters_arrived += 1
            self.analytics.waitlist_count += 1

            wl_sz = len(self.waitlist)
            if wl_sz > self.analytics.peak_waitlist_size:
                self.analytics.peak_waitlist_size = wl_sz

            _log(f"WAITLIST: {voter.name} ({voter.voter_id}) [WL size: {wl_sz}]", "warning")
            return 2

        _log(f"FULL: {voter.name} ({voter.voter_id}) rejected -- system at capacity", "danger")
        return -1

    def process_booth(self, booth_index):
        """Process (dequeue) one voter from a booth. Returns True if processed."""
        if booth_index < 0 or booth_index >= self.num_booths:
            return False
        booth = self.booths[booth_index]
        if not booth.is_open or booth.is_empty():
            return False

        voter = booth.queue.popleft()
        voter.processed = True

        now      = time.time()
        wait_min = (now - voter.arrival_time) / 60.0
        wait_min += 2.0 * (booth.stats.voters_processed + 1)
        voter.wait_time = max(wait_min, 0.0)

        booth.stats.voters_processed   += 1
        booth.stats.total_wait_time    += voter.wait_time
        if voter.priority:
            booth.stats.priority_processed += 1

        self.analytics.total_voters_processed += 1
        self.analytics.total_wait_time_all    += voter.wait_time

        # Record for wait-time histogram
        history.record_processed(voter.wait_time)

        _log(f"VOTED: {voter.name} finished at Booth {booth.booth_id} | Wait: {voter.wait_time:.1f} min",
             "info")

        self.drain_waitlist()
        return True

    def process_all_booths(self):
        """One time tick — process one voter per open booth."""
        self.tick_count += 1
        processed = 0
        for i in range(self.num_booths):
            if self.process_booth(i):
                processed += 1
        _log(f"TICK #{self.tick_count}: Processed {processed} voter(s) across all booths", "info")
        return processed

    def drain_waitlist(self):
        """Move voters from waitlist to available booth slots."""
        moved = 0
        while self.waitlist:
            best = self.find_best_booth()
            if best == -1:
                break
            voter = self.waitlist.popleft()
            voter.assigned_booth = best
            self.booths[best].queue.append(voter)
            _log(f"WAITLIST->BOOTH: {voter.name} moved to Booth {best+1}", "info")
            moved += 1
        return moved

    def to_dict(self):
        return {
            "num_booths": self.num_booths,
            "booths":     [b.to_dict() for b in self.booths],
            "waitlist":   [v.to_dict() for v in self.waitlist],
            "waitlist_size": len(self.waitlist),
            "analytics":  self.analytics.to_dict(),
            "tick_count": self.tick_count,
        }


# ─────────────────────────────────────────────────────────────
# GLOBAL STATE
# ─────────────────────────────────────────────────────────────
sys_state: ElectionSystem = ElectionSystem(3)   # Default 3 booths


def _log(message, level="info", voter_type=None):
    """Append to the global activity log (keep last 100 entries)."""
    entry = {
        "time":       datetime.now().strftime("%H:%M:%S"),
        "message":    message,
        "level":      level,
        "voter_type": voter_type
    }
    activity_log.append(entry)
    if len(activity_log) > 100:
        activity_log.pop(0)


def generate_random_voter():
    """Generate a randomised Voter (mirrors simulation.c)."""
    vid      = "VT" + "".join(random.choices(string.digits, k=6))
    name     = random.choice(FIRST_NAMES) + " " + random.choice(LAST_NAMES)
    priority = random.random() < 0.25   # 25% chance
    return Voter(vid, name, priority)


# ─────────────────────────────────────────────────────────────
# ROUTES
# ─────────────────────────────────────────────────────────────
@app.route("/")
def index():
    return render_template("index.html", state=sys_state.to_dict())


@app.route("/api/state")
def api_state():
    return jsonify({
        "system": sys_state.to_dict(),
        "log":    list(reversed(activity_log[-30:]))
    })


@app.route("/api/init", methods=["POST"])
def api_init():
    global sys_state, activity_log
    data       = request.get_json(force=True)
    num_booths = int(data.get("num_booths", 3))
    sys_state  = ElectionSystem(num_booths)
    activity_log = []
    _log(f"INIT: System initialised with {num_booths} booth(s)", "success")
    return jsonify({"ok": True, "system": sys_state.to_dict()})


@app.route("/api/add_voter", methods=["POST"])
def api_add_voter():
    data     = request.get_json(force=True)
    voter_id = data.get("voter_id", "").strip()
    name     = data.get("name", "").strip()
    priority = bool(data.get("priority", False))

    if not voter_id or not name:
        return jsonify({"ok": False, "message": "Voter ID and Name are required."}), 400

    voter  = Voter(voter_id, name, priority)
    result = sys_state.assign_voter(voter)

    msgs = {
        1:  ("Voter assigned to a booth.", "success"),
        2:  ("Voter added to central waitlist.", "warning"),
        0:  ("Duplicate voter ID detected — entry rejected.", "danger"),
        -1: ("System is full. Try processing some voters first.", "danger")
    }
    msg, level = msgs.get(result, ("Unknown result.", "info"))
    return jsonify({"ok": result in (1, 2), "result": result, "message": msg,
                    "system": sys_state.to_dict()})


@app.route("/api/simulate", methods=["POST"])
def api_simulate():
    data  = request.get_json(force=True)
    count = int(data.get("count", 10))
    count = max(1, min(count, 50))

    assigned = waitlisted = duplicates = full = 0
    for _ in range(count):
        v = generate_random_voter()
        r = sys_state.assign_voter(v)
        if r == 1:  assigned   += 1
        elif r == 2: waitlisted += 1
        elif r == 0: duplicates += 1
        else:        full       += 1

    _log(f"BATCH SIM: {count} voters -- {assigned} to booths, {waitlisted} waitlist, {duplicates} dupes, {full} dropped", "info")
    return jsonify({
        "ok": True,
        "summary": {
            "generated":  count,
            "assigned":   assigned,
            "waitlisted": waitlisted,
            "duplicates": duplicates,
            "full":       full
        },
        "system": sys_state.to_dict()
    })


@app.route("/api/tick", methods=["POST"])
def api_tick():
    processed = sys_state.process_all_booths()
    # Snapshot queue lengths for chart history
    history.record_tick(sys_state)
    return jsonify({
        "ok":       True,
        "processed": processed,
        "system":   sys_state.to_dict()
    })


@app.route("/api/history")
def api_history():
    """Returns rolling queue-length time-series for Chart.js line chart."""
    return jsonify(history.queue_history(sys_state.num_booths))


@app.route("/api/wait_distribution")
def api_wait_distribution():
    """Returns wait-time histogram buckets for Chart.js bar chart."""
    return jsonify(history.wait_distribution())


@app.route("/api/booth/<int:booth_id>/toggle", methods=["POST"])
def api_toggle_booth(booth_id):
    idx = booth_id - 1
    if idx < 0 or idx >= sys_state.num_booths:
        return jsonify({"ok": False, "message": "Invalid booth ID"}), 400

    booth = sys_state.booths[idx]
    booth.is_open = not booth.is_open
    state = "OPEN" if booth.is_open else "CLOSED"
    _log(f"BOOTH {booth_id} ({booth.officer_name}) status changed to {state}", "info")
    return jsonify({"ok": True, "is_open": booth.is_open, "system": sys_state.to_dict()})


@app.route("/api/log")
def api_log():
    return jsonify(list(reversed(activity_log)))


@app.route("/api/reset", methods=["POST"])
def api_reset():
    global sys_state, activity_log, history
    num_booths  = sys_state.num_booths
    sys_state   = ElectionSystem(num_booths)
    activity_log = []
    history      = HistoryStore()
    _log(f"RESET: System reset with {num_booths} booth(s)", "warning")
    return jsonify({"ok": True, "system": sys_state.to_dict()})


if __name__ == "__main__":
    _log(f"INIT: System ready with {sys_state.num_booths} booth(s)", "success")
    app.run(debug=True, port=5000)
