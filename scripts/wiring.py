#!/usr/bin/env python3
"""Genera y comprueba la configuracion del emulador de cada demo a partir de board.h (unica fuente de los pines):

  projects/<proyecto>/target/<target>/<proyecto>-<target>.emu.json   la configuracion de una demo en una placa
  Manifest.json                                                      el indice: las demos, sus placas y firmwares

El indice lo lee la pagina del emulador (formato aetel-emu-index): sale de projects/<proyecto>/demo.json (nombre,
descripcion, etiquetas, orden) y de las configuraciones que hay. Los proyectos "externos" (net-demo) llevan su
configuracion escrita a mano: aqui solo se comprueba que existe y que es de la placa que dice.

  scripts/wiring.py            comprueba que cada JSON coincide con su board.h, que no hay pines repetidos y que el indice esta al dia
  scripts/wiring.py --write    regenera las configuraciones y el indice

Los tipos de pieza (st7735, adxl345, potentiometer, ldr, sevenseg) estan verificados con el emulador (docs en
v86/tools/nucleo-site/web/MANIFEST.md): potentiometer.value son voltios (0 a 3,3), ldr.value son lux y sevenseg es un
display multiplexado (digits, common, drive y los pines A..G, DP, DIG1..)."""
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MCU = {"f429": ("stm32f429zi", "NUCLEO-F429ZI"), "l432": ("stm32l432kc", "NUCLEO-L432KC")}
BUS_SIGNALS = {"SCK", "MOSI", "MISO", "SCL", "SDA"}


def parse_header(path):
	text = open(path, encoding="utf-8").read()
	text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
	text = re.sub(r"//.*", "", text)
	defs = {}
	for m in re.finditer(r"^#define\s+(\w+)\s+(.*)$", text, flags=re.M):
		defs[m.group(1)] = m.group(2).strip()
	return defs


def pins_of(defs, name):
	return ["P%s%s" % (a, b) for a, b in re.findall(r"HAL_PIN\('([A-Z])',\s*(\d+)\)", defs[name])]


def pin(defs, name):
	return pins_of(defs, name)[0]


def bus(defs, name, kind):
	return "%s%d" % (kind, int(defs[name]) + 1)


def i2c_part(defs, pid, ptype, addr, **extra):
	p = {"id": pid, "type": ptype, "bus": bus(defs, "I2C_BUS", "i2c"), "addr": addr}
	p.update(extra)
	p["pins"] = {"SCL": pin(defs, "I2C_SCL"), "SDA": pin(defs, "I2C_SDA")}
	return p


def rgb_part(defs):
	r, g, b = pins_of(defs, "RGB_INIT")
	return {"id": "rgb", "type": "rgb_led", "active": "high", "pins": {"R": r, "G": g, "B": b}}


def enc_part(defs):
	return {"id": "enc", "type": "encoder", "active": "low" if defs["ENC_ACTIVE_HIGH"] == "0" else "high",
		"pins": {"A": pin(defs, "ENC_A"), "B": pin(defs, "ENC_B"), "SW": pin(defs, "ENC_SW")}}


def led_probe(defs, name):
	colors = ["green", "blue", "red"]
	chans = [{"pin": p, "color": colors[i % 3]} for i, p in enumerate(pins_of(defs, name))]
	return {"id": "probe-2", "tb": "50000", "ch": chans}


def st7565r(defs):
	return {"id": "lcd", "type": "st7565r", "bus": bus(defs, "LCD_SPI_BUS", "spi"),
		"pins": {"SCK": pin(defs, "LCD_SCK") if "LCD_SCK" in defs else pin(defs, "SPI1_SCK"),
			 "MOSI": pin(defs, "LCD_MOSI") if "LCD_MOSI" in defs else pin(defs, "SPI1_MOSI"),
			 "CS": pin(defs, "LCD_CS"), "A0": pin(defs, "LCD_A0"), "RST": pin(defs, "LCD_RST")}}


def sensors(defs):
	parts = [
		st7565r(defs),
		rgb_part(defs),
		{"id": "joy", "type": "joystick", "active": "high" if defs["JOY_ACTIVE_HIGH"] == "1" else "low",
		 "pins": dict(zip(["UP", "DOWN", "LEFT", "RIGHT", "CENTER"], pins_of(defs, "JOY_PINS")))},
		i2c_part(defs, "lm75b", "lm75b", "0x48", value=25),
		i2c_part(defs, "ina226", "ina226", "0x40", bus_v=5, current_ma=100, shunt_mohm=100),
		i2c_part(defs, "oled", "ssd1306", "0x3c"),
		i2c_part(defs, "bh1750", "bh1750", "0x23", value=300),
		i2c_part(defs, "htu31d", "htu31d", "0x41", value=25, rh=50),
		i2c_part(defs, "ms5607", "ms5607", "0x76", value=20, pressure=1013.25),
		i2c_part(defs, "ltc2959", "ltc2959", "0x63", bus_v=12, current_ma=500, temp=25, shunt_mohm=50),
		i2c_part(defs, "adxl345", "adxl345", "0x53", x=0, y=0, z=1),
		{"id": "ms1s1", "type": "ms1s1", "bus": bus(defs, "MS1S1_SPI_BUS", "spi"), "psi": 50, "value": 25,
		 "pins": {"SCK": pin(defs, "MS1S1_SCK"), "MISO": pin(defs, "MS1S1_MISO"), "CS": pin(defs, "MS1S1_CS")}},
		enc_part(defs),
	]
	order = ["lcd", "oled", "joy", "enc", "ina226", "lm75b", "htu31d", "ms5607", "ltc2959", "ms1s1", "bh1750", "adxl345", "rgb", "console-2", "probe-2"]
	return parts, [led_probe(defs, "LED_INIT")], order


