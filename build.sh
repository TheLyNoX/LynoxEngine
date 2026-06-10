#!/bin/bash
source /etc/profile
export PATH="/mingw64/bin:$PATH"
cd "$(dirname "$0")"
qmake LynoxEngine.pro && mingw32-make -j$(nproc)