#include "scheduler.h"
#include "main.h"

#include <stddef.h>

typedef struct Task {
    void (*callback)(void);
    uint64_t deadline;
    uint32_t period;
    uint32_t generation;
    struct Task *next;
} Task;

_Static_assert(SCH_MAX_TASKS <= 63U, "Task ID slot field is six bits");

static Task slots[SCH_MAX_TASKS];
static Task *first;
static volatile uint64_t ticks;

static uint32_t lock_scheduler(void)
{
    uint32_t saved = __get_PRIMASK();
    __disable_irq();
    return saved;
}

static void insert_task(Task *task)
{
    Task **link = &first;
    while (*link != NULL && (*link)->deadline <= task->deadline) {
        link = &(*link)->next;
    }
    task->next = *link;
    *link = task;
}

void SCH_Init(void)
{
    uint32_t saved = lock_scheduler();
    first = NULL;
    ticks = 0;
    for (unsigned i = 0; i < SCH_MAX_TASKS; ++i) {
        slots[i] = (Task){0};
    }
    __set_PRIMASK(saved);
}

uint32_t SCH_Add_Task(void (*callback)(void), uint32_t delay, uint32_t period)
{
    if (callback == NULL) {
        return NO_TASK_ID;
    }

    uint32_t saved = lock_scheduler();
    uint32_t id = NO_TASK_ID;
    for (unsigned i = 0; i < SCH_MAX_TASKS; ++i) {
        Task *task = &slots[i];
        if (task->callback == NULL) {
            /* Six low bits encode the slot; the upper bits change on reuse. */
            ++task->generation;
            id = (task->generation << 6) | (i + 1U);
            task->callback = callback;
            task->deadline = ticks + delay;
            task->period = period;
            insert_task(task);
            break;
        }
    }
    __set_PRIMASK(saved);
    return id;
}

uint8_t SCH_Delete_Task(uint32_t id)
{
    uint32_t slot_number = id & 0x3FU;
    if (slot_number == 0U || slot_number > SCH_MAX_TASKS) {
        return 0;
    }

    uint32_t saved = lock_scheduler();
    Task *target = &slots[slot_number - 1U];
    uint8_t found = target->callback != NULL && (target->generation << 6) == (id & ~0x3FU);
    if (found) {
        Task **link = &first;
        while (*link != target) {
            link = &(*link)->next;
        }
        *link = target->next;
        target->callback = NULL;
    }
    __set_PRIMASK(saved);
    return found;
}

/* TIM2 only advances the clock. Queue maintenance stays in the foreground. */
void SCH_Update(void)
{
    ++ticks;
}

uint32_t SCH_Now(void)
{
    uint32_t saved = lock_scheduler();
    uint32_t now = (uint32_t)ticks;
    __set_PRIMASK(saved);
    return now;
}

void SCH_Dispatch_Tasks(void)
{
    for (;;) {
        uint32_t saved = lock_scheduler();
        uint64_t now = ticks;
        Task *task = first;
        if (task == NULL || task->deadline > now) {
            __set_PRIMASK(saved);
            return;
        }

        void (*callback)(void) = task->callback;
        first = task->next;
        if (task->period != 0U) {
            task->deadline = now + task->period;
            insert_task(task);
        } else {
            task->callback = NULL;
        }
        __set_PRIMASK(saved);
        callback();
    }
}
