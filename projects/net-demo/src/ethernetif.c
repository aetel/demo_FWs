#include "ethernetif.h"
#include "config.h"
#include "log.h"
#include "lan8742.h"
#include "lwip/etharp.h"
#include "lwip/pbuf.h"
#include "lwip/timeouts.h"
#include "netif/ethernet.h"
#include "stm32f4xx_hal.h"
#include <string.h>

#define RX_BUF_SIZE	1536u
#define RX_SLOTS	(ETH_RX_DESC_CNT + 4)
#define TX_TIMEOUT_MS	20u
#define PHY_ADDR_SCAN	0u

const uint8_t eth_mac[6] = {ETH_MAC};

static ETH_HandleTypeDef heth;
static ETH_DMADescTypeDef rx_desc[ETH_RX_DESC_CNT] __attribute__((aligned(4)));
static ETH_DMADescTypeDef tx_desc[ETH_TX_DESC_CNT] __attribute__((aligned(4)));
static lan8742_Object_t phy;
static int link_state = -1;

struct rx_slot {
	struct pbuf_custom pbuf;
	uint8_t used;
};

static struct rx_slot rx_slots[RX_SLOTS];
static uint8_t rx_pool[RX_SLOTS][RX_BUF_SIZE] __attribute__((aligned(4)));

static int32_t io_init(void) {
	return 0;
}

static int32_t io_deinit(void) {
	return 0;
}

static int32_t io_write(uint32_t addr, uint32_t reg, uint32_t value) {
	return HAL_ETH_WritePHYRegister(&heth, addr, reg, value) == HAL_OK ? 0 : -1;
}

static int32_t io_read(uint32_t addr, uint32_t reg, uint32_t *value) {
	return HAL_ETH_ReadPHYRegister(&heth, addr, reg, value) == HAL_OK ? 0 : -1;
}

static int32_t io_tick(void) {
	return (int32_t)HAL_GetTick();
}

static lan8742_IOCtx_t phy_io = {io_init, io_deinit, io_write, io_read, io_tick};

/* RMII pins of the NUCLEO-F429ZI */
void HAL_ETH_MspInit(ETH_HandleTypeDef *h) {
	GPIO_InitTypeDef gpio = {0};

	(void)h;
	__HAL_RCC_GPIOA_CLK_ENABLE();
	__HAL_RCC_GPIOB_CLK_ENABLE();
	__HAL_RCC_GPIOC_CLK_ENABLE();
	__HAL_RCC_GPIOG_CLK_ENABLE();
	gpio.Mode = GPIO_MODE_AF_PP;
	gpio.Pull = GPIO_NOPULL;
	gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
	gpio.Alternate = GPIO_AF11_ETH;
	gpio.Pin = GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_7;
	HAL_GPIO_Init(GPIOA, &gpio);
	gpio.Pin = GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_5;
	HAL_GPIO_Init(GPIOC, &gpio);
	gpio.Pin = GPIO_PIN_13;
	HAL_GPIO_Init(GPIOB, &gpio);
	gpio.Pin = GPIO_PIN_11 | GPIO_PIN_13;
	HAL_GPIO_Init(GPIOG, &gpio);
	__HAL_RCC_ETH_CLK_ENABLE();
}

void HAL_ETH_RxAllocateCallback(uint8_t **buff) {
	uint32_t i;

	*buff = NULL;
	for (i = 0; i < RX_SLOTS; i++) {
		if (!rx_slots[i].used) {
			rx_slots[i].used = 1;
			*buff = rx_pool[i];
			return;
		}
	}
}

static void rx_slot_free(struct pbuf *p) {
	struct rx_slot *s = (struct rx_slot *)p;

	s->used = 0;
}

void HAL_ETH_RxLinkCallback(void **start, void **end, uint8_t *buff, uint16_t length) {
	struct pbuf **first = (struct pbuf **)start;
	struct pbuf **last = (struct pbuf **)end;
	struct rx_slot *s = &rx_slots[(size_t)(buff - rx_pool[0]) / RX_BUF_SIZE];
	struct pbuf *p, *q;

	s->pbuf.custom_free_function = rx_slot_free;
	p = pbuf_alloced_custom(PBUF_RAW, length, PBUF_REF, &s->pbuf, buff, RX_BUF_SIZE);
	if (p == NULL) {
		s->used = 0;
		return;
	}
	if (*first == NULL) {
		*first = p;
	} else {
		(*last)->next = p;
	}
	*last = p;
	for (q = *first; q != p; q = q->next) {
		q->tot_len = (u16_t)(q->tot_len + p->tot_len);
	}
}

static int in_sram(const void *p) {
	uint32_t a = (uint32_t)p;

	return a >= 0x20000000u && a < 0x20030000u;
}

