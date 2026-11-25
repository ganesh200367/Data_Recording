
#!/bin/bash

ulimit -Sn 500000

NUM_STREAMS=5
NUM_DAYS=1
#START_DATE=$(date -d "yesterday" +"%Y%m%d")

#START_DATE=$(date +"%Y%m%d")
START_DATE="20251006"
echo "Start date: $START_DATE"

for ((d=0; d<$NUM_DAYS; d++)); do
    DATE=$(date -d "$START_DATE +$d days" +%Y%m%d)
    echo "Processing date: $DATE"

    for ((s=1; s<=$NUM_STREAMS; s++)); do
        LOG_FILE="/home/kganesh/cm/debug/token_${DATE}.log"

        echo "[INFO] Starting stream $s for date $DATE" | tee -a "$LOG_FILE"

        /home/kganesh/cm/cm_token_wb1 "$DATE" "$s" /home/kganesh/cm/config.json >> "$LOG_FILE" 2>&1 &

        # Optional: verify process started
        sleep 1  # small delay to prevent system overload

        # Limit to number of available cores
        while (( $(jobs -r | wc -l) >= $(nproc) )); do
            wait -n
        done
    done
done

wait  # Wait for all background jobs to finish

echo "✅ All processes completed."
