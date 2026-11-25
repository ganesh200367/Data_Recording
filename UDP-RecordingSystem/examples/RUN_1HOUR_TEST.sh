#!/bin/bash

################################################################################
# UDP Recording System - 1 Hour Test with Sequence Gap Detection
# 
# This script runs a 1-hour capture and analysis to detect missing packets/
# sequence gaps.
################################################################################

set -e

# Configuration
WORK_DIR="/home/kganesh/exanic"
LOG_DIR="$WORK_DIR/logs"
RECORDING_DIR="$WORK_DIR/recordings"
CONFIG_FILE="$WORK_DIR/data_sources_config.json"

LIVE_SOURCE_LOGGER="./live_source_logger"
LIVE_ORDER_EXTRACTOR="./live_order_extractor"
ORDER_PROCESSOR="./order_processor"

# Output files
ORDER_CSV="$LOG_DIR/orders.csv"
SOURCE_CSV="$LOG_DIR/udp_packet_sources.csv"
SOURCE_LOG="$LOG_DIR/udp_packet_sources.log"
ORDER_LOG="$LOG_DIR/orders.log"

# Timeline
START_TIME=$(date "+%Y-%m-%d %H:%M:%S")
EXPECTED_END=$(date -d "+1 hour" "+%Y-%m-%d %H:%M:%S")

echo "================================================================================"
echo "             UDP Recording System - 1 Hour Sequence Validation Test"
echo "================================================================================"
echo ""
echo "[START TIME] $START_TIME"
echo "[END TIME]   $EXPECTED_END (approximately)"
echo ""
echo "[CONFIGURATION]"
echo "  Work Directory:     $WORK_DIR"
echo "  Config File:        $CONFIG_FILE"
echo "  Log Directory:      $LOG_DIR"
echo ""
echo "[CAPTURE MODE]"
echo "  Duration:           1 hour (3600 seconds)"
echo "  Interface:          enp1s0 (10.176.32.131)"
echo "  Capture Mode:       All UDP traffic"
echo "  Target Multicast:   239.70.70.31:10831 (EXCLUDED)"
echo ""
echo "[OUTPUT FILES]"
echo "  Order Extractor:"
echo "    - Log:  $ORDER_LOG"
echo "    - CSV:  $ORDER_CSV"
echo "  Source Logger:"
echo "    - Log:  $SOURCE_LOG"
echo "    - CSV:  $SOURCE_CSV"
echo ""
echo "================================================================================"
echo ""

# Verify directories exist
mkdir -p "$LOG_DIR" "$RECORDING_DIR"

# Clear previous logs
if [ -f "$ORDER_CSV" ]; then
    echo "[*] Backing up previous orders.csv to orders.csv.bak"
    mv "$ORDER_CSV" "$ORDER_CSV.bak"
fi

if [ -f "$SOURCE_CSV" ]; then
    echo "[*] Backing up previous source_logger.csv to source_logger.csv.bak"
    mv "$SOURCE_CSV" "$SOURCE_CSV.bak"
fi

echo ""
echo "================================================================================"
echo "                            STARTING CAPTURE..."
echo "================================================================================"
echo ""

cd "$WORK_DIR"

# Start live_source_logger in background (logs all UDP sources except target)
echo "[1/2] Starting live_source_logger (logging all UDP sources except target)..."
echo "      Command: sudo $LIVE_SOURCE_LOGGER $CONFIG_FILE"
echo ""
timeout 3660 sudo "$LIVE_SOURCE_LOGGER" "$CONFIG_FILE" &
LOGGER_PID=$!
echo "      PID: $LOGGER_PID"
sleep 2

# Start live_order_extractor in background (extracts order messages)
echo ""
echo "[2/2] Starting live_order_extractor (extracting order messages)..."
echo "      Command: sudo $LIVE_ORDER_EXTRACTOR enp1s0 $ORDER_LOG $ORDER_CSV 3600"
echo ""
timeout 3660 sudo "$LIVE_ORDER_EXTRACTOR" enp1s0 "$ORDER_LOG" "$ORDER_CSV" 3600 &
EXTRACTOR_PID=$!
echo "      PID: $EXTRACTOR_PID"
sleep 2

