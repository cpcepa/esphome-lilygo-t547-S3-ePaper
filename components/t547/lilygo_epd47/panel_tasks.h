#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#ifdef __cplusplus
extern "C" {
#endif

/// Start the two worker tasks, one per core. Their stacks are static, so this cannot run out of memory.
void panel_tasks_start(void);

/// Run a function once on the worker of a core. The worker's previous function must have signalled its end.
void panel_tasks_run(TaskFunction_t function, void *argument, BaseType_t core);

#ifdef __cplusplus
}
#endif
