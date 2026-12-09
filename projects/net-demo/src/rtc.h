#ifndef RTC_H
#define RTC_H

#include <stdint.h>

struct wall_time {
	uint16_t year;
	uint8_t month, day, hour, minute, second;
};

void rtc_start(void);
int rtc_synced(void);
void rtc_get(struct wall_time *t);

#endif