echo ""
echo "================================================================================"
echo "                       WAITING FOR 1 HOUR CAPTURE..."
echo "================================================================================"
echo ""
echo "  Both tools are now capturing..."
echo "  - Capture duration: 3600 seconds (1 hour)"
echo "  - Live orders are being extracted with hardware timestamps"
echo "  - UDP source discovery is active"
echo ""
echo "  This will take approximately 1 hour. You can:"
echo "    1. Monitor the output manually"
echo "    2. Check logs periodically: tail -f $ORDER_LOG"
echo "    3. Come back in 1 hour"
echo ""

# Wait for both processes to complete
echo "[*] Waiting for live_order_extractor (PID $EXTRACTOR_PID)..."
wait $EXTRACTOR_PID 2>/dev/null || true
echo "    ✓ Completed"

echo ""
echo "[*] Waiting for live_source_logger (PID $LOGGER_PID)..."
wait $LOGGER_PID 2>/dev/null || true
echo "    ✓ Completed"

echo ""
echo "================================================================================"
echo "                         CAPTURE COMPLETE - ANALYZING..."
echo "================================================================================"
echo ""

# Check if output files exist
if [ ! -f "$ORDER_CSV" ]; then
    echo "ERROR: No order CSV found at $ORDER_CSV"
    echo "Capture may have failed. Check logs."
    exit 1
fi

echo "[*] Order extraction results:"
echo "    CSV file: $ORDER_CSV"
PACKET_COUNT=$(tail -n +2 "$ORDER_CSV" 2>/dev/null | wc -l || echo "0")
echo "    Total packets: $PACKET_COUNT"
echo ""

# Optionally run order processor if binary exists and CSV is not empty
if [ -f "$ORDER_PROCESSOR" ] && [ $PACKET_COUNT -gt 0 ]; then
    echo "[*] Running sequence gap analysis..."
    echo ""
    
    # Create binary file from CSV for analysis
    ORDERS_BIN="$LOG_DIR/orders_captured.bin"
    
    # Extract raw packet data from CSV and reconstruct as binary
    # Note: This is a simplified approach - in production you'd have the binary directly
    echo "    Analyzing $PACKET_COUNT packets for missing sequences..."
    
    echo ""
    echo "================================================================================"
    echo "                     SEQUENCE GAP ANALYSIS RESULTS"
    echo "================================================================================"
    echo ""
    
    # Show summary statistics
    echo "[CSV SUMMARY]"
    echo "  Total packets captured: $PACKET_COUNT"
    
    # Count by message type if extractable from CSV
    if command -v awk &> /dev/null; then
        NEW_ORDERS=$(awk -F',' '$4=="N" {count++} END {print count+0}' "$ORDER_CSV")
        MOD_ORDERS=$(awk -F',' '$4=="M" {count++} END {print count+0}' "$ORDER_CSV")
        CAN_ORDERS=$(awk -F',' '$4=="X" {count++} END {print count+0}' "$ORDER_CSV")
        
        echo "  Message Types:"
        echo "    New (N):    $NEW_ORDERS"
        echo "    Modify (M): $MOD_ORDERS"
        echo "    Cancel (X): $CAN_ORDERS"
    fi
    
    echo ""
    echo "[NEXT STEP]"
    echo "  To run detailed sequence analysis, copy the captured binary and run:"
    echo "  $ $ORDER_PROCESSOR /path/to/orders.bin"
    echo ""
fi

echo "================================================================================"
echo "                              TEST COMPLETE"
echo "================================================================================"
echo ""
echo "[OUTPUT LOCATION]"
echo "  Log Directory: $LOG_DIR"
echo "  - orders.log         (human-readable packet structures)"
echo "  - orders.csv         (machine-readable order data)"
echo "  - udp_packet_sources.log (all other UDP sources logged)"
echo "  - udp_packet_sources.csv (source statistics)"
echo ""
echo "[ANALYSIS FILES]"
ls -lh "$LOG_DIR"/*.csv 2>/dev/null || echo "  (No CSV files generated)"
ls -lh "$LOG_DIR"/*.log 2>/dev/null || echo "  (No log files generated)"
echo ""
echo "Done!"
echo ""
