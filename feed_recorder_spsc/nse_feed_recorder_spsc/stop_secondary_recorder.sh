#!/usr/bin/env bash
# Stops the secondary recorder started by run_secondary_recorder.sh.
# Sends SIGTERM (via sudo, the recorder runs as root) so it drains its queues and flushes its files,
# and waits for it to exit. Needs the sudoers rule for /usr/bin/kill in /etc/sudoers.d/nse_recorder.

LOG_DIR="/home/admin/live/logs/recording/udp_recorder"
PID_FILE="${LOG_DIR}/secondary_recorder.pid"
WAIT_SEC=120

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
if ! sudo -n /usr/bin/kill -TERM "${PID}"; then
    echo "$(date '+%F %T') sudo kill failed: add the NOPASSWD rule for /usr/bin/kill to /etc/sudoers.d/nse_recorder" >&2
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
