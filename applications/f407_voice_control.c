#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <board.h>
#include <rtdevice.h>
#include <rtthread.h>

#include "alert_control.h"
#include "relay_ctrl.h"
#include "stepper_motor.h"
#include "f407_voice_control.h"

#define VOICE_UART_LINE_MAX 128
#define DEFAULT_MOTOR_STEPS STEPPER_STEPS_PER_REVOLUTION
#define DEFAULT_AC_STEPS 500
#define LIGHT_LED_GREEN_PIN 90

static rt_device_t s_voice_uart = RT_NULL;
static struct rt_semaphore s_voice_uart_rx_sem;

static rt_err_t voice_uart_rx_indicate(rt_device_t dev, rt_size_t size)
{
    RT_UNUSED(dev);
    RT_UNUSED(size);
    rt_sem_release(&s_voice_uart_rx_sem);
    return RT_EOK;
}

static void voice_uart_send_line(const char *line)
{
    if (s_voice_uart == RT_NULL || line == RT_NULL) {
        return;
    }

    rt_device_write(s_voice_uart, 0, line, strlen(line));
    rt_device_write(s_voice_uart, 0, "\r\n", 2);
}

static rt_bool_t voice_token_equals(const char *a, const char *b)
{
    return a != RT_NULL && b != RT_NULL && rt_strcasecmp(a, b) == 0;
}

static rt_bool_t voice_parse_bool(const char *text, rt_bool_t *value_out)
{
    if (text == RT_NULL || value_out == RT_NULL) {
        return RT_FALSE;
    }

    if (voice_token_equals(text, "on") ||
        voice_token_equals(text, "open") ||
        voice_token_equals(text, "start") ||
        voice_token_equals(text, "1") ||
        voice_token_equals(text, "true")) {
        *value_out = RT_TRUE;
        return RT_TRUE;
    }

    if (voice_token_equals(text, "off") ||
        voice_token_equals(text, "close") ||
        voice_token_equals(text, "stop") ||
        voice_token_equals(text, "0") ||
        voice_token_equals(text, "false")) {
        *value_out = RT_FALSE;
        return RT_TRUE;
    }

    return RT_FALSE;
}

static void voice_trim_token(char *text)
{
    char *start = text;
    char *end = RT_NULL;

    if (text == RT_NULL || text[0] == '\0') {
        return;
    }

    while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n' || *start == '$') {
        start++;
    }

    if (start != text) {
        memmove(text, start, strlen(start) + 1);
    }

    end = text + strlen(text);
    while (end > text) {
        char ch = *(end - 1);
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
            *(end - 1) = '\0';
            end--;
        } else {
            break;
        }
    }
}

static void voice_upper(char *text)
{
    while (text && *text) {
        if (*text >= 'a' && *text <= 'z') {
            *text = (char)(*text - 'a' + 'A');
        }
        text++;
    }
}

static rt_bool_t voice_contains(const char *text, const char *token)
{
    if (text == RT_NULL || token == RT_NULL) {
        return RT_FALSE;
    }

    return strstr(text, token) != RT_NULL ? RT_TRUE : RT_FALSE;
}

static void voice_send_ack(const char *cmd, const char *target, rt_bool_t ok, const char *message)
{
    char response[VOICE_UART_LINE_MAX];

    rt_snprintf(
        response,
        sizeof(response),
        "ack cmd=%s target=%s ok=%d msg=%s",
        cmd != RT_NULL ? cmd : "-",
        target != RT_NULL && target[0] != '\0' ? target : "-",
        ok ? 1 : 0,
        message != RT_NULL ? message : "-");
    voice_uart_send_line(response);
}

static void voice_apply_led(rt_bool_t on)
{
    led_manual_mode = 1;
    led_manual_state = on ? 1 : 0;
    rt_pin_write(LIGHT_LED_GREEN_PIN, on ? PIN_HIGH : PIN_LOW);
    rt_kprintf("voice led -> %s\n", on ? "on" : "off");
}

static rt_bool_t voice_is_counter_clockwise(const char *target, const char *state)
{
    return voice_token_equals(target, "ccw") ||
           voice_token_equals(target, "reverse") ||
           voice_token_equals(state, "ccw") ||
           voice_token_equals(state, "reverse");
}

