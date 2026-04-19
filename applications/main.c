/*
 * Copyright (c) 2006-2025, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2025-08-24     RT-Thread    first version
 */

#include <rtthread.h>

#define DBG_TAG "main"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

#include <board.h>
#include <rtdevice.h>

#include "alert_control.h"
#include "envir.h"
#include "f407_voice_control.h"
#include "music_player.h"
#include "relay_ctrl.h"
#include "ssd1306.h"
#include "stepper_motor.h"
#include "stm32f4xx_hal.h"

#define THREAD_STACK_SIZE 2048
#define THREAD_PRIORITY 20
#define THREAD_TICK 10
#define VOICE_UART_NAME "uart2"
#define VOICE_UART_THREAD_STACK_SIZE 2048
#define LIGHT_LED_GREEN_PIN 90

int ka_mqtt(void);

static void start_application_thread(const char *name, void (*entry)(void *parameter))
{
    rt_thread_t tid = rt_thread_create(name, entry, RT_NULL, THREAD_STACK_SIZE, THREAD_PRIORITY, THREAD_TICK);
    if (tid != RT_NULL) {
        rt_thread_startup(tid);
    } else {
        rt_kprintf("ERROR: failed to create thread: %s\n", name);
    }
}

static void start_background_threads(void)
{
    start_application_thread("env_disp", env_display_thread_entry);
    start_application_thread("led_buz", alert_control_thread_entry);
    start_application_thread("music", music_player_thread_entry);
    start_application_thread("stepper", stepper_motor_thread_entry);
    start_application_thread("relay", relay_thread_entry);
}

static void init_local_devices(void)
{
    HAL_Init();
    rt_kprintf("HAL_Init completed\n");

    music_player_init();
    rt_kprintf("Music player initialized\n");

    alert_control_init();
    rt_kprintf("Alert control initialized\n");

    rt_pin_mode(LIGHT_LED_GREEN_PIN, PIN_MODE_OUTPUT);
    rt_pin_write(LIGHT_LED_GREEN_PIN, PIN_LOW);

    stepper_motor_init();
    rt_kprintf("Stepper motor initialized\n");
}

int main(void)
{
    rt_kprintf("=== System Starting ===\n");
    rt_kprintf("STM32F407 + RT-Thread\n");

    init_local_devices();

    ka_mqtt();
    start_background_threads();

    if (voice_control_init(VOICE_UART_NAME, VOICE_UART_THREAD_STACK_SIZE, THREAD_PRIORITY, THREAD_TICK) != RT_EOK) {
        rt_kprintf("ERROR: voice uart link init failed\n");
    }

    rt_kprintf("=== All threads created, entering main loop ===\n");
    return RT_EOK;
}
