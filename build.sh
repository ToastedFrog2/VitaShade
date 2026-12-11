#!/bin/sh
set -eu
cd "$(dirname "$0")"
export VITASDK="${VITASDK:-$HOME/vitasdk}"
export PATH="$VITASDK/bin:$PATH"
cmake -S . -B build -G "Unix Makefiles" -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build --parallel 3