def display(defs):
	spi_sck, spi_mosi = pin(defs, "SPI1_SCK"), pin(defs, "SPI1_MOSI")
	parts = [
		st7565r(defs),
		i2c_part(defs, "oled-i2c", "ssd1306", "0x3c"),
		{"id": "oled-spi", "type": "ssd1306", "bus": bus(defs, "LCD_SPI_BUS", "spi"),
		 "pins": {"SCK": spi_sck, "MOSI": spi_mosi, "CS": pin(defs, "OLED_CS"), "DC": pin(defs, "OLED_DC"), "RST": pin(defs, "OLED_RST")}},
		{"id": "tft", "type": "st7735", "bus": bus(defs, "LCD_SPI_BUS", "spi"),
		 "pins": {"SCK": spi_sck, "MOSI": spi_mosi, "CS": pin(defs, "TFT_CS"), "DC": pin(defs, "TFT_DC"), "RST": pin(defs, "TFT_RST")}},
		{"id": "lcd12864", "type": "st7920", "bus": bus(defs, "ST7920_SPI_BUS", "spi"),
		 "pins": {"SCK": pin(defs, "ST7920_SCK"), "MOSI": pin(defs, "ST7920_MOSI"), "CS": pin(defs, "ST7920_CS"), "RST": pin(defs, "ST7920_RST")}},
		enc_part(defs),
	]
	order = ["lcd", "oled-i2c", "oled-spi", "tft", "lcd12864", "enc", "console-2", "probe-2"]
	return parts, [led_probe(defs, "HEARTBEAT_LED")], order


def analog(defs):
	seg = dict(zip(["A", "B", "C", "D", "E", "F", "G", "DP"], pins_of(defs, "SEG_PINS")))
	seg.update(dict(zip(["DIG1", "DIG2"], pins_of(defs, "DIGIT_PINS"))))
	parts = [
		{"id": "pot", "type": "potentiometer", "value": 1.65, "pins": {"OUT": pin(defs, "POT_PIN")}},
		{"id": "ldr", "type": "ldr", "value": 300, "pins": {"OUT": pin(defs, "LDR_PIN")}},
		{"id": "seg", "type": "sevenseg", "digits": 2, "common": "cathode", "drive": "npn_high", "pins": seg},
		enc_part(defs),
		rgb_part(defs),
	]
	order = ["pot", "ldr", "seg", "enc", "rgb", "console-2", "probe-2"]
	return parts, [led_probe(defs, "HEARTBEAT_LED")], order


def motion(defs):
	parts = [
		i2c_part(defs, "adxl345", "adxl345", "0x53", x=0, y=0, z=1),
		i2c_part(defs, "oled", "ssd1306", "0x3c"),
		i2c_part(defs, "bh1750", "bh1750", "0x23", value=300),
		rgb_part(defs),
	]
	order = ["oled", "adxl345", "bh1750", "rgb", "console-2"]
	return parts, [], order


BUILDERS = {"sensors-demo": sensors, "display-demo": display, "analog-demo": analog, "motion-demo": motion}
WIDTH = {"joy": 6, "lcd": 12, "oled": 12, "oled-i2c": 12, "oled-spi": 12, "tft": 12, "lcd12864": 12, "rgb": 6, "lm75b": 6, "ina226": 6, "htu31d": 6,
	 "ms5607": 6, "ltc2959": 6, "ms1s1": 6, "enc": 6, "bh1750": 6, "adxl345": 6, "pot": 6, "ldr": 6, "seg": 6, "probe-2": 12, "console-2": 12}


def demo_info(project):
	return json.load(open(os.path.join(ROOT, "projects", project, "demo.json"), encoding="utf-8"))


def manifest_path(project, target):
	return os.path.join(ROOT, "projects", project, "target", target, "%s-%s.emu.json" % (project, target))


