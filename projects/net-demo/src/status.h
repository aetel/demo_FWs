#ifndef STATUS_H
#define STATUS_H

#include <stddef.h>

int status_json(char *buf, size_t size);
int status_time(char *buf, size_t size);
const char *mqtt_state_name(void);

#endif
