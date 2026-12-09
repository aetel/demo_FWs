#!/usr/bin/env node
// Runs build/net-demo.elf on the emulated NUCLEO against a mock network and
// checks every feature. From the repository root, with build/v86-cm.wasm built:
//   node firmware/nucleo-net-demo/test/run.mjs [firmware.elf]
import assert from "node:assert/strict";
import url from "node:url";
import { boot_board } from "./emu.mjs";
import { HostStack, mqtt_broker, ftp_server } from "./host.mjs";

const here = url.fileURLToPath(new URL("..", import.meta.url));
const elf = process.argv[2] || here + "build/net-demo.axf";
const results = [];
const check = (name, fn) => {
	try {
		fn();
		results.push([name, true]);
		console.log("ok   ", name);
	} catch (e) {
		results.push([name, false]);
		console.log("FAIL ", name, "-", e.message.split("\n")[0]);
	}
};

const board = await boot_board({ elf });
const host = new HostStack(board);
const broker = mqtt_broker(host);
const ftp = ftp_server(host, { "hello.txt": "Hello from the virtual FTP server\n".repeat(20) });
let http_body = "<html>example from the mock</html>";
host.listen(80, c => {
	c.on_data = () => {
		c.send(`HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nContent-Length: ${http_body.length}\r\nConnection: close\r\n\r\n${http_body}`);
		c.close();
	};
});

const wait = (pred, ms) => board.until(pred, ms, host.on_frame);
const run = ms => board.run(ms, host.on_frame);

async function get(path, method = "GET", body = "") {
	const c = host.connect(80);
	await wait(() => c.state === "open", 3000);
	const req = body ?
		`${method} ${path} HTTP/1.0\r\nHost: x\r\nContent-Type: application/x-www-form-urlencoded\r\nContent-Length: ${body.length}\r\n\r\n${body}` :
		`${method} ${path} HTTP/1.0\r\nHost: x\r\n\r\n`;
	c.send(req);
	await wait(() => c.fin_in || c.state === "reset", 8000);
	const text = host.text(c);
	c.close();
	run(50);
	return text;
}

console.log("firmware:", elf);
await wait(() => host.bound, 15000);
check("dhcp: discover then request, address bound", () => {
	assert.deepEqual(host.dhcp.slice(0, 2), [1, 3]);
	assert.match(board.uart.text, /net: dhcp bound/);
	assert.match(board.uart.text, /address 192\.168\.86\.100/);
});

await wait(() => board.uart.text.includes("sntp: rtc set"), 8000);
check("sntp: request answered, rtc set", () => {
	assert.ok(host.ntp_requests >= 1);
	assert.match(board.uart.text, /sntp: rtc set to 20\d\d-/);
});

await wait(() => broker.subs.length > 0, 8000);
check("mqtt: connect with will, subscribe to board/<mac>/led/+", () => {
	const mac = "028600000001";
	assert.equal(broker.connects[0].id, `nucleo-${mac}`);
	assert.equal(broker.connects[0].will.topic, `board/${mac}/status`);
	assert.equal(broker.connects[0].will.retain, true);
	assert.deepEqual(broker.subs, [`board/${mac}/led/+`]);
	assert.ok(host.dns_queries.includes("broker.local"), "broker.local resolved");
});

run(6000);
check("mqtt: status published every 5 s", () => {
	const s = broker.published.filter(p => p.topic === "board/028600000001/status");
	assert.ok(s.length >= 2, `${s.length} publishes`);
	const j = JSON.parse(s.at(-1).payload);
	assert.equal(j.ip, "192.168.86.100");
	assert.equal(j.mac, "028600000001");
	assert.equal(j.mqtt, "connected");
});

broker.publish("board/028600000001/led/2", "on");
run(200);
check("mqtt: led/2 on switches LD2", () => {
	assert.equal(board.cpu.leds() & 7, 2);
});
broker.publish("board/028600000001/led/2", "off");
run(200);
check("mqtt: led/2 off", () => assert.equal(board.cpu.leds() & 7, 0));

let page = await get("/");
check("http: / has IP, MAC, uptime, time", () => {
	assert.match(page, /^HTTP\/1\.[01] 200/);
	assert.match(page, /192\.168\.86\.100/);
	assert.match(page, /02:86:00:00:00:01/);
	assert.match(page, /20\d\d-\d\d-\d\dT/);
	assert.doesNotMatch(page, /<!--#/);
});

page = await get("/led.cgi?led=1&state=toggle");
check("http: cgi toggles LD1", () => {
	assert.equal(board.cpu.leds() & 7, 1);
	assert.match(page, /LD1 green<\/td><td>on/);
});

page = await get("/api/status");
check("http: /api/status is JSON", () => {
	assert.match(page, /Content-Type: application\/json/i);
	const j = JSON.parse(page.slice(page.indexOf("\r\n\r\n") + 4));
	assert.equal(j.ip, "192.168.86.100");
	assert.deepEqual(j.led, [1, 0, 0]);
	assert.equal(j.synced, true);
});

page = await get("/big.html");
check("http: /big.html is 20 KiB over several segments", () => {
	const body = page.slice(page.indexOf("\r\n\r\n") + 4);
	assert.equal(body.length, 20480);
	assert.ok(body.startsWith("<html><body><pre>"));
	assert.ok(body.includes("L0100 "));
});

page = await get("/post", "POST", "name=Ana+Perez&msg=hi%21");
check("http: form POST is echoed", () => {
	assert.match(page, /name = Ana Perez/);
	assert.match(page, /msg = hi!/);
});

page = await get("/api/ftp?get=hello.txt");
await wait(() => /downloaded/.test(board.uart.text), 8000);
page = await get("/ftp.shtml");
check("ftp: get downloads and shows the first 256 bytes", () => {
	assert.deepEqual(ftp.commands.slice(0, 5), ["USER anonymous", "PASS nucleo@vnet.local", "TYPE I", "PASV", "RETR hello.txt"]);
	assert.match(page, /State: done/);
	assert.match(page, /Bytes received: 680/);
	assert.match(page, /Hello from the virtual FTP server/);
});

await get("/api/ftp?put=1");
await wait(() => /uploaded/.test(board.uart.text), 8000);
check("ftp: put uploads the status log", () => {
	const name = Object.keys(ftp.uploads)[0];
	assert.equal(name, "nucleo-028600000001.log");
	assert.match(ftp.uploads[name], /"ip":"192\.168\.86\.100"/);
});

await get("/api/http?url=http://example.com/index.html");
await wait(() => /httpc: HTTP/.test(board.uart.text), 8000);
page = await get("/http.shtml");
check("http client: GET through DNS shows the body", () => {
	assert.ok(host.dns_queries.includes("example.com"));
	assert.match(page, /State: done/);
	assert.match(page, /example from the mock/);
});

check("uart: every network event is logged", () => {
	for (const re of [/eth: link up/, /net: dhcp started/, /mqtt: connected/, /http: led/, /ftp: downloaded/, /httpc: HTTP 200/]) {
		assert.match(board.uart.text, re);
	}
});

const before = broker.connects.length;
broker.conn.close();
await wait(() => broker.connects.length > before, 8000);
check("mqtt: reconnects after the broker closes", () => assert.ok(broker.connects.length > before));

console.log("\neth stats", JSON.stringify(board.cpu.eth_stats()));
const failed = results.filter(r => !r[1]).length;
console.log(`${results.length - failed}/${results.length} checks passed`);
if (process.env.UART_DUMP) {
	console.log(board.uart.text);
}
process.exit(failed ? 1 : 0);
