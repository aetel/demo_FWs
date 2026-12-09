#!/usr/bin/env node
// DHCP that never answers: static fallback after 10 s, then the B1 button toggles back to DHCP.
//   node firmware/nucleo-net-demo/test/fallback.mjs [firmware.elf]
import assert from "node:assert/strict";
import url from "node:url";
import { boot_board } from "./emu.mjs";
import { HostStack } from "./host.mjs";

const here = url.fileURLToPath(new URL("..", import.meta.url));
const board = await boot_board({ elf: process.argv[2] || here + "build/net-demo.axf" });
const host = new HostStack(board, { answer_dhcp: false });
const wait = (pred, ms) => board.until(pred, ms, host.on_frame);

async function status() {
	const c = host.connect(80);
	await wait(() => c.state === "open", 3000);
	c.send("GET /api/status HTTP/1.0\r\n\r\n");
	await wait(() => c.fin_in, 5000);
	const t = host.text(c);
	c.close();
	return JSON.parse(t.slice(t.indexOf("\r\n\r\n") + 4));
}

board.run(9000, host.on_frame);
assert.doesNotMatch(board.uart.text, /static address/, "no fallback before 10 s");
assert.ok(host.dhcp.filter(m => m === 1).length >= 2, "DISCOVER retried");
board.run(2500, host.on_frame);
assert.match(board.uart.text, /no dhcp answer in 10 s/);
assert.match(board.uart.text, /static address 192\.168\.86\.50/);
host.lease = Uint8Array.from([192, 168, 86, 50]);
let j = await status();
assert.equal(j.ip, "192.168.86.50");
assert.equal(j.mode, "static-fallback");
console.log("ok    static fallback after 10 s:", j.ip, j.mode);

host.lease = Uint8Array.from([192, 168, 86, 100]);
host.answer_dhcp = true;
board.cpu.set_buttons(1);
board.run(120, host.on_frame);
board.cpu.set_buttons(0);
board.run(50, host.on_frame);
assert.match(board.uart.text, /button, switching to dhcp/);
await wait(() => host.bound, 5000);
board.run(200, host.on_frame);
j = await status();
assert.equal(j.mode, "dhcp");
assert.equal(j.ip, "192.168.86.100");
console.log("ok    button toggles to dhcp:", j.ip, j.mode);

board.cpu.set_buttons(1);
board.run(120, host.on_frame);
board.cpu.set_buttons(0);
board.run(100, host.on_frame);
host.lease = Uint8Array.from([192, 168, 86, 50]);
j = await status();
assert.equal(j.mode, "static");
console.log("ok    button toggles to static:", j.ip, j.mode);
console.log("3/3 checks passed");
