#include "rtc.h"
#include "log.h"
#include "stm32f4xx_hal.h"

static RTC_HandleTypeDef hrtc;
static int synced;

static uint32_t bcd_to_bin(uint32_t v) {
	return (v >> 4) * 10 + (v & 15);
}

void rtc_start(void) {
	RCC_OscInitTypeDef osc = {0};
	RCC_PeriphCLKInitTypeDef clk = {0};

	osc.OscillatorType = RCC_OSCILLATORTYPE_LSI;
	osc.LSIState = RCC_LSI_ON;
	osc.PLL.PLLState = RCC_PLL_NONE;
	if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
		log_printf("rtc: LSI did not start");
		return;
	}
	clk.PeriphClockSelection = RCC_PERIPHCLK_RTC;
	clk.RTCClockSelection = RCC_RTCCLKSOURCE_LSI;
	HAL_RCCEx_PeriphCLKConfig(&clk);
	__HAL_RCC_RTC_ENABLE();

	hrtc.Instance = RTC;
	hrtc.Init.HourFormat = RTC_HOURFORMAT_24;
	hrtc.Init.AsynchPrediv = 127;
	hrtc.Init.SynchPrediv = 249;
	hrtc.Init.OutPut = RTC_OUTPUT_DISABLE;
	if (HAL_RTC_Init(&hrtc) != HAL_OK) {
		log_printf("rtc: init failed");
	}
}

void rtc_get(struct wall_time *t) {
	RTC_TimeTypeDef tm;
	RTC_DateTypeDef dt;

	HAL_RTC_GetTime(&hrtc, &tm, RTC_FORMAT_BCD);
	HAL_RTC_GetDate(&hrtc, &dt, RTC_FORMAT_BCD);
	t->year = (uint16_t)(2000 + bcd_to_bin(dt.Year));
	t->month = (uint8_t)bcd_to_bin(dt.Month);
	t->day = (uint8_t)bcd_to_bin(dt.Date);
	t->hour = (uint8_t)bcd_to_bin(tm.Hours);
	t->minute = (uint8_t)bcd_to_bin(tm.Minutes);
	t->second = (uint8_t)bcd_to_bin(tm.Seconds);
}

int rtc_synced(void) {
	return synced;
}

/* Hinnant's civil_from_days, so newlib's time code stays out of the image */
static void civil_from_days(int32_t z, uint32_t *y, uint32_t *m, uint32_t *d) {
	uint32_t doe, yoe, doy, mp;
	int32_t era;

	z += 719468;
	era = (z >= 0 ? z : z - 146096) / 146097;
	doe = (uint32_t)(z - era * 146097);
	yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	mp = (5 * doy + 2) / 153;
	*d = doy - (153 * mp + 2) / 5 + 1;
	*m = mp < 10 ? mp + 3 : mp - 9;
	*y = (uint32_t)((int32_t)yoe + era * 400) + (*m <= 2);
}

void rtc_set_epoch(unsigned long sec) {
	RTC_TimeTypeDef tm = {0};
	RTC_DateTypeDef dt = {0};
	uint32_t y, m, d, rem = (uint32_t)(sec % 86400u);
	int32_t days = (int32_t)(sec / 86400u);

	civil_from_days(days, &y, &m, &d);
	tm.Hours = (uint8_t)(rem / 3600);
	tm.Minutes = (uint8_t)(rem / 60 % 60);
	tm.Seconds = (uint8_t)(rem % 60);
	tm.TimeFormat = RTC_HOURFORMAT12_AM;
	tm.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
	tm.StoreOperation = RTC_STOREOPERATION_RESET;
	dt.Year = (uint8_t)(y - 2000);
	dt.Month = (uint8_t)m;
	dt.Date = (uint8_t)d;
	dt.WeekDay = (uint8_t)((days + 4) % 7 == 0 ? 7 : (days + 4) % 7);
	if (HAL_RTC_SetTime(&hrtc, &tm, RTC_FORMAT_BIN) == HAL_OK && HAL_RTC_SetDate(&hrtc, &dt, RTC_FORMAT_BIN) == HAL_OK) {
		synced = 1;
		log_printf("sntp: rtc set to %04lu-%02lu-%02lu %02lu:%02lu:%02lu UTC", (unsigned long)y, (unsigned long)m,
			   (unsigned long)d, (unsigned long)(rem / 3600), (unsigned long)(rem / 60 % 60), (unsigned long)(rem % 60));
	} else {
		log_printf("sntp: rtc write failed");
	}
}
