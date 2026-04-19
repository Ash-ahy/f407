#include "envir.h"
#include <rtdevice.h>
#include "ssd1306.h"
#include "ssd1306_fonts.h"
#include "adc.h"
#include "dma.h"
#include <stdio.h>
#include <math.h>
extern uint8_t g_temperature;
extern uint8_t g_humidity;
float g_light=1.1f;
#define ADC_BUFFER_SIZE 50
static int16_t adc_buffer[ADC_BUFFER_SIZE];
rt_bool_t g_screen_initialized;
static void adc_init(void)
{   MX_DMA_Init();
    MX_ADC3_Init();
    HAL_NVIC_DisableIRQ(DMA2_Stream0_IRQn);
    HAL_ADC_Start_DMA(&hadc3, (rt_uint32_t*)adc_buffer, ADC_BUFFER_SIZE);
    rt_kprintf("ADC DMA started\n");
}

static float adc_get_voltage(void)
{
    return adc_buffer[0] / 4095.0f * 3.3f;
}

int calc_env_score(int t, int h, float l) // 计算环境分数
{
    float tempScore = 100, humiScore = 100, lightScore = 100;
    if (t < 20) tempScore = 100 - (20 - t) * 10;
    else if (t > 30) tempScore = 100 - (t - 30) * 10;
    if (tempScore < 0) tempScore = 0;
    if (h < 40) humiScore = 100 - (40 - h) * 3.33f;
    else if (h > 70) humiScore = 100 - (h - 70) * 3.33f;
    if (humiScore < 0) humiScore = 0;
    if (l <= 1.0f) lightScore = 100;
    else if (l >= 2.5f) lightScore = 0;
    else lightScore = 100 - ((l - 1.0f) / 1.5f) * 100.0f;
    if (lightScore < 0) lightScore = 0;
    int envScore = (int)(tempScore * 0.4f + humiScore * 0.3f + lightScore * 0.3f + 0.5f);
    return envScore;
}

int get_humi_alert_level(int humi) {
    if (humi < 20 || humi > 50) return 3;
    if (humi < 30 || humi > 45) return 2;
    if (humi < 35 || humi > 40) return 1;
    return 0;
}
int get_temp_alert_level(int temp) {
    if (temp < 5 || temp > 25) return 3;
    if (temp < 10 || temp > 24) return 2;
    if (temp < 15 || temp > 23) return 1;
    return 0;
}




static void oled_show_env_and_weather(void)
{
    int envScore = calc_env_score(g_temperature, g_humidity, g_light);
// 如需调试环境评分，可在此处打印详细信息。
    char buf[20];
    ssd1306_Fill(Black);
    ssd1306_SetCursor(0, 0);
    ssd1306_WriteChinese(&ZH_Font_16x16[0], White);
    ssd1306_WriteChinese(&ZH_Font_16x16[2], White);
    ssd1306_SetCursor(32, 4);
    snprintf(buf, sizeof(buf), ":%d%%", g_temperature);
    ssd1306_WriteString(buf, Font_6x8, White);
    ssd1306_SetCursor(0, 16);
    ssd1306_WriteChinese(&ZH_Font_16x16[1], White);
    ssd1306_WriteChinese(&ZH_Font_16x16[2], White);
    ssd1306_SetCursor(32, 20);
    snprintf(buf, sizeof(buf), ":%d%%", g_humidity);
    ssd1306_WriteString(buf, Font_6x8, White);
    ssd1306_SetCursor(0, 32);
    ssd1306_WriteChinese(&ZH_Font_16x16[3], White);
    ssd1306_WriteChinese(&ZH_Font_16x16[4], White);
    ssd1306_SetCursor(32, 36);
    snprintf(buf, sizeof(buf), ":%.2fV", g_light);
    ssd1306_WriteString(buf, Font_6x8, White);
    ssd1306_SetCursor(0, 48);
    ssd1306_WriteChinese(&ZH_Font_16x16[11], White);
    ssd1306_WriteChinese(&ZH_Font_16x16[12], White);
    ssd1306_WriteChinese(&ZH_Font_16x16[13], White);
    ssd1306_WriteChinese(&ZH_Font_16x16[14], White);
    ssd1306_SetCursor(64, 52);
    snprintf(buf, sizeof(buf), ":%d", envScore);
    ssd1306_WriteString(buf, Font_6x8, White);
    ssd1306_UpdateScreen();
}

void env_display_thread_entry(void *parameter)
{
    rt_kprintf("Environment display thread started\n");
    
    // 启动 ADC DMA 采样
    adc_init();
    
    while (1)
    {
        float voltage = adc_get_voltage();
        g_light = roundf(voltage * 100.0f) / 100.0f;  // 保留两位小数
        rt_kprintf("ADC voltage: %.2f V\n", g_light);
       if(g_screen_initialized == RT_TRUE){
        // 仅在屏幕已初始化时刷新 OLED 内容
        oled_show_env_and_weather();
       }
       int envScore = calc_env_score(g_temperature, g_humidity, g_light);
       rt_kprintf("Environment: Temp=%dC, Humi=%d%%, Light=%.2fV, Score=%d\n",
                  g_temperature, g_humidity, g_light, envScore);
        rt_thread_mdelay(1000);
    }
}

//void env_monitor_init(void)
//{
//  ssd1306_Init();
//  return;
//}
