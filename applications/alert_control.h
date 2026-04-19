#ifndef ALERT_CONTROL_H
#define ALERT_CONTROL_H

#include <rtthread.h>

void alert_control_init(void);
void alert_control_thread_entry(void *parameter);
void alert_control_set_light_manual(rt_bool_t on);

// 这些变量用于手动/自动模式切换
extern volatile int led_manual_mode;
extern volatile int buzzer_manual_mode;
extern volatile int led_manual_state;
extern volatile int buzzer_manual_state;
extern int buzzer_force_on;

#endif // ALERT_CONTROL_H 
