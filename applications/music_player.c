#include "music_player.h"
#include "tim.h"
#include "stm32f4xx_hal.h"
#include <stdint.h>
#define NOTE_E7 2637
#define NOTE_C7 2093
#define NOTE_G7 3136
#define NOTE_G6 1568
#define NOTE_E6 1319
#define NOTE_A6 1760
#define NOTE_B6 1976
#define NOTE_AS6 1865
#define NOTE_A7 3520
#define NOTE_F7 2794
#define NOTE_D7 2349
#define NOTE_B7 3951
#define NOTE_FS7 2960
#define NOTE_F6 1397
#define NOTE_C8 4186
#define NOTE_DS7 2489
#define REST 0

const uint16_t melody[] = {
  NOTE_E7, NOTE_E7, REST, NOTE_E7,
  REST, NOTE_C7, NOTE_E7, REST,
  NOTE_G7, REST, REST, REST,
  NOTE_G6, REST, REST, REST,

  NOTE_C7, REST, REST, NOTE_G6,
  REST, REST, NOTE_E6, REST,
  REST, NOTE_A6, REST, NOTE_B6,
  REST, NOTE_AS6, NOTE_A6, REST,

  NOTE_G6, NOTE_E7, NOTE_G7,
  NOTE_A7, REST, NOTE_F7, NOTE_G7,
  REST, NOTE_E7, REST, NOTE_C7,
  NOTE_D7, NOTE_B6, REST, REST,

  NOTE_C7, REST, REST, NOTE_G6,
  REST, REST, NOTE_E6, REST,
  REST, NOTE_A6, REST, NOTE_B6,
  REST, NOTE_AS6, NOTE_A6, REST,

  NOTE_G6, NOTE_E7, NOTE_G7,
  NOTE_A7, REST, NOTE_F7, NOTE_G7,
  REST, NOTE_E7, REST, NOTE_C7,
  NOTE_D7, NOTE_B6, REST, REST,

  NOTE_G7, NOTE_FS7, NOTE_F7, NOTE_DS7, NOTE_E7,
  REST, NOTE_G6, NOTE_A6, NOTE_C7,
  REST, NOTE_A6, NOTE_C7, NOTE_D7,
  REST, NOTE_G7, NOTE_FS7, NOTE_F7, NOTE_DS7, NOTE_E7,
  REST, NOTE_C8, REST, NOTE_C8, NOTE_C8
};

const uint16_t noteDurations[] = {
  150, 150, 150, 150,
  150, 150, 150, 150,
  150, 150, 150, 150,
  150, 150, 150, 150,

  150, 150, 150, 150,
  150, 150, 150, 150,
  150, 150, 150, 150,
  150, 150, 150, 150,

  100, 100, 100,
  100, 100, 100, 100,
  100, 100, 100, 100,
  100, 100, 100, 100,

  150, 150, 150, 150,
  150, 150, 150, 150,
  150, 150, 150, 150,
  150, 150, 150, 150,

  100, 100, 100,
  100, 100, 100, 100,
  100, 100, 100, 100,
  100, 100, 100, 100,

  100, 100, 100, 100, 100,
  100, 100, 100, 100,
  100, 100, 100, 100,
  100, 100, 100, 100, 100, 100,
  100, 100, 100, 100, 100
};

#define MELODY_LEN (sizeof(melody) / sizeof(melody[0]))

static void set_pwm_freq(uint16_t freq)
{
    uint32_t timer_clock = 72000000;
    uint16_t prescaler = (timer_clock / 1000000 ) - 1;
    uint16_t period = (1000000  / freq) - 1;
    htim3.Instance = TIM3;
    htim3.Init.Prescaler = prescaler;
    htim3.Init.Period = period;
    htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    HAL_TIM_PWM_Init(&htim3);
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, period / 2);
}

void music_player_thread_entry(void *parameter)
{
    while (1)
    {//调试时使用
//       for (int i = 0; i < MELODY_LEN; i++)
//       {
//           if (melody[i] == 0)
//           {
//               rt_thread_mdelay(noteDurations[i]);
//               continue;
//           }
//           set_pwm_freq(melody[i]);
//           rt_thread_mdelay(noteDurations[i] / 2);
//           __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 0);
//           rt_thread_mdelay(noteDurations[i] / 2);
//       }
        rt_thread_mdelay(1000);
    }
}

void music_player_init(void)
{
    MX_TIM3_Init();
}

void music_player_play_mario(void)
{
    for (int i = 0; i < MELODY_LEN; i++)
    {
        if (melody[i] == 0)
        {
            rt_thread_mdelay(noteDurations[i]);
            continue;
        }
        set_pwm_freq(melody[i]);
        rt_thread_mdelay(noteDurations[i] / 2);
        __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 0);
        rt_thread_mdelay(noteDurations[i] / 2);
    }
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 0);
} 
