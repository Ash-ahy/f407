#ifndef APP_RELAY_CTRL_H_
#define APP_RELAY_CTRL_H_

#include <rtthread.h>

/* 继电器控制线程入口 */
void relay_thread_entry(void *parameter);

/* 设置/获取目标状态：RT_TRUE=打开(高电平)，RT_FALSE=关闭(低电平) */
void relay_set_target(rt_bool_t on);
rt_bool_t relay_get_target(void);

/* 屏幕控制函数 - 通过继电器控制屏幕电源 */
void screen_control(rt_bool_t on);

/* 直接应用继电器状态 - 包含屏幕初始化 */
void relay_apply(rt_bool_t on);
void relay_apply2(rt_bool_t on);
extern rt_bool_t g_screen_initialized;
#endif /* APP_RELAY_CTRL_H_ */


