#!/usr/bin/env python3

import os
import sys
import csv
import subprocess
from datetime import datetime, timezone
from multiprocessing import Pool, Lock

# ===================== CONFIG =====================
BASE_PATH = "/DATA/live/data_simulation/fo/instances"

ISSUE_BASE_PATH = "/DATA/live/data_simulation_sanity/fo"   # <-- CHANGE THIS BASE ISSUE DIRECTORY

START_TIME = "09:07:01"
END_TIME   = "15:30:00"

EPOCH_1980_OFFSET = 315532800
MAX_JOBS = 50
# =================================================

log_lock = Lock()


def get_issue_file(date_str: str):
    """
    Returns:
    /path/YYYYMMDD/issue_gen.csv
    """
    date_dir = os.path.join(ISSUE_BASE_PATH, date_str)
    os.makedirs(date_dir, exist_ok=True)
    return os.path.join(date_dir, "issue_gen.csv")


def log_issue(date_str: str, sim_name: str, issue: str, extra: str = ""):
    """Process-safe CSV logging"""
    issue_file = get_issue_file(date_str)

    with log_lock:
        file_exists = os.path.isfile(issue_file)

        with open(issue_file, "a", newline="") as f:
            writer = csv.writer(f)

            # write header only once
            if not file_exists:
                writer.writerow(
                    ["date", "sim_name", "issue_type", "extra_info"]
                )

            writer.writerow([date_str, sim_name, issue, extra])


def compute_expected_epochs(date_str: str):
    """UTC → 1980 epoch"""
    start_dt = datetime.strptime(
        f"{date_str} {START_TIME}", "%Y%m%d %H:%M:%S"
    ).replace(tzinfo=timezone.utc)

    end_dt = datetime.strptime(
        f"{date_str} {END_TIME}", "%Y%m%d %H:%M:%S"
    ).replace(tzinfo=timezone.utc)

    start_ep = int(start_dt.timestamp()) - EPOCH_1980_OFFSET
    end_ep   = int(end_dt.timestamp()) - EPOCH_1980_OFFSET

    return start_ep, end_ep


def run_sanity(args):
    sim_dir, date_str, exp_start, exp_end = args
    sim_name = os.path.basename(sim_dir)

    process_log = os.path.join(sim_dir, "process.log")
    combined_csv = os.path.join(sim_dir, "combined.csv")

    # ---- CHECK 1: process.log ----
    if not os.path.isfile(process_log):
        log_issue(date_str, sim_name, "process_log_missing")
        return

    if subprocess.run(
        ["grep", "-q", "END SIM:", process_log]
    ).returncode != 0:
        log_issue(date_str, sim_name, "end_sim_not_found")

    # ---- CHECK 2: combined.csv ----
    if not os.path.isfile(combined_csv) or os.path.getsize(combined_csv) == 0:
        log_issue(date_str, sim_name, "combined_csv_missing_or_empty")
        return

    try:
        with open(combined_csv, newline="") as f:
            reader = csv.reader(f)
            header = next(reader, None)   # skip header
            first_row = next(reader, None)

            if not first_row:
                log_issue(date_str, sim_name, "csv_no_data")
                return

            first_epoch = int(first_row[0])

        # fast last-line read
        with open(combined_csv, "rb") as f:
            f.seek(-2, os.SEEK_END)
            while f.read(1) != b"\n":
                f.seek(-2, os.SEEK_CUR)
            last_line = f.readline().decode().strip()
            last_epoch = int(last_line.split(",")[0])

    except Exception as e:
        log_issue(date_str, sim_name, "csv_parse_error", str(e))
        return

    # ---- CHECK 3: EPOCHS ----
    if first_epoch != exp_start:
        log_issue(
            date_str,
            sim_name,
            "start_epoch_mismatch",
            str(first_epoch),
        )

    if last_epoch != exp_end:
        log_issue(
            date_str,
            sim_name,
            "end_epoch_mismatch",
            str(last_epoch),
        )


def main():
    if len(sys.argv) < 2:
        print("Usage: python3 sim_sanity.py YYYYMMDD")
        sys.exit(1)

    date_str = sys.argv[1]
    day_dir = os.path.join(BASE_PATH, f"day_{date_str}")

    if not os.path.isdir(day_dir):
        print(f"ERROR: Directory not found → {day_dir}")
        sys.exit(1)

    exp_start, exp_end = compute_expected_epochs(date_str)

    sim_dirs = [
        os.path.join(day_dir, d)
        for d in os.listdir(day_dir)
        if d.startswith("sim_") and os.path.isdir(os.path.join(day_dir, d))
    ]

    if not sim_dirs:
        log_issue(date_str, "ALL", "no_sim_instances_found")
        print(f"❌ No sim instances present for date: {date_str}")
        sys.exit(1)

    args = [(d, date_str, exp_start, exp_end) for d in sim_dirs]

    with Pool(processes=MAX_JOBS) as pool:
        pool.map(run_sanity, args)

    issue_file = get_issue_file(date_str)

    if os.path.exists(issue_file):
        print(f"Issues logged in → {issue_file}")
    else:
        print("✅ NO ISSUES FOUND")


if __name__ == "__main__":
    main()

