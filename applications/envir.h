#ifndef ENV_MONITOR_H
#define ENV_MONITOR_H

#include <rtthread.h>

extern uint8_t g_temperature;
extern uint8_t g_humidity;
extern float g_light;

void env_monitor_init(void);
void env_display_thread_entry(void *parameter);

int calc_env_score(int t, int h, float l);
int get_humi_alert_level(int humi);
int get_temp_alert_level(int temp);

#endif // ENV_MONITOR_H
