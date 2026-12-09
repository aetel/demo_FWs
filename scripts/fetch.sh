#!/bin/sh
# Descarga el codigo de terceros (HAL de ST, CMSIS, lwIP) en third_party/ (hace falta git y red).
#   scripts/fetch.sh            todo
#   scripts/fetch.sh f4 l4      solo las familias indicadas (f4, l4, lwip)
# THIRD_PARTY=/ruta  cambia el destino. FORCE=1 vuelve a descargar.
# F4 y lwIP van fijados por commit. L4 usa HEAD del repositorio de ST la primera vez y escribe el commit
# resuelto en third_party/<dir>/.pinned: copialo a L4_HAL / L4_DEV para fijarlo.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
TP=${THIRD_PARTY:-$ROOT/third_party}
mkdir -p "$TP"

# get <dir> <url> <ref>
get() {
	dir=$TP/$1
	url=$2
	ref=$3
	if [ -z "$FORCE" ] && [ -d "$dir/.git" ]; then
		case "$ref" in
		HEAD) echo "$1 ya descargado ($(git -C "$dir" rev-parse --short HEAD))"; return ;;
		*) if [ "$(git -C "$dir" rev-parse HEAD)" = "$ref" ]; then echo "$1 ok"; return; fi ;;
		esac
	fi
	rm -rf "$dir"
	mkdir -p "$dir"
	git -C "$dir" init -q
	git -C "$dir" remote add origin "$url"
	git -C "$dir" fetch -q --depth 1 origin "$ref"
	git -C "$dir" checkout -q FETCH_HEAD
	git -C "$dir" rev-parse HEAD > "$dir/.pinned"
	echo "$1 $(cat "$dir/.pinned")"
}

F4_HAL=${F4_HAL:-f40728d5960043501a368235439679e38e744477}
F4_DEV=${F4_DEV:-8c79dcf2f1d866d139a5d66240083ae6194b6dd1}
L4_HAL=${L4_HAL:-HEAD}
L4_DEV=${L4_DEV:-HEAD}
CORE=${CORE:-1f0cb46299afcb71934d25ce1763915d407c2a5b}

what=${*:-f4 l4 lwip}
get cmsis-core https://github.com/STMicroelectronics/cmsis_core "$CORE"
for w in $what; do
	case $w in
	f4)
		get stm32f4xx-hal https://github.com/STMicroelectronics/stm32f4xx-hal-driver "$F4_HAL"
		get cmsis-device-f4 https://github.com/STMicroelectronics/cmsis-device-f4 "$F4_DEV" ;;
	l4)
		get stm32l4xx-hal https://github.com/STMicroelectronics/stm32l4xx-hal-driver "$L4_HAL"
		get cmsis-device-l4 https://github.com/STMicroelectronics/cmsis-device-l4 "$L4_DEV" ;;
	lwip)
		get lan8742 https://github.com/STMicroelectronics/stm32-lan8742 1ce7c19488f0f6d44a2c1dc7033a23e88cd0bbc8
		get lwip https://github.com/lwip-tcpip/lwip 77dcd25a72509eb83f72b033d219b1d40cd8eb95 ;;
	*) echo "familia desconocida: $w" >&2; exit 1 ;;
	esac
done
