import fs from "node:fs";
import url from "node:url";
import { CmCPU } from "../../../src/cm_cpu.js";

const root = url.fileURLToPath(new URL("../../..", import.meta.url));

export function default_wasm() {
	return process.env.WASM || root + "build/v86-cm.wasm";
}

// A NUCLEO-F429ZI on a virtual clock: time runs as fast as the host can
// emulate it, and jumps to the next device event while the firmware idles.
export async function boot_board({ elf, wasm_path = default_wasm(), config = "" }) {
	const module = await WebAssembly.compile(fs.readFileSync(wasm_path));
	const instance = await WebAssembly.instantiate(module, {});
	const sent = [];
	const macs = [];
	const handlers = {};
	const uart = { text: "" };
	const bus = {
		register(name, fn, ctx) {
			handlers[name] = fn.bind(ctx);
		},
		send(name, data) {
			if (name === "net0-send") {
				sent.push(data);
			} else if (name === "net0-mac") {
				macs.push(data);
			} else if (name === "cortex-m-uart2") {
				const text = Buffer.from(data).toString("latin1");
				uart.text += text;
				if (process.env.UART) {
					process.stdout.write(text);
				}
			}
		},
	};
	const cpu = new CmCPU(bus, { exports: instance.exports, arch: "nucleo-f429" }, () => {});
	const buf = b => b.buffer.slice(b.byteOffset, b.byteOffset + b.byteLength);
	cpu.init({
		bios: buf(fs.readFileSync(elf)),
		spi_flash: buf(new TextEncoder().encode(config)),
		network_enabled: true,
	}, null);
	if (cpu.failed) {
		throw new Error("the machine did not build");
	}
	const x = instance.exports;
	let end_ms = 0;
	const board = {
		cpu,
		uart,
		sent,
		macs,
		uart,
		exports: x,
		get now_ms() {
			return x.cm_now_ms();
		},
		get mac() {
			return macs.at(-1) || null;
		},
		rx(frame) {
			handlers["net0-receive"](frame);
		},
		take() {
			return sent.splice(0);
		},
		run(ms, on_frame) {
			end_ms = x.cm_now_ms() + ms;
			let instructions = 0;
			while (x.cm_now_ms() < end_ms) {
				const exit = x.cm_run(20000);
				instructions += 20000;
				cpu.flush_eth();
				cpu.flush_uarts();
				if (on_frame && sent.length) {
					for (const f of sent.splice(0)) {
						on_frame(f);
					}
				}
				if (exit === 1) {
					const next = x.cm_next_event_ms();
					x.cm_advance_to_ms(next >= 0 ? Math.min(next, end_ms) : end_ms);
				} else if (exit === 2 || exit === 4) {
					break;
				}
			}
			return instructions;
		},
		async until(pred, max_ms, on_frame) {
			const stop = x.cm_now_ms() + max_ms;
			while (x.cm_now_ms() < stop) {
				board.run(1, on_frame);
				if (pred()) {
					return true;
				}
			}
			return pred();
		},
	};
	return board;
}

export const hex = b => [...b].map(x => x.toString(16).padStart(2, "0")).join(":");
export const parse_mac = s => Uint8Array.from(s.split(":").map(h => parseInt(h, 16)));

export function csum(data, init = 0) {
	let s = init;
	for (let i = 0; i + 1 < data.length; i += 2) {
		s += data[i] << 8 | data[i + 1];
	}
	if (data.length & 1) {
		s += data[data.length - 1] << 8;
	}
	while (s > 0xffff) {
		s = (s & 0xffff) + (s >>> 16);
	}
	return ~s & 0xffff;
}

export function eth(dst, src, type, payload) {
	const f = new Uint8Array(Math.max(60, 14 + payload.length));
	f.set(dst, 0);
	f.set(src, 6);
	f[12] = type >> 8;
	f[13] = type & 255;
	f.set(payload, 14);
	return f;
}

