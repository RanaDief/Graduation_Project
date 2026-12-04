#!/usr/bin/env bash
# Builds, cooks and packages Words We Never Said for Linux.
#
#   Scripts/BuildGame.sh [Development|Shipping] [--clean]
#
# Development (default) keeps logging and the console for testing.
# Shipping is the release build: no console, no logging, no debug files.
# --clean rebuilds the code and recooks all content from scratch.
#
# Output:  Packaged/Linux-<Config>/   (git-ignored)
# Log:     Packaged/Logs/BuildGame-Linux-<Config>-<time>.log
# Engine:  $UE_ROOT, default /opt/unreal-engine
#
# Close the editor first: it holds files the cooker needs.
# Docs: Docs/Tech/Rendering-and-Builds.md
set -euo pipefail

CONFIG="Development"
CLEAN=()
for arg in "$@"; do
    case "$arg" in
        Development|Shipping) CONFIG="$arg" ;;
        --clean) CLEAN=(-clean) ;;
        -h|--help) sed -n '2,15p' "$0"; exit 0 ;;
        *) echo "Unknown argument: $arg (use Development, Shipping or --clean)" >&2; exit 2 ;;
    esac
done

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PROJECT="$PROJECT_DIR/WordsWeNeverSaid.uproject"
UE_ROOT="${UE_ROOT:-/opt/unreal-engine}"
UAT="$UE_ROOT/Engine/Build/BatchFiles/RunUAT.sh"

if [[ ! -x "$UAT" ]]; then
    echo "RunUAT not found at $UAT. Set UE_ROOT to your Unreal Engine 5.8 folder." >&2
    exit 1
fi
if pgrep -f "UnrealEditor $PROJECT" >/dev/null 2>&1 || pgrep -f "UnrealEditor \"$PROJECT\"" >/dev/null 2>&1; then
    echo "The editor has this project open. Close it, then build again." >&2
    exit 1
fi

OUT="$PROJECT_DIR/Packaged/Linux-$CONFIG"
LOG_DIR="$PROJECT_DIR/Packaged/Logs"
mkdir -p "$LOG_DIR"
LOG="$LOG_DIR/BuildGame-Linux-$CONFIG-$(date +%Y%m%d-%H%M%S).log"

# UAT writes the cook log under Engine/Programs/AutomationTool/Saved by default, which
# fails on a read-only engine install (/opt, distro packages). Keep it with our logs.
export uebp_EngineSavedFolder="$LOG_DIR/UAT"
export uebp_LogFolder="$LOG_DIR/UAT"
mkdir -p "$uebp_LogFolder"

EXTRA=()
if [[ "$CONFIG" == "Shipping" ]]; then
    EXTRA=(-nodebuginfo)
fi

echo "Building $CONFIG for Linux -> $OUT"
echo "Log: $LOG"
START=$(date +%s)

COMMON=(-project="$PROJECT" -platform=Linux -clientconfig="$CONFIG"
    -stage -package -pak -iostore -compressed
    -archive -archivedirectory="$OUT"
    -unattended -utf8output -nop4 "${EXTRA[@]}")

set +e
"$UAT" BuildCookRun "${COMMON[@]}" -build -cook "${CLEAN[@]}" 2>&1 | tee "$LOG"
STATUS=${PIPESTATUS[0]}

# Known engine issue: the cook finishes ("Success - 0 error(s)", log closed) and then the
# cook process crashes while unloading editor plugins (Signal 11, exit 139). UAT then stops
# with exit 25 before packaging. The cooked content is complete, so package it without
# cooking again. A cook that reported errors still fails.
if [[ $STATUS -eq 25 ]] && grep -q "ExitCode=139" "$LOG" \
    && grep -q "Success - 0 error(s)" "$LOG"; then
    echo
    echo "The cook succeeded but its process crashed on exit (known engine issue). Packaging the cooked content."
    "$UAT" BuildCookRun "${COMMON[@]}" -skipbuild -skipcook 2>&1 | tee -a "$LOG"
    STATUS=${PIPESTATUS[0]}
fi
set -e

MINUTES=$(( ($(date +%s) - START) / 60 ))
ERRORS=$(grep -cE "^(LogCook|LogInit|LogStreaming|UATHelper|PackagingResults).*Error:|^ERROR:" "$LOG" || true)
WARNINGS=$(grep -cE "(LogCook|PackagingResults).*Warning:" "$LOG" || true)

echo
if [[ $STATUS -ne 0 ]]; then
    echo "BUILD FAILED (exit $STATUS) after ${MINUTES} min. Errors in the log:"
    grep -E "Error:|ERROR:|Exception" "$LOG" | tail -20
    COOK_LOG=$(ls -t "$uebp_LogFolder"/Cook-*.txt 2>/dev/null | head -1 || true)
    if [[ -n "$COOK_LOG" ]]; then
        echo "Cook log: $COOK_LOG"
        grep -E "Error:|Fatal" "$COOK_LOG" | tail -20
    fi
    exit "$STATUS"
fi

echo "Build succeeded in ${MINUTES} min: $ERRORS cook errors, $WARNINGS cook warnings."
echo "Run it with: \"$OUT/WordsWeNeverSaid.sh\""
if [[ $ERRORS -gt 0 ]]; then
    echo "Cook errors found; check them before sharing this build:"
    grep -E "^(LogCook|PackagingResults).*Error:|^ERROR:" "$LOG" | tail -20
    exit 3
fi
