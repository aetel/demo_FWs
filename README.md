# Firmwares de demo del emulador (NUCLEO-F429ZI y NUCLEO-L432KC)

Los drivers no tocan hardware: hablan con una HAL mínima (`hal/hal.h`). Cada chip implementa esa HAL una vez
(`platform/`), y cada proyecto elige sus pines por target. Sin RTOS: bucle principal + tick de 1 ms.

```
Makefile  Dockerfile  scripts/     compilar (Make / Docker), regenerar JSON y proyectos Keil
prebuilt/                          aquí caen los .axf y .hex: <proyecto>-<target>.axf
hal/hal.h                          API de hardware: tiempo, GPIO, I2C, SPI, ADC, UART (sin implementación)
drivers/                           chips y periféricos, independientes del hardware (solo usan hal.h)
  gfx/ display/                    framebuffer monocromo + ST7565R, ST7920, SSD1306 (I2C/SPI), ST7735
  ina226/ ms5607/ ltc2959/         código de terceros / GardenISE, enlazado con i2c_dev
platform/stm32/hal_stm32.c         HAL sobre STM32Cube (común F4 y L4)
platform/f429/ platform/l432/      reloj, linker, hal_conf, platform.mk
projects/<nombre>/
  src/                             aplicación (igual para todos los targets)
  project.mk                       fuentes y drivers que usa
  target/<f429|l432>/              board.h (pines), <proyecto>-<target>.emu.json (configuracion del emulador), keil/<proyecto>-<target>.uvprojx
tests/host/                        el proyecto real contra una HAL de PC con modelos de los chips
```

## Proyectos

| Proyecto | Qué hace | Hardware |
|---|---|---|
| `sensors-demo` | Escanea I2C/SPI, avisa por consola, muestra cada sensor en LCD 128x32 y OLED 128x64 | ST7565R, SSD1306 I2C, LM75B, INA226, HTU31D, MS5607, LTC2959, BH1750, ADXL34x, MS1S1, joystick, encoder, LEDs, RGB |
| `display-demo` | Mismos gráficos en todas las pantallas; el encoder cambia de página | ST7565R, ST7920 (SPI serie), SSD1306 I2C y SPI, ST7735 160x80 |
| `analog-demo` | Potenciómetro y LDR en 2 dígitos de 7 segmentos multiplexados; el encoder cambia de modo | ADC, 7 seg cátodo común con 2 transistores, RGB, encoder |
| `motion-demo` | Nivel de burbuja con ADXL34x en el OLED, RGB según inclinación | ADXL34x, SSD1306 I2C, BH1750, RGB |
| `net-demo` | Sin cambios (lwIP, Ethernet). Solo F429, Makefile propio | |

## Compilar

Make (necesita `arm-none-eabi-gcc` con newlib-nano, `make`, `git`):

```
scripts/fetch.sh                                    # HAL de ST y CMSIS en third_party/
make PROJECT=analog-demo TARGET=l432                # build/analog-demo-l432/ + prebuilt/analog-demo-l432.{axf,hex}
make world                                          # todo
make list
```

Docker (el HAL queda dentro de la imagen):

```
docker build -t aetel-fw .
docker run --rm -v "$PWD":/work -u $(id -u):$(id -g) aetel-fw                                   # make world
docker run --rm -v "$PWD":/work -u $(id -u):$(id -g) aetel-fw make PROJECT=sensors-demo TARGET=f429
```

Keil uVision5: abre `projects/<p>/target/<t>/keil/<p>-<t>.uvprojx`. Al terminar copia el `.axf` y el `.hex` a `prebuilt/`.
La primera vez, Project > Manage > Run-Time Environment > OK para que uVision cree `RTE/`.

## Añadir cosas

- Driver nuevo: `drivers/<x>.[ch]`, solo `#include "hal.h"`. Añade el `.c` a `DRIVERS` del `project.mk`.
- Proyecto nuevo: copia uno de `projects/`, añádelo a `PROJECTS` en el `Makefile` y a `BUILDERS` en `scripts/wiring.py`.
- Target nuevo (p. ej. otro chip): `platform/<t>/` con `platform.mk`, linker, `clock.c`, y su `hal_*.c`; luego
  `projects/*/target/<t>/board.h`. Los drivers y las apps no cambian.
- Pines: se editan en `board.h`; `scripts/wiring.py --write` regenera los JSON y `scripts/gen_keil.py` los proyectos Keil.

## Comprobaciones

`make check`: JSON coincide con `board.h` y no hay pines repetidos; sintaxis de `hal_stm32.c`; los cuatro proyectos
compilan con gcc de PC contra `tests/host` y pasan su escenario (escaneo I2C con CRC de HTU31D y MS5607, INA226,
LTC2959, MS1S1, multiplexado de 7 segmentos sin fantasmas, burbuja, volcado de las pantallas).

## Configuración del emulador

- `projects/<proyecto>/target/<target>/<proyecto>-<target>.emu.json`: la configuración de una demo en una placa (módulos conectados,
  pines, disposición, firmware y, en `net-demo`, la red virtual). Se genera de `board.h` con `scripts/wiring.py --write`
  (`net-demo` se escribe a mano).
- `projects/<proyecto>/demo.json`: nombre, descripción, etiquetas y orden con que aparece en la página.
- `Manifest.json` (raíz): el índice que lee la página del emulador (`"format": "aetel-emu-index"`): las demos, para qué
  placas hay configuración y qué firmwares ofrece cada una (`.axf`, `.hex`). También se genera con `scripts/wiring.py --write`;
  `scripts/wiring.py` sin opciones comprueba que todo está al día.
