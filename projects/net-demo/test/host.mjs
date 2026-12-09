import { csum, eth, ipv4, udp, tcp_segment } from "./emu.mjs";

const BCAST = new Uint8Array(6).fill(255);
const SYN = 2, ACK = 16, FIN = 1, PSH = 8, RST = 4;
const enc = s => new TextEncoder().encode(s);

// The other end of the wire: ARP, DHCP, DNS, NTP and a small TCP stack whose
// listeners are the services the firmware talks to (MQTT, FTP, HTTP) and
// whose client opens connections to the firmware's web server.
export class HostStack {
	constructor(board, { ip = [192, 168, 86, 1], mac = [2, 0, 0, 0, 0, 1], lease = [192, 168, 86, 100], answer_dhcp = true } = {}) {
		this.board = board;
		this.ip = Uint8Array.from(ip);
		this.mac = Uint8Array.from(mac);
		this.lease = Uint8Array.from(lease);
		this.answer_dhcp = answer_dhcp;
		this.board_mac = null;
		this.listeners = new Map();
		this.conns = new Map();
		this.dhcp = [];
		this.dns_queries = [];
		this.ntp_requests = 0;
		this.next_port = 41000;
		this.iss = 5000;
		this.bound = false;
	}

	listen(port, on_conn) {
		this.listeners.set(port, on_conn);
	}

	raw(proto, dst_ip, payload) {
		this.board.rx(eth(this.board_mac || BCAST, this.mac, 0x0800, ipv4(proto, this.ip, dst_ip, payload, this.iss++ & 0xffff)));
	}

	on_frame = f => {
		const v = new DataView(f.buffer, f.byteOffset, f.byteLength);
		const type = v.getUint16(12);
		if (type === 0x0806) {
			return this.on_arp(f, v);
		}
		if (type !== 0x0800 || f[14] >> 4 !== 4) {
			return;
		}
		const ihl = (f[14] & 15) * 4;
		const proto = f[23];
		const src = f.slice(26, 30);
		const pay = f.subarray(14 + ihl, 14 + v.getUint16(16));
		this.board_mac = f.slice(6, 12);
		if (proto === 17) {
			const pv = new DataView(pay.buffer, pay.byteOffset, pay.byteLength);
			const dport = pv.getUint16(2);
			const data = pay.subarray(8);
			if (dport === 67) {
				this.on_dhcp(data);
			} else if (dport === 53) {
				this.on_dns(src, pv.getUint16(0), data);
			} else if (dport === 123) {
				this.on_ntp(src, pv.getUint16(0), data);
			}
		} else if (proto === 6) {
			this.on_tcp(src, pay);
		}
	};

	on_arp(f, v) {
		if (v.getUint16(20) !== 1 || !f.subarray(38, 42).every((b, i) => b === this.ip[i])) {
			return;
		}
		const p = new Uint8Array(28);
		p.set([0, 1, 8, 0, 6, 4, 0, 2]);
		p.set(this.mac, 8);
		p.set(this.ip, 14);
		p.set(f.subarray(22, 28), 18);
		p.set(f.subarray(28, 32), 24);
		this.board.rx(eth(f.subarray(6, 12), this.mac, 0x0806, p));
	}

