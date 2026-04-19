#include "stepper_motor.h"
#include <rtthread.h>
#include <rtdevice.h>

#define DBG_TAG "stepper_motor"
#define DBG_LVL DBG_LOG
#include <rtdbg.h>

/* 28BYJ-48 步进电机4相全步序列 */
static const rt_uint8_t full_step_sequence[4][4] = {
    {1, 0, 0, 0},  // 步骤 0 - A相
    {0, 1, 0, 0},  // 步骤 1 - B相  
    {0, 0, 1, 0},  // 步骤 2 - C相
    {0, 0, 0, 1}   // 步骤 3 - D相
};

/* 步进电机控制结构体 */
static stepper_motor_t stepper_motor = {
    .current_step = 0,
    .direction = 1,
    .speed = STEPPER_DEFAULT_SPEED,
    .is_running = 0
};

/* 设置步进电机引脚状态 */
static void stepper_motor_set_pins(rt_uint8_t in1, rt_uint8_t in2, rt_uint8_t in3, rt_uint8_t in4)
{
    rt_pin_write(STEPPER_IN1_PIN, in1);
    rt_pin_write(STEPPER_IN2_PIN, in2);
    rt_pin_write(STEPPER_IN3_PIN, in3);
    rt_pin_write(STEPPER_IN4_PIN, in4);
}

/* 步进电机初始化 */
int stepper_motor_init(void)
{
    /* 配置引脚为输出模式 */
    rt_pin_mode(STEPPER_IN1_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(STEPPER_IN2_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(STEPPER_IN3_PIN, PIN_MODE_OUTPUT);
    rt_pin_mode(STEPPER_IN4_PIN, PIN_MODE_OUTPUT);
    
    /* 初始状态：所有引脚为低电平 */
    stepper_motor_set_pins(0, 0, 0, 0);
    
    LOG_I("Stepper motor initialized successfully");
    LOG_I("IN1: PB2, IN2: PF12, IN3: PF14, IN4: PG0");
    
    return 0;
}

/* 执行单步 */
void stepper_motor_single_step(rt_uint8_t direction)
{
    if (direction == 1) {
        /* 顺时针 */
        stepper_motor.current_step++;
        if (stepper_motor.current_step >= 4) {
            stepper_motor.current_step = 0;
        }
    } else {
        /* 逆时针 */
        if (stepper_motor.current_step == 0) {
            stepper_motor.current_step = 3;
        } else {
            stepper_motor.current_step--;
        }
    }
    
    /* 设置引脚状态 */
    stepper_motor_set_pins(
        full_step_sequence[stepper_motor.current_step][0],
        full_step_sequence[stepper_motor.current_step][1],
        full_step_sequence[stepper_motor.current_step][2],
        full_step_sequence[stepper_motor.current_step][3]
    );
}

/* 步进指定步数 */
int stepper_motor_step(rt_uint16_t steps, rt_uint8_t direction)
{
    if (stepper_motor.is_running) {
        LOG_W("Stepper motor is already running");
        return -1;
    }
    
    stepper_motor.is_running = 1;
    stepper_motor.direction = direction;
    
    LOG_I("Stepper motor moving %d steps, direction: %s", 
          steps, direction ? "clockwise" : "counter-clockwise");//判断顺逆时针
    
    for (rt_uint16_t i = 0; i < steps; i++) {
        stepper_motor_single_step(direction);
        rt_thread_mdelay(stepper_motor.speed);
    }
    
    stepper_motor.is_running = 0;
    /* 释放保持力矩：动作结束后关闭所有相位，避免某相指示灯常亮/线圈长时间带电 */
    stepper_motor_set_pins(0, 0, 0, 0);
    LOG_I("Stepper motor movement completed");
    
    return 0;
}

/* 旋转指定角度 */
int stepper_motor_rotate(rt_uint16_t degrees, rt_uint8_t direction)
{
    rt_uint16_t steps = (degrees * STEPPER_STEPS_PER_REVOLUTION) / 360;
    return stepper_motor_step(steps, direction);
}



/* 停止步进电机 */
int stepper_motor_stop(void)
{
    stepper_motor.is_running = 0;
    stepper_motor_set_pins(0, 0, 0, 0);
    LOG_I("Stepper motor stopped");
    return 0;
}

/* 设置速度 */
int stepper_motor_set_speed(rt_uint16_t speed)
{
    if (speed < 1 || speed > 100) {
        LOG_E("Invalid speed: %d, range: 1-100ms", speed);
        return -1;
    }
    
    stepper_motor.speed = speed;
    LOG_I("Stepper motor speed set to %dms", speed);
    return 0;
}


/* 步进电机控制线程（空闲：仅保留线程，不再自动转动） */
void stepper_motor_thread_entry(void *parameter)
{
    LOG_I("Stepper motor thread started - Idle (MQTT controlled)");
    while (1)
    {
        rt_thread_mdelay(1000);
    }
}
