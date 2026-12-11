#ifndef STUB_LWP_WATCHDOG_H
#define STUB_LWP_WATCHDOG_H
#include <stdint.h>
/* In libogc these are NOT pulled in by gccore.h; keeping them here makes the
 * syntax check catch a missing include. */
uint64_t gettime(void);
uint64_t ticks_to_microsecs(uint64_t ticks);
#endif
