#include "panel_tasks.h"

#include <stddef.h>
#include <stdint.h>

// The driver's functions keep one 480 byte row on the stack and call little else
#define STACK_BYTES 4096
#define PRIORITY 10

typedef struct {
  TaskFunction_t function;
  void *argument;
} job_t;

static StackType_t stacks[2][STACK_BYTES / sizeof(StackType_t)];
static StaticTask_t tasks[2];
static StaticQueue_t queues[2];
static uint8_t queue_storage[2][sizeof(job_t)];
static QueueHandle_t jobs[2];

static void worker(void *queue) {
  job_t job;
  while (true) {
    if (xQueueReceive((QueueHandle_t) queue, &job, portMAX_DELAY) == pdTRUE)
      job.function(job.argument);
  }
}

void panel_tasks_start(void) {
  if (jobs[0] != NULL)
    return;
  for (int core = 0; core < 2; core++) {
    jobs[core] = xQueueCreateStatic(1, sizeof(job_t), queue_storage[core], &queues[core]);
    xTaskCreateStaticPinnedToCore(worker, core == 0 ? "epd_data" : "epd_render", STACK_BYTES, jobs[core], PRIORITY,
                                  stacks[core], &tasks[core], core);
  }
}

void panel_tasks_run(TaskFunction_t function, void *argument, BaseType_t core) {
  const job_t job = {.function = function, .argument = argument};
  xQueueSend(jobs[core], &job, portMAX_DELAY);
}
