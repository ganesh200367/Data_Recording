#!/usr/bin/env bash
# Stops the secondary recorder started by run_secondary_recorder.sh.
# Sends SIGTERM (via sudo, the recorder runs as root) so it drains its queues and flushes its files,
# and waits for it to exit. sudo gets its password from SUDO_PASS below (keep this file chmod 700).

LOG_DIR="/home/admin/live/logs/recording/udp_recorder"
PID_FILE="${LOG_DIR}/secondary_recorder.pid"
WAIT_SEC=120
# Password of the user running this script, fed to sudo -S. Keep this file chmod 700.
SUDO_PASS="CHANGE_ME"

running() { ps -p "$1" > /dev/null 2>&1; }

if [[ ! -f "${PID_FILE}" ]]; then
    echo "$(date '+%F %T') no PID file ${PID_FILE}, nothing to stop"
    exit 0
fi
PID="$(cat "${PID_FILE}")"
if ! running "${PID}"; then
    echo "$(date '+%F %T') recorder PID ${PID} is not running"
    rm -f "${PID_FILE}"
    exit 0
fi

echo "$(date '+%F %T') stopping recorder PID ${PID}"
if ! sudo -S -p '' /usr/bin/kill -TERM "${PID}" <<< "${SUDO_PASS}"; then
    echo "$(date '+%F %T') sudo kill failed: check SUDO_PASS in this script" >&2
    exit 1
fi
for ((i = 0; i < WAIT_SEC; i++)); do
    if ! running "${PID}"; then
        echo "$(date '+%F %T') recorder stopped"
        rm -f "${PID_FILE}"
        exit 0
    fi
    sleep 1
done
echo "$(date '+%F %T') recorder PID ${PID} still running after ${WAIT_SEC} s; NOT killed, check it" >&2
exit 1
