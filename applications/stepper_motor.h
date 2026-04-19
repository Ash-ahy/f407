#ifndef __STEPPER_MOTOR_H__
#define __STEPPER_MOTOR_H__

#include <rtthread.h>
#include <rtdevice.h>
#include <drv_common.h>
#include <board.h>

/* 步进电机引脚定义 */
#define STEPPER_IN1_PIN    18   // PB2 (16*1 + 2)
#define STEPPER_IN2_PIN    92   // PF12 (16*5 + 12)
#define STEPPER_IN3_PIN    94   // PF14 (16*5 + 14)
#define STEPPER_IN4_PIN    96   // PG0 (16*6 + 0)

/* 步进电机参数 */
#define STEPPER_STEPS_PER_REVOLUTION  512   // 28BYJ-48 每圈步数 (4相全步模式)
#define STEPPER_DEFAULT_SPEED         4     // 默认速度 (ms延迟)

/* 步进电机控制结构体 */
typedef struct {
    rt_uint8_t current_step;     // 当前步数
    rt_uint8_t direction;        // 方向: 0-逆时针, 1-顺时针
    rt_uint16_t speed;           // 速度 (ms延迟)
    rt_uint8_t is_running;       // 运行状态
} stepper_motor_t;

/* 步进电机控制函数 */
int stepper_motor_init(void);
int stepper_motor_step(rt_uint16_t steps, rt_uint8_t direction);
int stepper_motor_rotate(rt_uint16_t degrees, rt_uint8_t direction);
int stepper_motor_stop(void);
int stepper_motor_set_speed(rt_uint16_t speed);
int stepper_motor_test(void);
void stepper_motor_single_step(rt_uint8_t direction);

/* 步进电机线程函数 */
void stepper_motor_thread_entry(void *parameter);

#endif /* __STEPPER_MOTOR_H__ */
