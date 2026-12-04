#!/usr/bin/env bash
# Starts the NSE feed recorder with the secondary-source config as root (via sudo), in the background,
# with all output (stdout + stderr) written to a dated log file.
# Run it as admin, by hand or from admin's crontab. Needs the sudoers rule in
# /etc/sudoers.d/nse_recorder (see README / deployment notes) so sudo does not ask for a password.
#
#   ./run_secondary_recorder.sh
#   stop:  ./stop_secondary_recorder.sh

BIN="/home/admin/live/recording/udp_recorder/nse_feed_recorder_spsc"
CONFIG="/home/admin/live/recording/udp_recorder/secondary_config.json"
LOG_DIR="/home/admin/live/logs/recording/udp_recorder"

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
# sudo -n: never prompt (cron has no terminal). The PID saved is sudo's; sudo passes SIGTERM on to the recorder.
nohup sudo -n "${BIN}" "${CONFIG}" >> "${LOG_FILE}" 2>&1 &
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