static int voice_apply_ac(rt_bool_t turn_on, rt_uint16_t steps)
{
    rt_uint16_t actual_steps = steps > 0 ? steps : DEFAULT_AC_STEPS;
    rt_uint8_t direction = turn_on ? 1 : 0;

    return stepper_motor_step(actual_steps, direction);
}

static rt_bool_t voice_parse_legacy_line(
    const char *line,
    char *cmd_out,
    size_t cmd_out_size,
    char *state_out,
    size_t state_out_size)
{
    char normalized[VOICE_UART_LINE_MAX];

    if (line == RT_NULL || cmd_out == RT_NULL || state_out == RT_NULL) {
        return RT_FALSE;
    }

    rt_strncpy(normalized, line, sizeof(normalized) - 1);
    normalized[sizeof(normalized) - 1] = '\0';
    voice_trim_token(normalized);
    voice_upper(normalized);

    if (normalized[0] == '\0') {
        return RT_FALSE;
    }

    if (voice_contains(normalized, "LED_ON") ||
        voice_contains(normalized, "LIGHT_ON") ||
        voice_contains(normalized, "TURN_ON") ||
        voice_contains(normalized, "OPEN_LIGHT") ||
        voice_contains(normalized, "OPEN LED") ||
        voice_contains(normalized, "KAIDENG")) {
        rt_strncpy(cmd_out, "led", cmd_out_size - 1);
        rt_strncpy(state_out, "on", state_out_size - 1);
        return RT_TRUE;
    }

    if (voice_contains(normalized, "LED_OFF") ||
        voice_contains(normalized, "LIGHT_OFF") ||
        voice_contains(normalized, "TURN_OFF") ||
        voice_contains(normalized, "CLOSE_LIGHT") ||
        voice_contains(normalized, "CLOSE LED") ||
        voice_contains(normalized, "GUANDENG")) {
        rt_strncpy(cmd_out, "led", cmd_out_size - 1);
        rt_strncpy(state_out, "off", state_out_size - 1);
        return RT_TRUE;
    }

    if (voice_contains(normalized, "AC_ON") ||
        voice_contains(normalized, "AIR_ON") ||
        voice_contains(normalized, "AIRCON_ON") ||
        voice_contains(normalized, "OPEN_AC") ||
        voice_contains(normalized, "OPEN_AIR") ||
        voice_contains(normalized, "OPEN_AIRCON") ||
        voice_contains(normalized, "TURN_ON_AC") ||
        voice_contains(normalized, "TURN_ON_AIR") ||
        voice_contains(normalized, "TURN_ON_AIRCON")) {
        rt_strncpy(cmd_out, "ac", cmd_out_size - 1);
        rt_strncpy(state_out, "on", state_out_size - 1);
        return RT_TRUE;
    }

    if (voice_contains(normalized, "AC_OFF") ||
        voice_contains(normalized, "AIR_OFF") ||
        voice_contains(normalized, "AIRCON_OFF") ||
        voice_contains(normalized, "CLOSE_AC") ||
        voice_contains(normalized, "CLOSE_AIR") ||
        voice_contains(normalized, "CLOSE_AIRCON") ||
        voice_contains(normalized, "TURN_OFF_AC") ||
        voice_contains(normalized, "TURN_OFF_AIR") ||
        voice_contains(normalized, "TURN_OFF_AIRCON")) {
        rt_strncpy(cmd_out, "ac", cmd_out_size - 1);
        rt_strncpy(state_out, "off", state_out_size - 1);
        return RT_TRUE;
    }

    return RT_FALSE;
}

