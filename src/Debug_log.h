#ifndef __DEBUG_H
#define __DEBUG_H

#include <stdint.h>
#include "hal/time_hw.h"

#ifdef __cplusplus
extern "C" {
#endif

#define Debug_log_on
#define Debug_log_baudrate 115200

static inline void Delay_Init(void) { }
static inline void Delay_Us(uint32_t n) { delay_us(n); }
static inline void Delay_Ms(uint32_t n) { delay(n); }

void Debug_log_init(void);
uint64_t Debug_log_count64(void);
void Debug_log_time(void);
extern void Debug_log_write(const void *data);
extern void Debug_log_write_buf(const void *data,int num);
extern void Debug_log_printf(const char *fmt, ...);

#define DEBUG_time_log()

#ifdef Debug_log_on
  #define DEBUG_init()        Debug_log_init()
  #define DEBUG(...)          Debug_log_printf(__VA_ARGS__)
  #define DEBUG_time()        Debug_log_time()
  #define DEBUG_get_time()    Debug_log_count64()
#else
  #define DEBUG_init()        do{}while(0)
  #define DEBUG(...)          do{}while(0)
  #define DEBUG_time()        do{}while(0)
  #define DEBUG_get_time()    (0ULL)
#endif

#ifdef __cplusplus
}
#endif

#endif