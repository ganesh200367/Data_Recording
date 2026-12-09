#!/usr/bin/env bash
# Starts the NSE feed recorder with the secondary-source config as root (via sudo), in the background,
# with all output (stdout + stderr) written to a dated log file.
# Run it as admin, by hand or from admin's crontab. sudo gets its password from SUDO_PASS below
# (set it, and keep this file chmod 700 so only its owner can read it).
#
#   ./run_secondary_recorder.sh
#   stop:  ./stop_secondary_recorder.sh

BIN="/home/prod/live/recording/udp_recorder/fo/nse_feed_recorder_spsc"
CONFIG="/home/prod/live/recording/udp_recorder/fo/secondary_config.json"
LOG_DIR="/home/prod/live/logs/recording/udp_recorder/fo"
# Password of the user running this script, fed to sudo -S. Keep this file chmod 700.
SUDO_PASS="CHANGE_ME"

LOG_FILE="${LOG_DIR}/secondary_recorder_$(date +%Y%m%d_%H%M%S).log"
PID_FILE="${LOG_DIR}/secondary_recorder.pid"

mkdir -p "${LOG_DIR}" || exit 1

# Two recorders on the same config would write to the same files.
# (ps, not kill -0: admin may not signal the root-owned process)
if [[ -f "${PID_FILE}" ]] && ps -p "$(cat "${PID_FILE}")" > /dev/null 2>&1; then
    echo "Secondary recorder already running (PID $(cat "${PID_FILE}")). Not starting another." >&2
    exit 1
fi

cd "$(dirname "${BIN}")" || exit 1
# sudo -S reads the password from stdin (works under cron, no terminal); -p '' hides the prompt.
# The PID saved is sudo's; sudo passes SIGTERM on to the recorder.
# Each log line is prefixed with the local time it was written, e.g. "2026-12-07 11:28:22 <line>".
# Process substitution (not a pipe) keeps $! as sudo's PID; the stamper ignores SIGHUP like nohup does.
nohup sudo -S -p '' "${BIN}" "${CONFIG}" <<< "${SUDO_PASS}" > >(
    trap '' HUP
    while IFS= read -r line; do printf '%(%F %T)T %s\n' -1 "${line}"; done >> "${LOG_FILE}"
) 2>&1 &
PID=$!
echo "${PID}" > "${PID_FILE}"

# If sudo refused (password required) or the recorder failed at startup, it is gone within a moment.
sleep 2
if ! ps -p "${PID}" > /dev/null 2>&1; then
    rm -f "${PID_FILE}"
    echo "$(date '+%F %T') secondary recorder FAILED to start. Log ${LOG_FILE}:" >&2
    tail -n 20 "${LOG_FILE}" >&2
    exit 1
fi

echo "$(date '+%F %T') started secondary recorder, PID ${PID}"
echo "Log: ${LOG_FILE}"
