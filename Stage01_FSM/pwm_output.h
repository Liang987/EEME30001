#ifndef PWM_OUTPUT_H
#define PWM_OUTPUT_H

#include <stdint.h>

void pwmOutputInit(void);
void pwmOutputEnable(uint16_t dutyPermille);
void pwmOutputSetDutyPermille(uint16_t dutyPermille);
void pwmOutputDisable(void);

#endif