static void voice_dispatch_command(
    const char *cmd,
    const char *target,
    const char *state,
    rt_bool_t has_value,
    int value)
{
    rt_bool_t state_bool = RT_FALSE;

    if (cmd == RT_NULL || cmd[0] == '\0') {
        voice_send_ack("-", target, RT_FALSE, "missing_cmd");
        return;
    }

    if (voice_token_equals(cmd, "light")) {
        if (!voice_parse_bool(state, &state_bool)) {
            voice_send_ack(cmd, target, RT_FALSE, "invalid_state");
            return;
        }
        voice_apply_led(state_bool);
        relay_set_target(state_bool);
        voice_send_ack(cmd, target, RT_TRUE, state_bool ? "on" : "off");
        return;
    }

    if (voice_token_equals(cmd, "led")) {
        if (!voice_parse_bool(state, &state_bool)) {
            voice_send_ack(cmd, target, RT_FALSE, "invalid_state");
            return;
        }
        voice_apply_led(state_bool);
        voice_send_ack(cmd, target, RT_TRUE, state_bool ? "on" : "off");
        return;
    }

    if (voice_token_equals(cmd, "relay") || voice_token_equals(cmd, "screen")) {
        if (!voice_parse_bool(state, &state_bool)) {
            voice_send_ack(cmd, target, RT_FALSE, "invalid_state");
            return;
        }
        relay_set_target(state_bool);
        voice_send_ack(cmd, target, RT_TRUE, state_bool ? "on" : "off");
        return;
    }

    if (voice_token_equals(cmd, "motor_speed")) {
        if (!has_value || stepper_motor_set_speed((rt_uint16_t)value) != 0) {
            voice_send_ack(cmd, target, RT_FALSE, "invalid_value");
            return;
        }
        voice_send_ack(cmd, target, RT_TRUE, "speed_set");
        return;
    }

    if (voice_token_equals(cmd, "motor_rotate")) {
        rt_uint16_t degrees = has_value && value > 0 ? (rt_uint16_t)value : 360;
        rt_uint8_t direction = voice_is_counter_clockwise(target, state) ? 0 : 1;
        if (stepper_motor_rotate(degrees, direction) != 0) {
            voice_send_ack(cmd, target, RT_FALSE, "busy");
            return;
        }
        voice_send_ack(cmd, target, RT_TRUE, "rotated");
        return;
    }

    if (voice_token_equals(cmd, "motor_step")) {
        rt_uint16_t steps = has_value && value > 0 ? (rt_uint16_t)value : DEFAULT_MOTOR_STEPS;
        rt_uint8_t direction = voice_is_counter_clockwise(target, state) ? 0 : 1;
        if (stepper_motor_step(steps, direction) != 0) {
            voice_send_ack(cmd, target, RT_FALSE, "busy");
            return;
        }
        voice_send_ack(cmd, target, RT_TRUE, "stepped");
        return;
    }

    if (voice_token_equals(cmd, "ac") ||
        voice_token_equals(cmd, "air") ||
        voice_token_equals(cmd, "aircon") ||
        voice_token_equals(cmd, "air_conditioner")) {
        if (!voice_parse_bool(state, &state_bool)) {
            voice_send_ack(cmd, target, RT_FALSE, "invalid_state");
            return;
        }

        if (voice_apply_ac(state_bool, has_value && value > 0 ? (rt_uint16_t)value : DEFAULT_AC_STEPS) != 0) {
            voice_send_ack(cmd, target, RT_FALSE, "busy");
            return;
        }

        voice_send_ack(cmd, target, RT_TRUE, state_bool ? "ac_on" : "ac_off");
        return;
    }

    if (voice_token_equals(cmd, "motor")) {
        if (voice_token_equals(state, "off") || voice_token_equals(state, "stop")) {
            stepper_motor_stop();
            voice_send_ack(cmd, target, RT_TRUE, "stopped");
            return;
        }

        if (state[0] == '\0' || voice_token_equals(state, "on") || voice_token_equals(state, "start")) {
            rt_uint16_t steps = has_value && value > 0 ? (rt_uint16_t)value : DEFAULT_MOTOR_STEPS;
            rt_uint8_t direction = voice_is_counter_clockwise(target, state) ? 0 : 1;
            if (stepper_motor_step(steps, direction) != 0) {
                voice_send_ack(cmd, target, RT_FALSE, "busy");
                return;
            }
            voice_send_ack(cmd, target, RT_TRUE, "started");
            return;
        }

        voice_send_ack(cmd, target, RT_FALSE, "invalid_state");
        return;
    }

    voice_send_ack(cmd, target, RT_FALSE, "unknown_cmd");
}

