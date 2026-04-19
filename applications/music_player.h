#ifndef MUSIC_PLAYER_H
#define MUSIC_PLAYER_H

#include <rtthread.h>

void music_player_init(void);
void music_player_thread_entry(void *parameter);
void music_player_play_mario(void);
void publish_screen_status(rt_bool_t on);
#endif // MUSIC_PLAYER_H 
