#ifndef LWIP_ARCH_CC_H
#define LWIP_ARCH_CC_H

#include <stdint.h>

#define LWIP_NO_STDDEF_H	0
#define LWIP_NO_STDINT_H	0
#define LWIP_NO_INTTYPES_H	0
#define LWIP_NO_LIMITS_H	0
#define LWIP_NO_CTYPE_H		0

#define BYTE_ORDER		LITTLE_ENDIAN

#define LWIP_PLATFORM_ASSERT(x)	do { net_fatal(x, __FILE__, __LINE__); } while (0)
#define LWIP_PLATFORM_DIAG(x)	do { } while (0)

void net_fatal(const char *msg, const char *file, int line);
uint32_t net_random(void);
#define LWIP_RAND()		net_random()

#endif
