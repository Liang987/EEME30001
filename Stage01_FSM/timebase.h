#ifndef CONTROLLER_TIMEBASE_H
#define CONTROLLER_TIMEBASE_H

#include <stdint.h>

void timebaseInit(void);
/* Milliseconds since Timer0 started; wraps modulo 2^32. */
uint32_t timebaseNowMs(void);

#endif
