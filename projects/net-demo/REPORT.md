# T9 report: firmware/nucleo-net-demo

## Summary

A bare-metal (NO_SYS) lwIP 2.2.1 + STM32CubeF4 HAL firmware for the NUCLEO-F429ZI, built with `arm-none-eabi-gcc` and
make. It implements all eight requested features. It runs on the emulator's wasm core (the `eth.rs` with the T1
fixes) against a mock network: **16/16 feature checks and 3/3 fallback/button checks pass**. Nothing was run on a real
board, in a browser, or with two boards in a room.

`src/board.c`/`board.h` and the linker script are reused from `demo_nucleo` (LED and RGB code, B1 button and an LED
state read-back added). The Keil project in `firmware.7z` was read for context only (MDK-Network, not reused).

## Build

| | |
|---|---|
| Toolchain | xPack GNU Arm Embedded GCC 14.2.1 (`arm-none-eabi-gcc`), newlib-nano, GNU make |
| Command | `../../scripts/fetch.sh && make -j8` (fetch pins five repositories by commit; a fresh copy fetched and built again gave the same sizes) |
| Warnings | **0** with `-Wall -Wextra` on our sources (`src/`, 17 files). Vendor code (HAL, lwIP, lan8742, CMSIS template files) is compiled with `-w`; I did not check it against `-Wall -Wextra` |
| Log | `build.log` (clean build) |

`arm-none-eabi-size build/net-demo.elf`:

```
   text	   data	    bss	    dec	    hex	filename
  81232	    224	  88136	 169592	  29678	build/net-demo.elf
```

Flash 81.5 KB of 2048 KB (4 %). RAM 88.4 KB static + 3 KB heap/stack reserve in the linker script (of 192 KB). The big
items: lwIP heap 28 KB, pbuf pool 24 KB, RX buffers 18 KB (12 x 1536), 8+8 ETH descriptors, 4 dynamic-file buffers 2.6 KB.
`prebuilt/` has the `.axf`/`.elf` (same file), `.hex`, `.bin` of this build.

## Features: status

| # | Feature | Status | Evidence |
|---|---|---|---|
| 1 | Link/PHY, MAC constant, `-DETH_MAC`, netif up/down | works in emulator | log `eth: PHY at address 0`, `link up (100M full)`; unplug/replug not run; `make ETH_MAC_STR=...` checked (board reports the new MAC) |
| 2 | DHCP, static fallback after 10 s, B1 toggle | works in emulator | `test/fallback.mjs` 3/3 |
| 3 | HTTP server: `/`, LED CGI, `/api/status`, POST, 20 KiB page | works in emulator | `run.mjs`: page fields, LD1 toggled (LED state read from the core), JSON parsed, 20480 bytes received, POST decoded |
| 4 | SNTP -> RTC, time on page | works in emulator | `sntp: rtc set to 2026-12-06 ...`, page and JSON show the time |
| 5 | MQTT: connect, status every 5 s, LED topics, will, back-off | works in emulator | mock broker saw CONNECT with retained will, SUBSCRIBE `board/<mac>/led/+`, 2+ status publishes, led/2 on/off applied, reconnect after the broker closed the connection; back-off 1 s, 2 s seen when no broker listened. Only QoS 0 messages to the board were tested |
| 6 | FTP client: get + optional put | works in emulator | mock FTP server saw USER/PASS/TYPE/PASV/RETR; 680 bytes received, preview shown; STOR stored `nucleo-<mac>.log` |
| 7 | HTTP client | works in emulator | name resolved by the board through DNS, `HTTP 200, 34 bytes`, preview on `/http.shtml` |
| 8 | UART log (USART3 115200) | works in emulator | every event above is logged; read from the emulator's `cortex-m-uart2` |

Not demonstrated: any run on silicon, two boards in a room, the site UI, DHCP in the gateway of T4 (the mock only
implements the parts above), `internet: fetch` mode, MQTT QoS > 0, FTP active mode (not implemented), IPv6 (off),
RX of fragmented IP packets (lwIP has it, not exercised), TCP loss and retransmission (the mock wire is lossless).

## What the emulator must support (read from the HAL, lan8742.c and `eth.rs`)

All of it is exercised by the passing run. Listed so the emulator is not changed by accident:

- **Descriptors**: the HAL's `ETH_DMADescTypeDef` is 40 bytes: 8 words (enhanced, `DMABMR.EDE`) + 2 backup words, with
  `DMABMR.DSL = 2` words, **chained** mode (TDES0.TCH and RDES1.RCH; `DESC3` points at the next). RX buffer length 1536.
  8 TX and 8 RX descriptors.
