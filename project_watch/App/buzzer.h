#ifndef BUZZER_H
#define BUZZER_H

/*
 * buzzer(i am using led here) on PA6 (D12).
 */
void buzzer_init(void);
void buzzer_ring_start(void);    //0.5 s on / 0.5 s off for 60 s
void buzzer_ring_stop(void);

#endif