static void voice_handle_command_line(char *line)
{
    char *token = RT_NULL;
    char *next_token = RT_NULL;
    char cmd[32] = {0};
    char target[32] = {0};
    char state[16] = {0};
    char legacy_line[VOICE_UART_LINE_MAX];
    int value = 0;
    rt_bool_t has_value = RT_FALSE;

    if (line == RT_NULL) {
        return;
    }

    rt_strncpy(legacy_line, line, sizeof(legacy_line) - 1);
    legacy_line[sizeof(legacy_line) - 1] = '\0';
    voice_trim_token(legacy_line);

    voice_trim_token(line);
    if (line[0] == '\0') {
        return;
    }

    if (strchr(line, '=') == RT_NULL) {
        if (voice_parse_legacy_line(legacy_line, cmd, sizeof(cmd), state, sizeof(state))) {
            voice_dispatch_command(cmd, target, state, has_value, value);
            return;
        }

        rt_kprintf("voice cmd unsupported: %s\n", legacy_line);
        voice_send_ack("-", "-", RT_FALSE, "unknown_cmd");
        return;
    }

    token = strtok_r(line, ";", &next_token);
    while (token != RT_NULL) {
        char *equal = strchr(token, '=');
        if (equal != RT_NULL) {
            char *key = token;
            char *val = equal + 1;

            *equal = '\0';
            voice_trim_token(key);
            voice_trim_token(val);

            if (voice_token_equals(key, "cmd")) {
                rt_strncpy(cmd, val, sizeof(cmd) - 1);
            } else if (voice_token_equals(key, "target")) {
                rt_strncpy(target, val, sizeof(target) - 1);
            } else if (voice_token_equals(key, "state")) {
                rt_strncpy(state, val, sizeof(state) - 1);
            } else if (voice_token_equals(key, "value")) {
                value = atoi(val);
                has_value = RT_TRUE;
            }
        }

        token = strtok_r(RT_NULL, ";", &next_token);
    }

    if (cmd[0] == '\0' &&
        voice_parse_legacy_line(legacy_line, cmd, sizeof(cmd), state, sizeof(state))) {
        voice_dispatch_command(cmd, target, state, has_value, value);
        return;
    }

    voice_dispatch_command(cmd, target, state, has_value, value);
}

static void voice_uart_thread_entry(void *parameter)
{
    char line[VOICE_UART_LINE_MAX];
    rt_size_t line_len = 0;
    char ch = 0;

    RT_UNUSED(parameter);

    while (1) {
        if (rt_sem_take(&s_voice_uart_rx_sem, RT_WAITING_FOREVER) != RT_EOK) {
            continue;
        }

        while (rt_device_read(s_voice_uart, 0, &ch, 1) == 1) {
            if (ch == '\r') {
                continue;
            }

            if (ch == '\n') {
                line[line_len] = '\0';
                if (line_len > 0) {
                    rt_kprintf("voice uart rx: %s\n", line);
                    voice_handle_command_line(line);
                }
                line_len = 0;
                continue;
            }

            if (line_len + 1 >= sizeof(line)) {
                line[line_len] = '\0';
                rt_kprintf("voice uart line too long: %s\n", line);
                line_len = 0;
                continue;
            }

            line[line_len++] = ch;
        }
    }
}

int voice_control_init(const char *uart_name, rt_uint32_t stack_size, rt_uint8_t priority, rt_uint32_t tick)
{
    rt_thread_t tid = RT_NULL;
    char boot_ack[VOICE_UART_LINE_MAX];

    if (uart_name == RT_NULL || uart_name[0] == '\0') {
        return -RT_ERROR;
    }

    s_voice_uart = rt_device_find(uart_name);
    if (s_voice_uart == RT_NULL) {
        rt_kprintf("voice uart not found: %s\n", uart_name);
        return -RT_ERROR;
    }

    rt_sem_init(&s_voice_uart_rx_sem, "v_uart_rx", 0, RT_IPC_FLAG_FIFO);

    if (rt_device_open(s_voice_uart, RT_DEVICE_OFLAG_RDWR | RT_DEVICE_FLAG_INT_RX | RT_DEVICE_FLAG_STREAM) != RT_EOK) {
        rt_kprintf("voice uart open failed: %s\n", uart_name);
        return -RT_ERROR;
    }

    rt_device_set_rx_indicate(s_voice_uart, voice_uart_rx_indicate);

    tid = rt_thread_create("voice_uart", voice_uart_thread_entry, RT_NULL, stack_size, priority, tick);
    if (tid == RT_NULL) {
        rt_kprintf("ERROR: failed to create voice uart thread\n");
        return -RT_ERROR;
    }

    rt_thread_startup(tid);
    rt_snprintf(boot_ack, sizeof(boot_ack), "ack cmd=boot target=%s ok=1 msg=ready", uart_name);
    voice_uart_send_line(boot_ack);
    rt_kprintf("voice uart ready on %s\n", uart_name);
    return RT_EOK;
}