	on_dhcp(b) {
		let o = 240;
		let msg = 0;
		while (o < b.length && b[o] !== 255) {
			if (b[o] === 53) {
				msg = b[o + 2];
			}
			o += b[o] === 0 ? 1 : 2 + b[o + 1];
		}
		this.dhcp.push(msg);
		if (!this.answer_dhcp || (msg !== 1 && msg !== 3)) {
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
		this.board.rx(eth(BCAST, this.mac, 0x0800, ipv4(17, this.ip, [255, 255, 255, 255], u)));
		if (msg === 3) {
			this.bound = true;
		}
	}

	reply_udp(dst_ip, sport, dport, data) {
		this.raw(17, dst_ip, udp(this.ip, dst_ip, sport, dport, data));
	}

	on_dns(src, sport, q) {
		let o = 12;
		const labels = [];
		while (q[o]) {
			labels.push(String.fromCharCode(...q.subarray(o + 1, o + 1 + q[o])));
			o += q[o] + 1;
		}
		const name = labels.join(".");
		this.dns_queries.push(name);
		const question = q.subarray(12, o + 5);
		const r = new Uint8Array(12 + question.length + 16);
		r.set(q.subarray(0, 2));
		r.set([0x81, 0x80, 0, 1, 0, 1, 0, 0, 0, 0], 2);
		r.set(question, 12);
		r.set([0xc0, 0x0c, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4, ...this.ip], 12 + question.length);
		this.reply_udp(src, 53, sport, r);
	}

	on_ntp(src, sport, q) {
		this.ntp_requests++;
		const r = new Uint8Array(48);
		const secs = Math.floor(Date.now() / 1000) + 2208988800;
		r[0] = 0x24;
		r[1] = 2;
		r.set(q.subarray(40, 48), 24);
		new DataView(r.buffer).setUint32(32, secs);
		new DataView(r.buffer).setUint32(40, secs);
		this.reply_udp(src, 123, sport, r);
	}

	tcp_out(c, flags, data = new Uint8Array(0)) {
		const seg = tcp_segment(this.ip, c.ip, c.local, c.remote, c.snd, c.rcv, flags, data, !!(flags & SYN));
		this.raw(6, c.ip, seg);
		c.snd += data.length + (flags & (SYN | FIN) ? 1 : 0);
	}

	make_conn(ip, local, remote) {
		const c = {
			ip, local, remote, snd: (this.iss += 1000) >>> 0, rcv: 0, state: "closed", rx: [],
			on_data: null, on_close: null, on_open: null, fin_in: false, fin_out: false, host: this,
			send(data) {
				const b = typeof data === "string" ? enc(data) : data;
				for (let i = 0; i < b.length; i += 1400) {
					this.host.tcp_out(this, ACK | PSH, b.subarray(i, i + 1400));
				}
			},
			close() {
				if (!this.fin_out) {
					this.fin_out = true;
					this.host.tcp_out(this, ACK | FIN);
				}
			},
		};
		this.conns.set(`${local}:${remote}`, c);
		return c;
	}

	connect(dport) {
		const c = this.make_conn(this.board_ip(), this.next_port++, dport);
		c.state = "syn_sent";
		this.tcp_out(c, SYN);
		return c;
	}

	board_ip() {
		return this.lease;
	}

	on_tcp(src, p) {
		const v = new DataView(p.buffer, p.byteOffset, p.byteLength);
		const sport = v.getUint16(0);
		const dport = v.getUint16(2);
		const seq = v.getUint32(4);
		const flags = p[13];
		const data = p.subarray((p[12] >> 4) * 4);
		let c = this.conns.get(`${dport}:${sport}`);
		if (!c) {
			const on_conn = this.listeners.get(dport);
			if (flags & SYN && on_conn) {
				c = this.make_conn(src, dport, sport);
				c.rcv = (seq + 1) >>> 0;
				c.state = "syn_rcvd";
				this.tcp_out(c, SYN | ACK);
				on_conn(c);
			} else if (!(flags & RST)) {
				const rst = tcp_segment(this.ip, src, dport, sport, v.getUint32(8), (seq + data.length + (flags & SYN ? 1 : 0)) >>> 0, RST | ACK);
				this.raw(6, src, rst);
			}
			return;
		}
		if (flags & RST) {
			c.state = "reset";
			c.on_close?.(c);
			return;
		}
		if (c.state === "syn_sent" && flags & SYN && flags & ACK) {
			c.rcv = (seq + 1) >>> 0;
			c.state = "open";
			this.tcp_out(c, ACK);
			c.on_open?.(c);
			return;
		}
		if (c.state === "syn_rcvd" && flags & ACK) {
			c.state = "open";
			c.on_open?.(c);
		}
		let need_ack = false;
		if (data.length) {
			if (seq === c.rcv) {
				c.rcv = (c.rcv + data.length) >>> 0;
				c.rx.push(data.slice());
				c.on_data?.(data.slice(), c);
			}
			need_ack = true;
		}
		if (flags & FIN && (seq + data.length) >>> 0 === c.rcv) {
			c.rcv = (c.rcv + 1) >>> 0;
			c.fin_in = true;
			need_ack = true;
		}
		if (need_ack) {
			this.tcp_out(c, ACK);
		}
		if (c.fin_in && !c.notified) {
			c.notified = true;
			c.on_close?.(c);
		}
	}

	text(c) {
		return Buffer.concat(c.rx).toString("latin1");
	}
}

export function mqtt_broker(host, log) {
	const state = { connects: [], subs: [], published: [], wills: [], conn: null };
	host.listen(1883, c => {
		state.conn = c;
		let buf = new Uint8Array(0);
		c.on_data = d => {
			buf = Uint8Array.from([...buf, ...d]);
			while (buf.length >= 2) {
				let len = 0;
				let mul = 1;
				let i = 1;
				do {
					len += (buf[i] & 127) * mul;
					mul *= 128;
				} while (buf[i++] & 128);
				if (buf.length < i + len) {
					break;
				}
				const body = buf.slice(i, i + len);
				const t = buf[0] >> 4;
				buf = buf.slice(i + len);
				if (t === 1) {
					const nlen = body[0] << 8 | body[1];
					const flags = body[7];
					let o = 10;
					const rd = () => {
						const n = body[o] << 8 | body[o + 1];
						const s = Buffer.from(body.slice(o + 2, o + 2 + n)).toString();
						o += 2 + n;
						return s;
					};
					const id = rd();
					const rec = { id, will: null };
					if (flags & 4) {
						rec.will = { topic: rd(), message: rd(), retain: !!(flags & 32), qos: flags >> 3 & 3 };
					}
					state.connects.push(rec);
					c.send(Uint8Array.from([0x20, 2, 0, 0]));
					log?.("mqtt broker: CONNECT", id);
				} else if (t === 8) {
					const id = body.slice(0, 2);
					const n = body[2] << 8 | body[3];
					state.subs.push(Buffer.from(body.slice(4, 4 + n)).toString());
					c.send(Uint8Array.from([0x90, 3, id[0], id[1], 1]));
				} else if (t === 3) {
					const n = body[0] << 8 | body[1];
					const topic = Buffer.from(body.slice(2, 2 + n)).toString();
					state.published.push({ topic, payload: Buffer.from(body.slice(2 + n)).toString() });
				} else if (t === 12) {
					c.send(Uint8Array.from([0xd0, 0]));
				}
			}
		};
	});
	state.publish = (topic, payload) => {
		const t = enc(topic);
		const p = enc(payload);
		const rem = 2 + t.length + p.length;
		state.conn.send(Uint8Array.from([0x30, rem, t.length >> 8, t.length & 255, ...t, ...p]));
	};
	return state;
}

export function ftp_server(host, files = {}) {
	const state = { commands: [], uploads: {}, data_port: 2001 };
	host.listen(21, c => {
		state.control = c;
		c.send("220 mock ftp ready\r\n");
		let pending = "";
		c.on_data = d => {
			pending += Buffer.from(d).toString("latin1");
			let i;
			while ((i = pending.indexOf("\r\n")) >= 0) {
				const line = pending.slice(0, i);
				pending = pending.slice(i + 2);
				state.commands.push(line);
				const [cmd, ...rest] = line.split(" ");
				const arg = rest.join(" ");
				if (cmd === "USER") {
					c.send("331 password please\r\n");
				} else if (cmd === "PASS") {
					c.send("230 welcome\r\n");
				} else if (cmd === "TYPE") {
					c.send("200 binary\r\n");
				} else if (cmd === "PASV") {
					const p = state.data_port;
					c.send(`227 Entering Passive Mode (192,168,86,1,${p >> 8},${p & 255})\r\n`);
				} else if (cmd === "RETR") {
					if (files[arg] === undefined) {
						c.send("550 no such file\r\n");
					} else {
						c.send("150 opening data connection\r\n");
						state.data.send(files[arg]);
						state.data.close();
						c.send("226 transfer complete\r\n");
					}
				} else if (cmd === "STOR") {
					c.send("150 send it\r\n");
					state.stor = arg;
				} else if (cmd === "QUIT") {
					c.send("221 bye\r\n");
					c.close();
				}
			}
		};
	});
	host.listen(state.data_port, d => {
		state.data = d;
		d.on_close = () => {
			if (state.stor) {
				state.uploads[state.stor] = host.text(d);
				state.stor = null;
				state.control.send("226 stored\r\n");
			}
			d.close();
		};
	});
	return state;
}
