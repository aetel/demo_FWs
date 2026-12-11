# Testing nucleo-net-demo

Three levels: automatic on the wasm core, manual on the site with the virtual network, manual on a real board.

## 0. Build

```sh
cd firmware/nucleo-net-demo
../../scripts/fetch.sh && make -j8        # build/net-demo.axf; must end without warnings
```

## 1. Automatic (Node 22, repository root, `build/v86-cm.wasm` built from the T1 `eth.rs`)

```sh
node firmware/nucleo-net-demo/test/run.mjs         # 16/16 checks
node firmware/nucleo-net-demo/test/fallback.mjs    # 3/3 checks
WASM=/path/to/v86_cm.wasm node ...                 # another wasm
UART=1 node ...                                    # prints the firmware's log while it runs
```

`run.mjs` is the board against a mock network: DHCP, DNS (`broker.local`, `example.com` -> the host), NTP,
an MQTT 3.1.1 broker, an FTP server (passive), an HTTP server, and a TCP client of the board's web server.
`fallback.mjs` has a DHCP that stays silent. A wasm built from `eth.rs` **before** the `DMABMR.SR` fix makes
`HAL_ETH_Init` fail ("eth: HAL_ETH_Init failed" on the log): the HAL polls SR after its software reset.

## 2. Manual on the site with the virtual network

The page's network UI (`net-ui.js`) and the in-page MQTT broker / FTP service (T6/T7) may not be merged yet. The steps
name what each needs. Load `build/net-demo.axf` o `prebuilt/net-demo-f429.axf` (manifest `target/f429/net-demo-f429.emu.json`) and open the serial console (USART3).

| # | Network | Do | Expect |
|---|---|---|---|
| 1 | gateway, `internet: none`, DHCP on | Start the board | Console: `eth: link up (100M full)`, `net: dhcp started`, `net: address 192.168.86.1xx ... gw 192.168.86.1`; RGB LED stays off |
| 2 | same | Wait 3 s | `sntp: rtc set to 20yy-mm-dd hh:mm:ss UTC` (NTP is the gateway's own) |
| 3 | gateway with DHCP disabled | Start the board | After 10 s: `net: no dhcp answer in 10 s`, `net: static address 192.168.86.50` |
| 4 | any | Press B1 (PC13) in the board panel | `button, switching to static` / `dhcp`; the address changes accordingly |
| 5 | any, page can open the board's IP (`GET /`) | Open `/` | IP, MAC, mode, uptime, time shown; no `<!--#` left on the page |
| 6 | same | Click `toggle` on LD1..LD3 | `http: led N toggle` on the console, the LED changes on the board, page shows `on`/`off` |
| 7 | same | Open `/api/status` | JSON with `ip`, `mac`, `mode`, `uptime_s`, `synced`, `time`, `led`, `mqtt` |
| 8 | same | Open `/big.html` | 20480 bytes, first line `<html><body><pre>`, last `</pre></body></html>`, lines `L0001 ...` in order |
| 9 | same | Submit the POST form | `/post.shtml` shows the decoded name and message; console `http: post ...` |
| 10 | in-page MQTT broker (service at `192.168.86.10`; build with `BROKER=192.168.86.10`, or the gateway's DNS answers `broker.local`) | Start the board | Broker sees a CONNECT `nucleo-<mac>` with a will on `board/<mac>/status`; subscription `board/<mac>/led/+`; a status JSON every 5 s |
| 11 | same | Publish `on` to `board/<mac>/led/2` (and `off`, `toggle`) | LD2 changes; a new status is published at once |
| 12 | same | Stop or kill the broker, then start it | Console: `mqtt: connection ended`, `mqtt: retry in 1000 ms`, then 2000, 4000 ... and `mqtt: connected` once it is back |
| 13 | in-page FTP service (`192.168.86.10`, a file `hello.txt`; build with `FTP=192.168.86.10`) | Open `/api/ftp?get=hello.txt` (or the form), then `/ftp.shtml` | `State: done`, size, first 256 bytes of the file; console shows the FTP dialogue |
| 14 | same | Open `/api/ftp?put=1` | The server has `nucleo-<mac>.log` with the status JSON |
| 15 | gateway `internet: fetch` | Open `/api/http?url=http://example.com/` then `/http.shtml` | `State: done`, `HTTP 200, N bytes`, first 256 bytes of the page (the gateway's DNS must resolve the name: `fetch` mode uses DoH) |
| 16 | room, two browsers | Build a second image with `make ETH_MAC_STR=02:86:00:00:00:02 BUILD=build2`; each browser loads one image and joins the room (the lowest `seq` hosts the gateway) | One board gets a DHCP lease from the host; both get distinct addresses; each serves its page to the other; MQTT topics differ by MAC |
| 17 | any | Unplug the cable in the net UI and plug it again | `eth: link down`, `eth: link up`; DHCP restarts; MQTT reconnects |

Two boards in a room **must** have different MACs (`ETH_MAC_STR`); with the same one the room's MAC translation
cannot tell them apart.

## 3. Real board

Flash `build/net-demo.hex` (ST-LINK drag and drop or `st-flash write build/net-demo.bin 0x08000000`). VCP at
115200. Connect to a LAN with DHCP; steps 1, 5 to 9 work against any network, 10 to 15 need the servers
(Mosquitto, vsftpd, any NTP server) at the addresses given at build time.
