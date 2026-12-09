# GNU Arm Embedded build, no vendor IDE. Needs arm-none-eabi-gcc (newlib-nano) and make.
#   ../../scripts/fetch.sh         third party sources into ../../third_party/ (o usar el Makefile raiz: make PROJECT=net-demo)
#   make                           build/net-demo.elf (+ .axf copy, .hex, .bin) and the size report
#   make ETH_MAC_STR=02:86:00:00:00:02 BROKER=192.168.86.10 FTP=192.168.86.10 NTP=192.168.86.1
#   make EXTRA='-DHTTPC_URL=\"http://example.com/\"'

NAME	:= net-demo
BUILD	:= build
CROSS	?= arm-none-eabi-
TP	:= ../../third_party

CC	:= $(CROSS)gcc
OBJCOPY	:= $(CROSS)objcopy
SIZE	:= $(CROSS)size

HAL	:= $(TP)/stm32f4xx-hal
DEV	:= $(TP)/cmsis-device-f4
LWIP	:= $(TP)/lwip/src

HAL_MODS := hal hal_cortex hal_dma hal_dma_ex hal_eth hal_exti hal_flash hal_flash_ex hal_flash_ramfunc hal_gpio hal_pwr hal_pwr_ex \
	    hal_rcc hal_rcc_ex hal_rtc hal_rtc_ex hal_uart

LWIP_CORE := init def dns inet_chksum ip mem memp netif pbuf stats sys tcp tcp_in tcp_out timeouts udp \
	     altcp altcp_alloc altcp_tcp
LWIP_IP4  := acd dhcp etharp icmp ip4 ip4_addr ip4_frag

SRCS := $(wildcard src/*.c) \
	$(TP)/lan8742/lan8742.c \
	$(DEV)/Source/Templates/system_stm32f4xx.c \
	$(addprefix $(HAL)/Src/stm32f4xx_,$(addsuffix .c,$(HAL_MODS))) \
	$(addprefix $(LWIP)/core/,$(addsuffix .c,$(LWIP_CORE))) \
	$(addprefix $(LWIP)/core/ipv4/,$(addsuffix .c,$(LWIP_IP4))) \
	$(LWIP)/netif/ethernet.c \
	$(LWIP)/apps/http/httpd.c $(LWIP)/apps/http/fs.c $(LWIP)/apps/http/http_client.c \
	$(LWIP)/apps/mqtt/mqtt.c $(LWIP)/apps/sntp/sntp.c
ASMS := $(DEV)/Source/Templates/gcc/startup_stm32f429xx.s

INCS := -Isrc -Iport -I$(LWIP)/include -I$(HAL)/Inc -I$(HAL)/Inc/Legacy -I$(TP)/lan8742 \
	-I$(DEV)/Include -I$(TP)/cmsis-core/CMSIS/Core/Include -I$(TP)/cmsis-core/Include

CPU	:= -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
DEFS	:= -DSTM32F429xx -DUSE_HAL_DRIVER -DHSE_VALUE=8000000U

ifdef ETH_MAC_STR
ETH_MAC_BYTES := $(shell echo $(ETH_MAC_STR) | sed 's/\(..\):*/0x\1,/g; s/,$$//')
DEFS += '-DETH_MAC=$(ETH_MAC_BYTES)'
endif
ifdef BROKER
DEFS += '-DMQTT_BROKER_IP="$(BROKER)"'
endif
ifdef FTP
DEFS += '-DFTP_SERVER_IP="$(FTP)"'
endif
ifdef NTP
DEFS += '-DNTP_SERVER="$(NTP)"'
endif

# -Wall -Wextra for our code; the vendor trees only get the warnings they are clean for
WARN	:= -Wall -Wextra
CFLAGS	:= $(CPU) $(DEFS) $(INCS) -std=gnu11 -Os -g3 -ffunction-sections -fdata-sections $(EXTRA)
LDFLAGS	:= $(CPU) -T../../platform/f429/STM32F429ZITx_FLASH.ld --specs=nano.specs \
	   -Wl,--gc-sections -Wl,--no-warn-rwx-segments -Wl,-Map=$(BUILD)/$(NAME).map -Wl,--start-group -lc -lm -lgcc -Wl,--end-group

OBJS := $(patsubst %,$(BUILD)/%.o,$(subst /,_,$(basename $(SRCS) $(ASMS))))

all: $(BUILD)/$(NAME).axf $(BUILD)/$(NAME).hex $(BUILD)/$(NAME).bin
	$(SIZE) $(BUILD)/$(NAME).elf

define rule
$(BUILD)/$(subst /,_,$(basename $(1))).o: $(1) | $(BUILD)
	$(CC) $(CFLAGS) $(2) -MMD -MP -c $$< -o $$@
endef

$(foreach s,$(filter src/%.c,$(SRCS)),$(eval $(call rule,$(s),$(WARN))))
$(foreach s,$(filter-out src/%.c,$(SRCS)),$(eval $(call rule,$(s),-w)))
$(foreach s,$(ASMS),$(eval $(call rule,$(s),-x assembler-with-cpp)))

$(BUILD)/$(NAME).elf: $(OBJS)
	$(CC) $(OBJS) $(LDFLAGS) -o $@

$(BUILD)/$(NAME).axf: $(BUILD)/$(NAME).elf
	cp $< $@

$(BUILD)/%.hex: $(BUILD)/%.elf
	$(OBJCOPY) -O ihex $< $@

$(BUILD)/%.bin: $(BUILD)/%.elf
	$(OBJCOPY) -O binary -S $< $@

$(BUILD):
	mkdir -p $@

clean:
	rm -rf $(BUILD)

-include $(OBJS:.o=.d)

.PHONY: all clean
