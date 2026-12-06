#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdint.h>

#define SCH_MAX_TASKS 40U
#define SCH_TICK_MS 10U
#define NO_TASK_ID 0U

void SCH_Init(void);
uint32_t SCH_Add_Task(void (*callback)(void), uint32_t delay, uint32_t period);
uint8_t SCH_Delete_Task(uint32_t id);
void SCH_Update(void);
void SCH_Dispatch_Tasks(void);
uint32_t SCH_Now(void);

#endif
