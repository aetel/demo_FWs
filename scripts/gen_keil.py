#!/usr/bin/env python3
"""Genera projects/<proyecto>/target/<target>/keil/<proyecto>-<target>.uvprojx para uVision5 (ARMCC5).

Parte de scripts/keil_template.uvprojx (el proyecto F429 que ya funcionaba), le quita RTX5 y los CMSIS-Driver,
anade los HAL de ADC y UART, y pone las fuentes del proyecto, de drivers/ y de platform/. Los ficheros de configuracion
(RTE/Device/.../stm32f4xx_hal_conf.h, startup, system) los crea uVision al abrir el proyecto.
F429: derivado del proyecto probado. L432: mismo patron, sin probar: al abrirlo, Project > Manage > Run-Time Environment
y deja que uVision resuelva las versiones del pack Keil.STM32L4xx_DFP.

  scripts/gen_keil.py [proyecto ...]"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEMPLATE = os.path.join(ROOT, "scripts", "keil_template.uvprojx")
UP = "..\\..\\..\\..\\.."			# desde projects/<p>/target/<t>/keil hasta la raiz del repositorio
PROJECTS = ["sensors-demo", "display-demo", "analog-demo", "motion-demo"]
OLD_TARGET = "STM32F429_Nucleo"

CHIP = {
	"f429": {
		"device": "STM32F429ZITx", "pack": "Keil.STM32F4xx_DFP.3.1.1", "fam": "STM32F4",
		"cpu": 'IRAM(0x20000000,0x00030000) IRAM2(0x10000000,0x00010000) IROM(0x08000000,0x00200000) CPUTYPE("Cortex-M4") FPU2 CLOCK(12000000) ELITTLE',
		"define": "HSE_VALUE=8000000",
	},
	"l432": {
		"device": "STM32L432KCUx", "pack": "Keil.STM32L4xx_DFP.2.6.1", "fam": "STM32L4",
		"cpu": 'IRAM(0x20000000,0x0000C000) IRAM2(0x10000000,0x00004000) IROM(0x08000000,0x00040000) CPUTYPE("Cortex-M4") FPU2 CLOCK(4000000) ELITTLE',
		"define": "",
	},
}

PLATFORM_SRCS = {"f429": ["platform\\stm32\\hal_stm32.c", "platform\\f429\\clock.c"],
		 "l432": ["platform\\stm32\\hal_stm32.c", "platform\\l432\\clock.c"]}


def read_list(path, name):
	text = open(path, encoding="utf-8").read()
	m = re.search(r"^%s\s*:=\s*((?:.*\\\n)*.*)$" % name, text, flags=re.M)
	return m.group(1).replace("\\\n", " ").split()


def file_xml(path):
	ext = os.path.splitext(path)[1]
	ftype = {".c": 1, ".s": 2, ".h": 5}.get(ext, 5)
	return "            <File>\n              <FileName>%s</FileName>\n              <FileType>%d</FileType>\n              <FilePath>%s</FilePath>\n            </File>\n" % (
		os.path.basename(path.replace("\\", "/")), ftype, path)


def group_xml(name, paths):
	return "        <Group>\n          <GroupName>%s</GroupName>\n          <Files>\n%s          </Files>\n        </Group>\n" % (name, "".join(file_xml(p) for p in paths))


def drop_blocks(s, tag, pred):
	pat = re.compile(r"[ \t]*<%s\b[^>]*?(?:/>|>.*?</%s>)\n?" % (tag, tag), re.S)
	return pat.sub(lambda m: "" if pred(m.group(0)) else m.group(0), s)


def convert_rte(s, target):
	c = CHIP[target]
	# fuera RTX5, CMSIS-Driver y los HAL que ya no se usan
	drop_pred = lambda b: ('Cgroup="RTOS2"' in b or 'Cclass="CMSIS Driver"' in b or 'RTX_Config' in b or
			       'Csub="TIM"' in b or 'Csub="USART"' in b)
	for tag in ("api", "component", "file"):
		s = drop_blocks(s, tag, drop_pred)
	# HAL ADC y UART: copia del bloque de I2C
	m = re.search(r"([ \t]*<component Cclass=\"Device\" Cgroup=\"STM32Cube HAL\" Csub=\"I2C\".*?</component>\n)", s, re.S)
	i2c = m.group(1)
	extra = i2c.replace('Csub="I2C"', 'Csub="UART"') + i2c.replace('Csub="I2C"', 'Csub="ADC"').replace("STM32F4 HAL DMA RCC", "STM32F4 HAL DMA")
	s = s.replace(i2c, i2c + extra, 1)
	if target == "l432":
		s = s.replace("STM32F429ZITx", c["device"]).replace("STM32F4xx_DFP", "STM32L4xx_DFP").replace("STM32F4xx", "STM32L4xx")
		s = s.replace("startup_stm32f429xx", "startup_stm32l432xx").replace("STM32F429xx_ARMCC", "STM32L432xx_ARMCC")
		s = s.replace("stm32f4xx_hal_conf", "stm32l4xx_hal_conf").replace("system_stm32f4xx", "system_stm32l4xx")
		s = s.replace("STM32F4 ", "STM32L4 ").replace('version="2.17.1"', 'version="2.6.1"').replace('versionMatchMode="fixed"', 'versionMatchMode="latest"')
	return s


def generate(project, target):
	c = CHIP[target]
	pdir = os.path.join(ROOT, "projects", project)
	mk = os.path.join(pdir, "project.mk")
	srcs = ["%s\\projects\\%s\\src\\%s" % (UP, project, f) for f in read_list(mk, "SRCS")]
	drivers = ["%s\\drivers\\%s" % (UP, f.replace("/", "\\")) for f in read_list(mk, "DRIVERS")]
	hdrs = ["%s\\projects\\%s\\src\\app.h" % (UP, project), "..\\board.h"]
	plat = ["%s\\%s" % (UP, p) for p in PLATFORM_SRCS[target]]
	name = "%s-%s" % (project, target)

	s = open(TEMPLATE, encoding="utf-8", errors="replace").read()
	s = s.replace(OLD_TARGET, name)
	s = s.replace("<OutputName>proj</OutputName>", "<OutputName>%s</OutputName>" % project)
	s = convert_rte(s, target)
	if target == "l432":
		s = s.replace("STM32F429ZITx", c["device"]).replace("Keil.STM32F4xx_DFP.3.1.1", c["pack"])
		s = s.replace("STM32F4xx_2048", "STM32L4xx_256").replace("-FL0200000", "-FL040000").replace("STM32F429.svd", "STM32L4x2.svd")
		s = s.replace("STM32F4xx", "STM32L4xx").replace("stm32f4xx.h", "stm32l4xx.h")
	s = re.sub(r"<PackID>.*?</PackID>", lambda m: "<PackID>%s</PackID>" % c["pack"], s)
	s = re.sub(r"<Cpu>.*?</Cpu>", lambda m: "<Cpu>%s</Cpu>" % c["cpu"], s)

	inc = ";".join("%s\\%s" % (UP, d) for d in ["hal", "drivers", "drivers\\gfx", "drivers\\display", "drivers\\ina226", "drivers\\ms5607", "drivers\\ltc2959"])
	inc += ";%s\\projects\\%s\\src;.." % (UP, project)
	s = re.sub(r"<Define>HSE_VALUE=8000000</Define>", "<Define>%s</Define>" % c["define"], s)
	s = re.sub(r"(<Cads>.*?<IncludePath>).*?(</IncludePath>)", lambda m: m.group(1) + inc + m.group(2), s, count=1, flags=re.S)

	cmd = "cmd.exe /C if not exist %s\\prebuilt mkdir %s\\prebuilt & copy /Y .\\Objects\\%s.axf %s\\prebuilt\\%s.axf & copy /Y .\\Objects\\%s.hex %s\\prebuilt\\%s.hex" % (
		UP, UP, project, UP, name, project, UP, name)
	s = re.sub(r"(<AfterMake>\s*<RunUserProg1>)0(</RunUserProg1>\s*<RunUserProg2>0</RunUserProg2>\s*<UserProg1Name>)(</UserProg1Name>)",
		   lambda m: m.group(1) + "1" + m.group(2) + cmd.replace("&", "&amp;") + m.group(3), s, count=1)

	groups = "<Groups>\n" + group_xml("app", srcs + hdrs) + group_xml("drivers", drivers) + group_xml("platform", plat) + "      </Groups>"
	s = re.sub(r"<Groups>.*?</Groups>", lambda m: groups, s, count=1, flags=re.S)
	s = re.sub(r"\s*<LayerInfo>.*?</LayerInfo>", "", s, flags=re.S)

	out = os.path.join(pdir, "target", target, "keil")
	os.makedirs(out, exist_ok=True)
	path = os.path.join(out, name + ".uvprojx")
	with open(path, "w", encoding="utf-8", newline="\r\n") as f:
		f.write(s)
	print("escrito", os.path.relpath(path, ROOT))


if __name__ == "__main__":
	for p in (sys.argv[1:] or PROJECTS):
		for t in CHIP:
			generate(p, t)
