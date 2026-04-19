#include <rtthread.h>
#include <rtdevice.h>
#include <finsh.h>
#include "ssd1306.h"
#include "drv_common.h"
#include "relay_ctrl.h"
#include "mqttclient.h"

/* 浣跨敤 PC2 鎺у埗缁х數鍣?*/
#define RELAY_PIN GET_PIN(C, 2)

/* 鐩爣鐘舵€侊細RT_TRUE=鎵撳紑(浣庣數骞?锛孯T_FALSE=鍏抽棴(楂樼數骞? */
static volatile rt_bool_t s_target_on = RT_FALSE;
static volatile rt_bool_t s_current_on = RT_FALSE;
extern rt_bool_t g_screen_initialized=RT_FALSE;
void relay_set_target(rt_bool_t on) { s_target_on = on; }
rt_bool_t relay_get_target(void) { return s_target_on; }

/* 澶栭儴MQTT瀹㈡埛绔紩鐢?- 闇€瑕佸湪test.c涓畾涔?*/
extern mqtt_client_t *g_mqtt_client;

/* 鍙戦€佸睆骞曠姸鎬佸埌MQTT */
void publish_screen_status(rt_bool_t on)
{
    if (g_mqtt_client == NULL) {
        rt_kprintf("MQTT client not ready, cannot report screen state\n");
        return;
    }
    
    mqtt_message_t msg;
    memset(&msg, 0, sizeof(msg));
    char payload[64];
    const char *state = on ? "on" : "off";
    snprintf(payload, sizeof(payload), "{\"result\":\"%s\",\"state\":\"%s\"}", state, state);
    msg.qos = QOS0;
    msg.payload = payload;
    msg.payloadlen = strlen(payload);
    
    mqtt_publish(g_mqtt_client, "rtt-screen-result123", &msg);
    rt_kprintf("Screen state reported from terminal: %s\n", state);
}

 void relay_apply(rt_bool_t on)
{
    rt_pin_write(RELAY_PIN, on ? PIN_LOW : PIN_HIGH);//true鏃朵綆鐢靛钩琛旈搧鍚稿悎
    s_current_on = on;
    if (on)
    {
        /* 涓婄數鍚庡垵濮嬪寲SSD1306锛岀‘淇濋殢鏃惰兘鐐逛寒 */
        if(on==RT_TRUE)
        {
            rt_thread_mdelay(50);
            g_screen_initialized=RT_TRUE;
            ssd1306_Init();
        }
    }
    if (!on) {
        g_screen_initialized=RT_FALSE;
    }
    
    /* 鐘舵€佹敼鍙樻椂鍙戦€丮QTT鐘舵€佹洿鏂?*/
    publish_screen_status(on);
}



 void relay_apply2(rt_bool_t on)
{
    rt_pin_write(RELAY_PIN, on ? PIN_LOW : PIN_HIGH);
    s_current_on = on;
    s_target_on = on;
    if (on)
    {
        /* 涓婄數鍚庡垵濮嬪寲SSD1306锛岀‘淇濋殢鏃惰兘鐐逛寒 */
            rt_thread_mdelay(50);
            g_screen_initialized=RT_TRUE;
            ssd1306_Init();

    }
    if (!on) {
        g_screen_initialized=RT_FALSE;
    }

    /* 鐘舵€佹敼鍙樻椂鍙戦€丮QTT鐘舵€佹洿鏂?*/
    publish_screen_status(on);
}

void relay_thread_entry(void *parameter)
{
    /* GPIO 鍒濆鍖栵細鎺ㄦ尳杈撳嚭锛岄粯璁ゅ叧(浣庣數骞? */
    rt_pin_mode(RELAY_PIN, PIN_MODE_OUTPUT);
    rt_pin_write(RELAY_PIN, PIN_HIGH);
    s_current_on = RT_FALSE;

    while (1)
    {
        if (s_current_on != s_target_on)
        {
            relay_apply(s_target_on);
        }
        rt_thread_mdelay(50);
    }
}

/* MSH 鍛戒护锛歳elay on|off|toggle|state */
static void relay_cmd(int argc, char **argv)
{
    if (argc < 2)
    {
        rt_kprintf("Usage: relay on|off|toggle|state\n");
        return;
    }
    if (!rt_strcmp(argv[1], "on"))       relay_set_target(RT_TRUE);
    else if (!rt_strcmp(argv[1], "off"))  relay_set_target(RT_FALSE);
    else if (!rt_strcmp(argv[1], "toggle")) relay_set_target(!relay_get_target());
    else if (!rt_strcmp(argv[1], "state")) rt_kprintf("relay_target=%d\n", relay_get_target());
    else rt_kprintf("Usage: relay on|off|toggle|state\n");
}
MSH_CMD_EXPORT_ALIAS(relay_cmd, relay, control relay (PC2) and SSD1306);