export function ipv4(proto, src, dst, payload, id = 0) {
	const h = new Uint8Array(20 + payload.length);
	const v = new DataView(h.buffer);
	h[0] = 0x45;
	v.setUint16(2, h.length);
	v.setUint16(4, id);
	h[8] = 64;
	h[9] = proto;
	h.set(src, 12);
	h.set(dst, 16);
	v.setUint16(10, csum(h.subarray(0, 20)));
	h.set(payload, 20);
	return h;
}

export function pseudo(src, dst, proto, len) {
	return (src[0] << 8 | src[1]) + (src[2] << 8 | src[3]) + (dst[0] << 8 | dst[1]) + (dst[2] << 8 | dst[3]) + proto + len;
}

export function udp(src, dst, sport, dport, data) {
	const u = new Uint8Array(8 + data.length);
	const v = new DataView(u.buffer);
	v.setUint16(0, sport);
	v.setUint16(2, dport);
	v.setUint16(4, u.length);
	u.set(data, 8);
	v.setUint16(6, csum(u, pseudo(src, dst, 17, u.length)) || 0xffff);
	return u;
}

export function tcp_segment(src, dst, sport, dport, seq, ack, flags, data = new Uint8Array(0), mss = false) {
	const hl = mss ? 24 : 20;
	const t = new Uint8Array(hl + data.length);
	const v = new DataView(t.buffer);
	v.setUint16(0, sport);
	v.setUint16(2, dport);
	v.setUint32(4, seq >>> 0);
	v.setUint32(8, ack >>> 0);
	t[12] = hl / 4 << 4;
	t[13] = flags;
	v.setUint16(14, 8192);
	if (mss) {
		t.set([2, 4, 0x05, 0xb4], 20);
	}
	t.set(data, hl);
	v.setUint16(16, csum(t, pseudo(src, dst, 6, t.length)));
	return t;
}

const BCAST = new Uint8Array(6).fill(255);

// The page's side of the wire, by hand: ARP, DHCP, ICMP and a TCP client.
export class Host {
	constructor({ ip = [192, 168, 86, 1], mac = [2, 0, 0, 0, 0, 1], lease = [192, 168, 86, 100] } = {}) {
		this.ip = Uint8Array.from(ip);
		this.mac = Uint8Array.from(mac);
		this.lease = Uint8Array.from(lease);
		this.out = [];
		this.dhcp = [];
		this.arp_requests = [];
		this.echo_replies = [];
		this.tcp = null;
		this.board_mac = null;
		this.bound = false;
	}

	on_frame = f => {
		const v = new DataView(f.buffer, f.byteOffset, f.byteLength);
		const type = v.getUint16(12);
		if (type === 0x0806) {
			this.on_arp(f, v);
		} else if (type === 0x0800 && (f[14] >> 4) === 4) {
			const ihl = (f[14] & 15) * 4;
			const proto = f[23];
			const pay = f.subarray(14 + ihl, 14 + v.getUint16(16));
			if (proto === 17 && new DataView(pay.buffer, pay.byteOffset).getUint16(2) === 67) {
				this.on_dhcp(f, pay.subarray(8));
			} else if (proto === 1 && pay[0] === 0) {
				this.echo_replies.push(pay.slice());
			} else if (proto === 6 && this.tcp) {
				this.on_tcp(f, pay);
			}
		}
	};

	on_arp(f, v) {
		if (v.getUint16(20) === 1) {
			const spa = f.slice(28, 32);
			this.arp_requests.push(f.slice());
			if (f.subarray(38, 42).every((b, i) => b === this.ip[i])) {
				this.board_mac = f.slice(6, 12);
				const p = new Uint8Array(28);
				p.set([0, 1, 8, 0, 6, 4, 0, 2]);
				p.set(this.mac, 8);
				p.set(this.ip, 14);
				p.set(f.subarray(22, 28), 18);
				p.set(spa, 24);
				this.out.push(eth(f.subarray(6, 12), this.mac, 0x0806, p));
			}
		}
	}