/* The MAC's DMA reads SRAM only; a payload in flash (httpd's pages) is copied first */
static err_t low_level_output(struct netif *netif, struct pbuf *p) {
	ETH_BufferTypeDef bufs[ETH_TX_DESC_CNT];
	ETH_TxPacketConfigTypeDef cfg = {0};
	struct pbuf *q, *bounce = NULL;
	uint32_t n = 0;
	int need_copy = 0;

	(void)netif;
	for (q = p; q != NULL; q = q->next) {
		need_copy |= !in_sram(q->payload);
		n++;
	}
	if (need_copy || n > ETH_TX_DESC_CNT) {
		bounce = pbuf_alloc(PBUF_RAW, p->tot_len, PBUF_RAM);
		if (bounce == NULL) {
			return ERR_MEM;
		}
		pbuf_copy(bounce, p);
		p = bounce;
	}
	n = 0;
	for (q = p; q != NULL; q = q->next, n++) {
		bufs[n].buffer = q->payload;
		bufs[n].len = q->len;
		bufs[n].next = q->next ? &bufs[n + 1] : NULL;
	}
	cfg.Attributes = ETH_TX_PACKETS_FEATURES_CSUM | ETH_TX_PACKETS_FEATURES_CRCPAD;
	cfg.Length = p->tot_len;
	cfg.TxBuffer = bufs;
	cfg.CRCPadCtrl = ETH_CRC_PAD_INSERT;
	cfg.ChecksumCtrl = ETH_DMATXDESC_CIC_TCPUDPICMP_FULL;
	n = HAL_ETH_Transmit(&heth, &cfg, TX_TIMEOUT_MS);
	if (bounce != NULL) {
		pbuf_free(bounce);
	}
	return n == HAL_OK ? ERR_OK : ERR_IF;
}

err_t ethernetif_init(struct netif *netif) {
	netif->name[0] = 'e';
	netif->name[1] = 'n';
	netif->output = etharp_output;
	netif->linkoutput = low_level_output;
	netif->hwaddr_len = ETH_HWADDR_LEN;
	memcpy(netif->hwaddr, eth_mac, 6);
	netif->mtu = 1500;
	netif->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP;

	heth.Instance = ETH;
	heth.Init.MACAddr = (uint8_t *)eth_mac;
	heth.Init.MediaInterface = HAL_ETH_RMII_MODE;
	heth.Init.TxDesc = tx_desc;
	heth.Init.RxDesc = rx_desc;
	heth.Init.RxBuffLen = RX_BUF_SIZE;
	if (HAL_ETH_Init(&heth) != HAL_OK) {
		log_printf("eth: HAL_ETH_Init failed");
		return ERR_IF;
	}
	if (LAN8742_RegisterBusIO(&phy, &phy_io) != 0 || LAN8742_Init(&phy) != LAN8742_STATUS_OK) {
		log_printf("eth: PHY init failed");
		return ERR_IF;
	}
	log_printf("eth: PHY at address %lu", (unsigned long)phy.DevAddr);
	return ERR_OK;
}

void ethernetif_input(struct netif *netif) {
	struct pbuf *p = NULL;
	int guard = ETH_RX_DESC_CNT;

	while (guard-- > 0 && HAL_ETH_ReadData(&heth, (void **)&p) == HAL_OK && p != NULL) {
		if (netif->input(p, netif) != ERR_OK) {
			pbuf_free(p);
		}
		p = NULL;
	}
}

static void mac_follow_phy(int32_t state) {
	ETH_MACConfigTypeDef mac;

	HAL_ETH_GetMACConfig(&heth, &mac);
	mac.DuplexMode = (state == LAN8742_STATUS_100MBITS_FULLDUPLEX || state == LAN8742_STATUS_10MBITS_FULLDUPLEX) ?
		ETH_FULLDUPLEX_MODE : ETH_HALFDUPLEX_MODE;
	mac.Speed = (state == LAN8742_STATUS_100MBITS_FULLDUPLEX || state == LAN8742_STATUS_100MBITS_HALFDUPLEX) ?
		ETH_SPEED_100M : ETH_SPEED_10M;
	HAL_ETH_SetMACConfig(&heth, &mac);
}

void ethernetif_check_link(struct netif *netif) {
	int32_t s = LAN8742_GetLinkState(&phy);
	int up = s > LAN8742_STATUS_LINK_DOWN;

	if (up == link_state) {
		return;
	}
	link_state = up;
	if (up) {
		mac_follow_phy(s);
		HAL_ETH_Start(&heth);
		log_printf("eth: link up (%s %s)", (s == LAN8742_STATUS_100MBITS_FULLDUPLEX || s == LAN8742_STATUS_100MBITS_HALFDUPLEX) ? "100M" : "10M",
			   (s == LAN8742_STATUS_100MBITS_FULLDUPLEX || s == LAN8742_STATUS_10MBITS_FULLDUPLEX) ? "full" : "half");
		netif_set_link_up(netif);
	} else {
		HAL_ETH_Stop(&heth);
		log_printf("eth: link down");
		netif_set_link_down(netif);
	}
}
