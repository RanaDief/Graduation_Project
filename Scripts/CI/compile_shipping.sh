#!/usr/bin/env bash
# Compiles the game's C++ in the Shipping configuration (no cook, no package).
#
#   Scripts/CI/compile_shipping.sh
#
# Shipping compiles logging and debug code out, so code that builds in the editor can
# still fail here (NO_LOGGING, UE_BUILD_SHIPPING). Takes seconds when nothing changed.
# Engine: $UE_ROOT, default /opt/unreal-engine. Docs: Docs/Tech/CI-CD.md
set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
UE_ROOT="${UE_ROOT:-/opt/unreal-engine}"

"$UE_ROOT/Engine/Build/BatchFiles/Linux/Build.sh" WordsWeNeverSaid Linux Shipping \
    -Project="$PROJECT_DIR/WordsWeNeverSaid.uproject" -WaitMutex
