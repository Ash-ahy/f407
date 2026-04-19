#ifndef __F407_VOICE_CONTROL_H__
#define __F407_VOICE_CONTROL_H__

#include <rtthread.h>

int voice_control_init(const char *uart_name, rt_uint32_t stack_size, rt_uint8_t priority, rt_uint32_t tick);

#endif /* __F407_VOICE_CONTROL_H__ */
