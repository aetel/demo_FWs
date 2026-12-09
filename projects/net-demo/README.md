# nucleo-net-demo

Teaching firmware that uses every network feature of the vnet layer, on the real NUCLEO-F429ZI and in the
emulator. STM32CubeF4 HAL (ETH + LAN8742A, RMII) + lwIP 2.2.1 in **NO_SYS** mode (no RTOS: one polling loop in
`main.c`). Builds with `arm-none-eabi-gcc` and make, no vendor IDE.

## Build

```sh
../../scripts/fetch.sh                 # git + network: HAL, CMSIS, lwIP, LAN8742 at pinned commits (see LICENSES.md)
make -j8                         # build/net-demo.elf, net-demo.axf (copy), .hex, .bin + arm-none-eabi-size
```

Needs `arm-none-eabi-gcc` with newlib-nano (tested with xPack GNU Arm Embedded GCC 14.2.1) and GNU make.
Settings can be given on the command line:

```sh
make ETH_MAC_STR=02:86:00:00:00:02            # another board in the same room needs another MAC
make BROKER=192.168.86.10 FTP=192.168.86.10 NTP=192.168.86.1
make EXTRA='-DHTTPC_URL=\"http://example.com/\" -DNET_HOSTNAME=\"nucleo2\"'
```

Everything else is in `src/config.h` (hostname, static address, topics, servers, timeouts).

## What it does

| Feature | Where | Behaviour |
|---|---|---|
| Link / PHY | `ethernetif.c` | HAL ETH init, LAN8742 driver (address found by scan), link polled every 500 ms, MAC follows the PHY's speed/duplex, `netif` up/down. MAC `02:86:00:00:00:01` by default (`ETH_MAC`) |
| Addressing | `net.c` | DHCP by default. No answer in 10 s: static `192.168.86.50/24`, gateway `.1` (`static-fallback`). **B1 (PC13)** toggles static / DHCP at run time |
| HTTP server | `web.c` | `/` page (IP, gateway, MAC, mode, uptime, SNTP time, MQTT state, LED states) refreshing every 5 s; LED buttons are CGI (`/led.cgi?led=1..3&state=on|off|toggle`); `/api/status` JSON; form POST to `/post`; `/big.html` 20 KiB generated on the fly (TCP segmentation test); `/ftp.shtml`, `/http.shtml` results. lwIP `httpd` with SSI, CGI, POST and custom files |
| SNTP | `net.c`, `rtc.c` | lwIP `sntp` against the gateway (or `NTP_SERVER`); every answer sets the hardware RTC (LSI), shown on the page |
| MQTT | `mqtt_app.c` | lwIP `mqtt`: broker from `MQTT_BROKER_IP`, else DNS `broker.local`, else the gateway. Client id `nucleo-<mac>`, last will `board/<mac>/status` `{"online":false}` retained, publishes the status JSON on that topic every 5 s, subscribes to `board/<mac>/led/+` (`1..3`, payload `on`, `off`, `toggle`, `1`, `0`), reconnects with 1, 2, 4 ... 60 s back-off. `<mac>` is 12 lowercase hex digits |
| FTP client | `ftp_client.c` | raw lwIP TCP, passive mode. `/api/ftp?get=name` downloads and shows the first 256 bytes on `/ftp.shtml`; `/api/ftp?put=1` uploads `nucleo-<mac>.log` (status). Server `FTP_SERVER_IP`, else DNS `ftp.vnet.local`, else the gateway; user `anonymous` |
| HTTP client | `http_client.c` | lwIP `httpc`. `/api/http?url=http://host[:port]/path` (default `HTTPC_URL`), first 256 body bytes on `/http.shtml` |
| Log | `log.c` | every network event on USART3 (ST-LINK VCP) 115200 8N1, with a millisecond time stamp |

Only the RAM-reachable part of the ETH DMA is used: `ethernetif.c` copies a packet to a RAM buffer when a payload
lies in flash (the HTTP pages), because the Ethernet DMA does not read flash on every part and the emulator
does not model it.

Design choices: NO_SYS (polling, no ETH interrupt used, so it behaves the same on silicon and in the emulator);
checksums are left to the MAC (`CHECKSUM_GEN_* = 0`, TX `CIC = full`); descriptors are the HAL's 32 bytes +
2 words (DSL 2, enhanced format, chained); DHCP fallback stops DHCP (B1 starts it again).

## Tests

`test/run.mjs` (all features, 16 checks) and `test/fallback.mjs` (10 s fallback, B1, 3 checks) run the firmware on the
emulator's wasm core against a mock network (DHCP, DNS, NTP, an MQTT broker, an FTP server, an HTTP server and
a TCP client for the web server). See `TESTING.md`.
