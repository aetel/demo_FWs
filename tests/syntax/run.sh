#!/bin/sh
# Solo erratas: compila platform/stm32/hal_stm32.c con una cabecera falsa del HAL de ST (gcc -fsyntax-only).
R=$(cd "$(dirname "$0")/../.." && pwd)
for d in STM32F429xx STM32L432xx; do
	gcc -std=gnu11 -fsyntax-only -Wall -Wextra -D$d -I"$R/hal" -I"$R/tests/syntax" "$R/platform/stm32/hal_stm32.c" && echo "sintaxis $d ok" || exit 1
done
