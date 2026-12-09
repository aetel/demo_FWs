# Licences

Fetched by `../../scripts/fetch.sh` into `third_party/` (not stored in this repository), pinned by commit:

| Component | Commit | Licence |
|---|---|---|
| lwIP 2.2.1 (`lwip-tcpip/lwip`, tag STABLE-2_2_1_RELEASE) | 77dcd25 | BSD 3-clause (`COPYING`) |
| STM32F4 HAL driver (`stm32f4xx-hal-driver`, v1.8.x) | f40728d | BSD 3-clause (ST) |
| CMSIS device F4 (`cmsis-device-f4`, v2.6.12): headers, startup, `system_stm32f4xx.c` | 8c79dcf | Apache 2.0 (headers); the template startup and system files carry ST's BSD 3-clause header |
| CMSIS core (`cmsis_core` 6.4.0) | 1f0cb46 | Apache 2.0 |
| LAN8742 component (`stm32-lan8742`) | 1ce7c19 | BSD 3-clause (ST) |

In this repository: `src/board.c`, `src/board.h` and `platform/f429/STM32F429ZITx_FLASH.ld` (raiz del repositorio) come from the association's
`demo_nucleo` project (LED and RGB code, linker script; B1 button and LED state added); everything else under
`src/`, `port/`, `test/` and the Makefile is new and under the repository's licence. Newlib (nano) comes with the
toolchain.
