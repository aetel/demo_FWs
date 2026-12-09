# Firmwares de demo para el emulador de AETEL (NUCLEO-F429ZI y NUCLEO-L432KC).
#
#   make                                   PROJECT=sensors-demo TARGET=f429
#   make PROJECT=analog-demo TARGET=l432   otro proyecto / chip
#   make world                             todos los proyectos para todos sus targets
#   make list                              proyectos y targets
#   make docker                            igual que "make world" pero dentro del contenedor (ver Dockerfile)
#   make host PROJECT=.. TARGET=..         compila y ejecuta el proyecto en el PC contra el HAL de pruebas
#
# Cada compilacion deja build/<proyecto>-<target>/ y copia .axf y .hex a prebuilt/<proyecto>-<target>.*
# Requisitos: arm-none-eabi-gcc (newlib-nano) y make; scripts/fetch.sh para el HAL de ST.

PROJECT	?= sensors-demo
TARGET	?= f429
PROJECTS := sensors-demo display-demo analog-demo motion-demo net-demo
THIRD_PARTY ?= $(CURDIR)/third_party
CROSS	?= arm-none-eabi-
IMAGE	?= aetel-fw

ifeq ($(filter $(PROJECT),$(PROJECTS)),)
$(error PROJECT=$(PROJECT) no existe. Proyectos: $(PROJECTS))
endif
include projects/$(PROJECT)/project.mk
ifeq ($(filter $(TARGET),$(TARGETS)),)
$(error $(PROJECT) no tiene target $(TARGET). Targets: $(TARGETS))
endif
include platform/$(TARGET)/platform.mk

OUT	:= build/$(PROJECT)-$(TARGET)
PREBUILT := prebuilt

CC	:= $(CROSS)gcc
OBJCOPY	:= $(CROSS)objcopy
SIZE	:= $(CROSS)size

PSRC	:= projects/$(PROJECT)/src
PTGT	:= projects/$(PROJECT)/target/$(TARGET)
CORE_INC := -I$(THIRD_PARTY)/cmsis-core/CMSIS/Core/Include -I$(THIRD_PARTY)/cmsis-core/Include

ifeq ($(EXTERNAL),1)
# ------------------------------------------------------------------ proyecto con Makefile propio
all:
	$(MAKE) -C projects/$(PROJECT) THIRD_PARTY=$(THIRD_PARTY) CROSS=$(CROSS)
	mkdir -p $(PREBUILT)
	cp projects/$(PROJECT)/build/$(PROJECT).axf $(PREBUILT)/$(PROJECT)-$(TARGET).axf
	cp projects/$(PROJECT)/build/$(PROJECT).hex $(PREBUILT)/$(PROJECT)-$(TARGET).hex

clean:
	$(MAKE) -C projects/$(PROJECT) clean
else
# ------------------------------------------------------------------ proyectos con HAL propio (hal/ + drivers/ + platform/)
APP_SRCS	:= $(addprefix $(PSRC)/,$(SRCS))
DRV_SRCS	:= $(addprefix drivers/,$(DRIVERS))
# codigo de terceros: sin avisos propios
VENDOR_SRCS	:= $(filter drivers/ina226/driver_% drivers/ms5607/% drivers/ltc2959/%,$(DRV_SRCS))
OUR_SRCS	:= $(APP_SRCS) $(filter-out $(VENDOR_SRCS),$(DRV_SRCS)) $(PLAT_SRCS)
HAL_SRCS	:= $(addprefix $(HAL_DIR)/Src/$(HAL_PREFIX),$(addsuffix .c,$(HAL_MODS)))
ST_SRCS		:= $(SYSTEM) $(HAL_SRCS) $(VENDOR_SRCS)
ASMS		:= $(STARTUP)

INCS	:= -Ihal -Idrivers -Idrivers/gfx -Idrivers/display -Idrivers/ina226 -Idrivers/ms5607 -Idrivers/ltc2959 \
	   -I$(PSRC) -I$(PTGT) -Iplatform/$(TARGET) \
	   -I$(HAL_DIR)/Inc -I$(HAL_DIR)/Inc/Legacy -I$(DEV_DIR)/Include $(CORE_INC)

WARN	:= -Wall -Wextra -Wno-unused-parameter
CFLAGS	:= $(CPU) $(DEFS) $(INCS) -std=gnu11 -Os -g3 -ffunction-sections -fdata-sections $(EXTRA)
LDFLAGS	:= $(CPU) -T$(LDSCRIPT) --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections -Wl,--no-warn-rwx-segments \
	   -Wl,-Map=$(OUT)/$(PROJECT).map -Wl,--start-group -lc -lm -lgcc -Wl,--end-group

OBJ	= $(OUT)/obj/$(subst /,_,$(basename $(1))).o
OBJS	:= $(foreach s,$(OUR_SRCS) $(ST_SRCS) $(ASMS),$(call OBJ,$(s)))

all: $(OUT)/$(PROJECT).axf $(OUT)/$(PROJECT).hex $(OUT)/$(PROJECT).bin
	$(SIZE) $(OUT)/$(PROJECT).elf
	mkdir -p $(PREBUILT)
	cp $(OUT)/$(PROJECT).axf $(PREBUILT)/$(PROJECT)-$(TARGET).axf
	cp $(OUT)/$(PROJECT).hex $(PREBUILT)/$(PROJECT)-$(TARGET).hex

define rule
$(call OBJ,$(1)): $(1) | $(OUT)/obj
	$(CC) $(CFLAGS) $(2) -MMD -MP -c $$< -o $$@
endef

$(foreach s,$(OUR_SRCS),$(eval $(call rule,$(s),$(WARN))))
$(foreach s,$(ST_SRCS),$(eval $(call rule,$(s),-w)))
$(foreach s,$(ASMS),$(eval $(call rule,$(s),-x assembler-with-cpp)))

$(OUT)/$(PROJECT).elf: $(OBJS) $(LDSCRIPT)
	$(CC) $(OBJS) $(LDFLAGS) -o $@

$(OUT)/$(PROJECT).axf: $(OUT)/$(PROJECT).elf
	cp $< $@

$(OUT)/%.hex: $(OUT)/%.elf
	$(OBJCOPY) -O ihex $< $@

$(OUT)/%.bin: $(OUT)/%.elf
	$(OBJCOPY) -O binary -S $< $@

$(OUT)/obj:
	mkdir -p $@

clean:
	rm -rf $(OUT)

-include $(OBJS:.o=.d)
endif

# ------------------------------------------------------------------ utilidades (no dependen de PROJECT/TARGET)
.PHONY: all clean world list docker host check

world:
	@set -e; for p in $(PROJECTS); do \
		for t in $$(sed -n 's/^TARGETS *:= *//p' projects/$$p/project.mk); do \
			echo "=== $$p / $$t"; $(MAKE) --no-print-directory PROJECT=$$p TARGET=$$t; \
		done; \
	done

list:
	@for p in $(PROJECTS); do echo "$$p: $$(sed -n 's/^TARGETS *:= *//p' projects/$$p/project.mk)"; done

host:
	sh tests/host/run.sh $(PROJECT) $(TARGET)

check:
	python3 scripts/wiring.py
	sh tests/syntax/run.sh
	@for p in sensors-demo display-demo analog-demo motion-demo; do for t in f429 l432; do \
		sh tests/host/run.sh $$p $$t > /dev/null && echo "host $$p $$t ok" || { echo "host $$p $$t FALLA"; exit 1; }; done; done

docker:
	docker build -t $(IMAGE) .
	docker run --rm -v "$(CURDIR)":/work -u $$(id -u):$$(id -g) $(IMAGE) make world
