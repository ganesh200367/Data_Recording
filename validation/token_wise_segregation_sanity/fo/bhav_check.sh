#!/bin/bash

# Usage:
# ./check_match.sh 20260508

DATE="$1"

if [[ -z "$DATE" ]]; then
    echo "Usage: $0 YYYYMMDD"
    exit 1
fi

###############################################################################
# Base Paths
###############################################################################

BHAVCOPY_BASE="/devops/reference_files"
SECONDARY_BASE="/DATA/live/token_wise_segregation/fo/live_logs"

###############################################################################
# Bhavcopy File
###############################################################################

BHAVCOPY_FILE="$BHAVCOPY_BASE/$DATE/BhavCopy_NSE_FO_0_0_0_${DATE}_F_0000.csv"

###############################################################################
# Secondary Directory
###############################################################################

SECONDARY_DIR="$SECONDARY_BASE/$DATE"

###############################################################################
# Log Directory / File
###############################################################################

LOG_DIR="./$DATE"
LOG_FILE="$LOG_DIR/TradeQtySanity.txt"

###############################################################################
# Logging Function
###############################################################################

log() {

    # create only when first log comes
    if [[ ! -d "$LOG_DIR" ]]; then
        mkdir -p "$LOG_DIR"
    fi

    echo "[$(date '+%Y-%m-%d %H:%M:%S')] $*" | tee -a "$LOG_FILE"
}

###############################################################################
# Validate paths
###############################################################################

if [[ ! -f "$BHAVCOPY_FILE" ]]; then
    log "Bhavcopy file missing: $BHAVCOPY_FILE"
    exit 1
fi

if [[ ! -d "$SECONDARY_DIR" ]]; then
    log "Secondary directory missing: $SECONDARY_DIR"
    exit 1
fi

###############################################################################
# Step 1:
# Load ONLY positive contracts from bhavcopy
#
# token -> TtlTradgVol * NewBrdLotQty
###############################################################################

declare -A bhav_qty

loaded_bhav_tokens=0

while IFS=',' read -r \
TradDt BizDt Sgmt Src FinInstrmTp FinInstrmId ISIN TckrSymb \
SctySrs XpryDt FininstrmActlXpryDt StrkPric OptnTp FinInstrmNm \
OpnPric HghPric LwPric ClsPric LastPric PrvsClsgPric UndrlygPric \
SttlmPric OpnIntrst ChngInOpnIntrst TtlTradgVol TtlTrfVal \
TtlNbOfTxsExctd SsnId NewBrdLotQty Rest
do

    # Skip header
    [[ "$FinInstrmId" == "FinInstrmId" ]] && continue

    ###########################################################################
    # Load only positive traded volume contracts
    ###########################################################################

    if (( TtlTradgVol > 0 )); then

        bhav_qty["$FinInstrmId"]=$(( TtlTradgVol * NewBrdLotQty ))

        ((loaded_bhav_tokens++))

        #######################################################################
        # Debug first few loaded tokens
        #######################################################################

        if (( loaded_bhav_tokens <= 10 )); then
            echo "[BHAV LOAD] Token=$FinInstrmId Qty=${bhav_qty[$FinInstrmId]}"
        fi
    fi

done < "$BHAVCOPY_FILE"

echo "Loaded Positive Bhavcopy Tokens: ${#bhav_qty[@]}"

###############################################################################
# Step 2:
# Load secondary file positive qty only
###############################################################################

declare -A secondary_qty

loaded_secondary_tokens=0

for file in "$SECONDARY_DIR"/*
do

    [[ ! -f "$file" ]] && continue

    echo "Loading Secondary File: $file"

    while IFS=',' read -r token col2 col3 qty rest
    do

        #######################################################################
        # skip invalid qty
        #######################################################################

        [[ -z "$qty" ]] && continue

        #######################################################################
        # load only positive qty
        #######################################################################

        if (( qty > 0 )); then

            secondary_qty["$token"]="$qty"

            ((loaded_secondary_tokens++))

            ###################################################################
            # Debug first few loaded secondary tokens
            ###################################################################

            if (( loaded_secondary_tokens <= 10 )); then
                echo "[SECONDARY LOAD] Token=$token Qty=$qty"
            fi
        fi

    done < "$file"

done

echo "Loaded Positive Secondary Tokens: ${#secondary_qty[@]}"

###############################################################################
# Step 3:
# Match bhavcopy vs secondary
###############################################################################

match_count=0
mismatch_count=0
missing_count=0

for token in "${!bhav_qty[@]}"
do

    bhav_value="${bhav_qty[$token]}"
    secondary_value="${secondary_qty[$token]}"

    ###########################################################################
    # Token missing in secondary
    ###########################################################################

    if [[ -z "$secondary_value" ]]; then

        ((missing_count++))

        log "[MISSING ] Token=$token BhavQty=$bhav_value"

        continue
    fi

    ###########################################################################
    # Qty mismatch
    ###########################################################################

    if [[ "$bhav_value" != "$secondary_value" ]]; then

        ((mismatch_count++))

        log "[MISMATCH] Token=$token BhavQty=$bhav_value SecondaryQty=$secondary_value"

    else

        ((match_count++))

        #######################################################################
        # Debug first few matches
        #######################################################################

        if (( match_count <= 20 )); then
            echo "[MATCH   ] Token=$token Qty=$bhav_value"
        fi
    fi

done

###############################################################################
# Final Summary
###############################################################################

echo "======================================================="
echo "Date              : $DATE" 
echo "Bhavcopy Tokens   : ${#bhav_qty[@]}"
echo "Secondary Tokens  : ${#secondary_qty[@]}"
echo "Matched           : $match_count"
echo "Mismatch          : $mismatch_count"
echo "Missing Secondary : $missing_count"
echo "======================================================="
echo "Log File : $LOG_FILE"
echo "======================================================="