def manifest(project, target):
	defs = parse_header(os.path.join(ROOT, "projects", project, "target", target, "board.h"))
	parts, probes, order = BUILDERS[project](defs)
	mcu, board = MCU[target]
	return {
		"format": "aetel-emu", "version": 1, "name": "%s · %s" % (demo_info(project)["name"], board), "mcu": mcu,
		"firmware": "prebuilt/%s-%s.axf" % (project, target),
		"parts": parts,
		"layout": {"w": {k: WIDTH[k] for k in order}, "order": order},
		"probes": probes, "macros": [],
	}


def conflicts(m):
	used = {}
	bad = []
	for p in m["parts"]:
		for sig, pn in p["pins"].items():
			if sig in BUS_SIGNALS:
				continue
			if pn in used and used[pn] != p["id"]:
				bad.append("%s usado por %s y %s" % (pn, used[pn], p["id"]))
			used[pn] = p["id"]
	for pr in m["probes"]:
		for ch in pr["ch"]:
			if ch["pin"] in used:
				bad.append("%s (sonda) ya usado por %s" % (ch["pin"], used[ch["pin"]]))
	return bad


def index():
	"""The index of the demos: every project with a demo.json, and the boards it has a configuration for."""
	demos = []
	for project in sorted(os.listdir(os.path.join(ROOT, "projects"))):
		info_path = os.path.join(ROOT, "projects", project, "demo.json")
		if not os.path.isfile(info_path):
			continue
		info = demo_info(project)
		targets = {}
		for target, (mcu, board) in MCU.items():
			path = manifest_path(project, target)
			if not os.path.isfile(path):
				continue
			base = "prebuilt/%s-%s" % (project, target)
			firmware = [base + ".axf"] + ([base + ".hex"] if os.path.isfile(os.path.join(ROOT, base + ".hex")) else [])
			targets[mcu] = {"manifest": os.path.relpath(path, ROOT).replace(os.sep, "/"), "firmware": firmware}
		if targets:
			demos.append((info.get("order", 99), project, {"id": project, "name": info["name"], "description": info["description"], "tags": info.get("tags", []), "targets": targets}))
	demos.sort(key=lambda d: (d[0], d[1]))
	return {
		"format": "aetel-emu-index", "version": 1, "name": "Demos de AETEL",
		"description": "Firmware de demostracion para el emulador de las NUCLEO: sensores, pantallas, movimiento, analogico y red.",
		"default": "sensors-demo",
		"demos": [d[2] for d in demos],
	}


def check_external(project, target):
	"""A configuration written by hand (net-demo): it exists, it is ours and it is for that board."""
	path = manifest_path(project, target)
	try:
		m = json.load(open(path, encoding="utf-8"))
	except (OSError, ValueError) as e:
		print("DESAJUSTE %s/%s: %s" % (project, target, e))
		return 1
	if m.get("format") != "aetel-emu" or m.get("mcu") != MCU[target][0]:
		print("DESAJUSTE %s/%s: no es un manifest aetel-emu de %s" % (project, target, MCU[target][0]))
		return 1
	print("ok %s/%s (escrito a mano)" % (project, target))
	return 0


def main():
	write = "--write" in sys.argv
	rc = 0
	for project in BUILDERS:
		for target in MCU:
			path = manifest_path(project, target)
			m = manifest(project, target)
			for c in conflicts(m):
				print("CONFLICTO %s/%s: %s" % (project, target, c))
				rc = 1
			if write:
				with open(path, "w", encoding="utf-8") as f:
					json.dump(m, f, indent="\t", ensure_ascii=False)
					f.write("\n")
				print("escrito", os.path.relpath(path, ROOT))
			else:
				try:
					cur = json.load(open(path, encoding="utf-8"))
				except OSError:
					cur = None
				if cur != m:
					print("DESAJUSTE %s/%s: el JSON no coincide con board.h (ejecuta scripts/wiring.py --write)" % (project, target))
					rc = 1
				else:
					print("ok %s/%s" % (project, target))
	for project in sorted(os.listdir(os.path.join(ROOT, "projects"))):
		if project not in BUILDERS and os.path.isfile(os.path.join(ROOT, "projects", project, "demo.json")):
			for target in MCU:
				if os.path.isfile(manifest_path(project, target)):
					rc |= check_external(project, target)
	idx = index()
	idx_path = os.path.join(ROOT, "Manifest.json")
	if write:
		with open(idx_path, "w", encoding="utf-8") as f:
			json.dump(idx, f, indent="\t", ensure_ascii=False)
			f.write("\n")
		print("escrito Manifest.json")
	else:
		try:
			cur = json.load(open(idx_path, encoding="utf-8"))
		except (OSError, ValueError):
			cur = None
		if cur != idx:
			print("DESAJUSTE Manifest.json: el indice no esta al dia (ejecuta scripts/wiring.py --write)")
			rc = 1
		else:
			print("ok Manifest.json (%d demos)" % len(idx["demos"]))
	return rc


if __name__ == "__main__":
	sys.exit(main())