- **Software reset**: `HAL_ETH_Init` sets `DMABMR.SR` and polls it for up to 500 ms. A model in which SR stays set makes
  init fail (verified: the archive's older `build/v86-cm.wasm` prints `eth: HAL_ETH_Init failed`).
- **MDIO**: `MACMIIAR` (CR from HCLK, MB polled), `MACMIIDR`. PHY driver `lan8742.c` scans addresses by reading
  register 18 (SMR, PHY address in bits 4:0), then 2/3 (ID), BCR (reset bit 15 polled, autoneg), BSR (twice per
  `GetLinkState`; link bit 2, autoneg complete bit 5, latched low) and register 31 (PHYSCSR: speed/duplex in bits 4:2,
  autodone bit 12).
- **MAC/DMA**: `SYSCFG->PMC` bit 23 (RMII, held), `MACCR`, `MACFFR`, `MACHTHR/L`, `MACFCR`, `MACVLANTR`,
  `MACA0HR/LR`, `DMAOMR` (ST, SR, FTF self-clearing), `DMATDLAR/RDLAR`, `DMATPDR` (poll demand, any value), `DMARPDR`
  (written with a descriptor address; any value resumes), `DMASR`. RX checksum offload is enabled by the HAL's default
  MAC configuration; the model takes frames as good.
- **TX**: TDES0 `CIC = 3` (IPv4 header + TCP/UDP/ICMP with pseudo header) and `CRC/pad insert`; frames are sent
  from SRAM only. The firmware copies any packet with a payload in flash (httpd's static pages) to RAM first; a model
  that read flash through the DMA would not need this, one that does not read it (like `eth.rs`) needs it.
- **Interrupts**: none. The ETH IRQ (61) is never enabled; everything is polled (`HAL_ETH_ReadData`, blocking
  `HAL_ETH_Transmit`, MDIO polling). SysTick (1 ms) drives `HAL_GetTick`/lwIP timers; RTC init needs LSI ready.
- **Other peripherals touched**: RCC (HSE bypass, PLL 168 MHz, LSI, RTC clock select), PWR (backup access), RTC
  (calendar write/read, init handshake), USART3 (PD8/PD9, HAL blocking TX), GPIO AF11 (PA1, PA2, PA7, PB13, PC1, PC4, PC5,
  PG11, PG13), PC13 input, PB0/PB7/PB14 and PD11..13 outputs.

## Bugs found on the way

1. `src/http_client.c` first passed a stack `httpc_connection_t` to `httpc_get_file_dns`; lwIP keeps that pointer,
   so the first response ended in a call through a dangling pointer (INVSTATE UsageFault -> HardFault; found with the
   emulator's `cm_dbg_*` exports). Now `static`.
2. `ip4addr_ntoa` shares one buffer; three calls in one `printf` printed the same address three times. Now `_r` versions.
3. With the default `ARP_QUEUEING 0` the first UDP packet to the gateway (SNTP) was lost behind the DNS and TCP packets
   queued while ARP was pending. `ARP_QUEUEING 1`.
4. The emulator's `DMABMR.SR` behaviour (T1 fix) is a hard requirement of the HAL (see above).

## Decisions

- **NO_SYS**, not FreeRTOS: fewer moving parts, same behaviour on silicon and in the emulator, no ETH interrupt needed.
- DHCP fallback **stops** DHCP (the lwIP client would otherwise rewrite the address while a static one is in use);
  B1 starts it again. After the 10 s the board does not look for a DHCP server again until B1 is pressed or the link
  bounces.
- `broker.local` goes through DNS (lwIP has no mDNS client). If DNS fails the gateway address is used. lwIP's DNS
  retries for about 15 s before giving up, so build with `BROKER=<ip>` when the gateway does not know the name.
- Topic `<mac>` is 12 lowercase hex digits without separators.
- RTC from LSI (32 kHz, RC): enough for the demo, not accurate; `RTC` is written on every SNTP answer (every 10 min).
- `SYS_LIGHTWEIGHT_PROT 0` because nothing runs in interrupt context.
- Tests copy the emulator harness (`test/emu.mjs`, from `tests/cm/eth_lib.mjs` of T1 plus UART capture), so they do not
  depend on T1's file staying as is.

## Limits

- No ETH interrupt (polling) means a busy firmware loop delays reception; fine for a demo.
- FTP: passive mode only, replies of one or more lines parsed per line, a 150/125 reply is awaited before data is
  sent or accepted; no directory listing. The data connection uses the control server's address, not the PASV address.
- HTTP server: at most 4 concurrent `/api/status` requests, 1400 bytes per SSI insert, `%xx` decoding only in the POST form.
- The mock network is lossless and answers instantly; timing-dependent behaviour (retransmit, DHCP renew at half
  lease, MQTT keepalive) was not tested. `LWIP_DHCP` renewal is lwIP's own.
- `fetch.sh` needs network and git; the build itself does not.

## Open questions / requests

- To T4: DNS for `broker.local` and `ftp.vnet.local`; the gateway's DNS should answer them (or NXDOMAIN quickly) so the
  fallback to the gateway address does not wait for lwIP's timeouts. NTP replies must echo the client's transmit
  timestamp in the originate field (`SNTP_CHECK_RESPONSE 1` accepts any server address).
- To T7: the manifest `net-demo-f429.emu.json` loads the RGB LED and a probe on PB0/PB7/PB14; adjust to the site's schema
  if it has changed.
- To the integrator: run the tests against the final wasm (`node firmware/nucleo-net-demo/test/run.mjs`), and try a
  real board once.
