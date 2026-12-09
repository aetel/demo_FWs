#!/bin/sh
# Uso: tests/host/run.sh <proyecto> <target>   (compila el proyecto real contra el HAL de PC y lo ejecuta)
set -e
P=${1:?proyecto}
T=${2:-f429}
R=$(cd "$(dirname "$0")/../.." && pwd)
OUT=$R/build/host
mkdir -p "$OUT"

SRCS=$(cd "$R/projects/$P" && ls src/*.c | grep -v main.c)
INC="-I$R/hal -I$R/drivers -I$R/drivers/gfx -I$R/drivers/display -I$R/drivers/ina226 -I$R/drivers/ms5607 -I$R/drivers/ltc2959 -I$R/projects/$P/src -I$R/projects/$P/target/$T -I$R/tests/host"
DRV=$(cd "$R" && find drivers -name '*.c' | sort -u)
CS=""; for s in $SRCS; do CS="$CS $R/projects/$P/$s"; done
for d in $DRV; do CS="$CS $R/$d"; done
gcc -std=c99 -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wno-missing-field-initializers -g -o "$OUT/$P-$T" $INC $CS "$R/tests/host/hal_host.c" "$R/tests/host/scenario_$P.c" -lm
"$OUT/$P-$T"
