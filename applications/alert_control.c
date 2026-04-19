#include <stdint.h>
#include "stm32f4xx_hal.h"
#include "alert_control.h"
#include <rtdevice.h>
#include "board.h"
#include "envir.h"

int buzzer_force_on = 0;

#define ALERT_LED_RED_PIN 89
#define LIGHT_LED_GREEN_PIN 90
#define BUZZER_GPIO_PORT GPIOF
#define BUZZER_GPIO_PIN GPIO_PIN_8

volatile int led_manual_mode = 1;
volatile int buzzer_manual_mode = 1;
volatile int led_manual_state = 0;
volatile int buzzer_manual_state = 0;

static void light_led_write(rt_bool_t on)
{
    rt_pin_write(LIGHT_LED_GREEN_PIN, on ? PIN_LOW : PIN_HIGH);
}

static void buzzer_gpio_off(void)
{
    __HAL_RCC_GPIOF_CLK_ENABLE();
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = BUZZER_GPIO_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(BUZZER_GPIO_PORT, &GPIO_InitStruct);
    HAL_GPIO_WritePin(BUZZER_GPIO_PORT, BUZZER_GPIO_PIN, GPIO_PIN_RESET);
}

static void buzzer_gpio_on(void)
{
    __HAL_RCC_GPIOF_CLK_ENABLE();
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = BUZZER_GPIO_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(BUZZER_GPIO_PORT, &GPIO_InitStruct);
    HAL_GPIO_WritePin(BUZZER_GPIO_PORT, BUZZER_GPIO_PIN, GPIO_PIN_SET);
}

static void led_buzzer_control(void) {
    if (led_manual_mode) {//手动
        light_led_write(led_manual_state ? RT_TRUE : RT_FALSE);
    } else {//手动，绿灯根据光照
        if (g_light < 1.0f) {
            light_led_write(RT_FALSE);
        } else {
            light_led_write(RT_TRUE);
        }
    }
//自动，红灯湿度，无手动
    int humi_level = get_humi_alert_level(g_humidity);
    if (humi_level == 0) {
        rt_pin_write(ALERT_LED_RED_PIN, PIN_HIGH);
    } else if (humi_level == 1) {
        rt_pin_write(ALERT_LED_RED_PIN, PIN_LOW);
        rt_thread_mdelay(500);
        rt_pin_write(ALERT_LED_RED_PIN, PIN_HIGH);
        rt_thread_mdelay(500);
    } else if (humi_level == 2) {
        rt_pin_write(ALERT_LED_RED_PIN, PIN_LOW);
        rt_thread_mdelay(200);
        rt_pin_write(ALERT_LED_RED_PIN, PIN_HIGH);
        rt_thread_mdelay(200);
    } else {
        rt_pin_write(ALERT_LED_RED_PIN, PIN_LOW);
    }


    if (buzzer_manual_mode) {//手动，有源蜂鸣器
        if (buzzer_manual_state) {
            buzzer_gpio_on();
        } else {
            buzzer_gpio_off();
        }
    } else {//自动
        int temp_level = get_temp_alert_level(g_temperature);
        if (temp_level == 0) {
            buzzer_gpio_off();
        } else if (temp_level == 1) {
            buzzer_gpio_on();
            rt_thread_mdelay(500);
            buzzer_gpio_off();
            rt_thread_mdelay(500);
        } else if (temp_level == 2) {
            buzzer_gpio_on();
            rt_thread_mdelay(200);
            buzzer_gpio_off();
            rt_thread_mdelay(200);
        } else {
            buzzer_gpio_on();
        }
    }
}

void alert_control_thread_entry(void *parameter)
{
    while (1)
    {
        led_buzzer_control();
        rt_thread_mdelay(1000);
    }
}

void alert_control_set_light_manual(rt_bool_t on)
{
    led_manual_mode = 1;
    led_manual_state = on ? 1 : 0;
    light_led_write(on);
}

void alert_control_init(void)
{
    rt_pin_mode(ALERT_LED_RED_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(LIGHT_LED_GREEN_PIN, PIN_MODE_OUTPUT);
    rt_pin_write(ALERT_LED_RED_PIN, PIN_HIGH);
    light_led_write(RT_FALSE);
} 