	on_dhcp(f, b) {
		let o = 240;
		let msg = 0;
		while (o < b.length && b[o] !== 255) {
			if (b[o] === 53) {
				msg = b[o + 2];
			}
			o += b[o] === 0 ? 1 : 2 + b[o + 1];
		}
		this.dhcp.push(msg);
		this.board_mac = b.slice(28, 34);
		if (msg !== 1 && msg !== 3) {
			return;
		}
		const r = new Uint8Array(300);
		r[0] = 2;
		r[1] = 1;
		r[2] = 6;
		r.set(b.subarray(4, 8), 4);
		r.set(this.lease, 16);
		r.set(this.ip, 20);
		r.set(b.subarray(28, 34), 28);
		r.set([0x63, 0x82, 0x53, 0x63], 236);
		const opts = [53, 1, msg === 1 ? 2 : 5, 54, 4, ...this.ip, 51, 4, 0, 1, 0x51, 0x80, 1, 4, 255, 255, 255, 0, 3, 4, ...this.ip, 6, 4, ...this.ip, 255];
		r.set(opts, 240);
		const body = r.subarray(0, 240 + opts.length);
		const u = udp(this.ip, [255, 255, 255, 255], 67, 68, body);
		this.out.push(eth(BCAST, this.mac, 0x0800, ipv4(17, this.ip, [255, 255, 255, 255], u)));
		if (msg === 3) {
			this.bound = true;
		}
	}

	flush(board) {
		for (const f of this.out.splice(0)) {
			board.rx(f);
		}
	}

	ping(board, n, size = 32, seq = 1) {
		const e = new Uint8Array(8 + size);
		e[0] = 8;
		e[4] = n >> 8;
		e[5] = n & 255;
		e[6] = seq >> 8;
		e[7] = seq & 255;
		for (let i = 0; i < size; i++) {
			e[8 + i] = i;
		}
		new DataView(e.buffer).setUint16(2, csum(e));
		board.rx(eth(this.board_mac, this.mac, 0x0800, ipv4(1, this.ip, this.lease, e, n)));
	}

	tcp_send(board, flags, data) {
		const t = this.tcp;
		const seg = tcp_segment(this.ip, this.lease, t.sport, t.dport, t.seq, t.ack, flags, data, !!(flags & 2));
		board.rx(eth(this.board_mac, this.mac, 0x0800, ipv4(6, this.ip, this.lease, seg, 100 + t.n++)));
		t.seq += data.length + (flags & 3 ? 1 : 0);
	}

	connect(board, dport, sport = 40000) {
		this.tcp = { sport, dport, seq: 1000, ack: 0, state: "syn", rx: [], fin: false, rst: false, n: 0, board };
		this.tcp_send(board, 2, new Uint8Array(0));
	}

	on_tcp(f, p) {
		const t = this.tcp;
		const v = new DataView(p.buffer, p.byteOffset, p.byteLength);
		if (v.getUint16(2) !== t.sport || v.getUint16(0) !== t.dport) {
			return;
		}
		const flags = p[13];
		const seq = v.getUint32(4);
		const data = p.subarray((p[12] >> 4) * 4);
		if (flags & 4) {
			t.rst = true;
			return;
		}
		if (t.state === "syn" && flags & 2 && flags & 16) {
			t.ack = seq + 1;
			t.state = "open";
			this.tcp_send(t.board, 16, new Uint8Array(0));
			return;
		}
		if (t.state === "open") {
			if (data.length && seq === t.ack) {
				t.rx.push(data.slice());
				t.ack += data.length;
			}
			if (flags & 1 && seq + data.length === t.ack) {
				t.ack += 1;
				t.fin = true;
			}
			if (data.length || flags & 1) {
				this.tcp_send(t.board, 16, new Uint8Array(0));
			}
		}
	}
}

export function dhcp_bind(board, host, max_ms = 20000) {
	return board.until(() => {
		host.flush(board);
		return host.bound;
	}, max_ms, host.on_frame);
}
