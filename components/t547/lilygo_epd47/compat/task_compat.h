#pragma once
// Force-included into LilyGo-EPD47's epd_driver.c.
//
// For each of the 15 frames of a picture, epd_draw_image() creates two tasks with 8 KB of stack in internal RAM.
// It does not check the result, and then waits for both forever. When internal RAM is short, for example with
// Wi-Fi and Bluetooth, that hangs until the task watchdog restarts the chip. Run the functions on two permanent
// tasks instead.
//
// It also takes 96 KB of internal RAM at boot, for a 64 KB lookup table and a queue of 64 rows. Put the table in
// PSRAM, where the picture already is, and shorten the queue. Gate pulses are timed by hardware, so slower row
// data makes a refresh longer but does not change the drawing.

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#include <esp_heap_caps.h>

#include "panel_tasks.h"

static inline BaseType_t t547_task_create(TaskFunction_t function, void *argument, TaskHandle_t *handle,
                                          BaseType_t core) {
  *handle = NULL;
  panel_tasks_run(function, argument, core);
  return pdPASS;
}

// The driver's task functions end with an endless delay until they are deleted. Return to the worker instead.
static inline void t547_task_delay(TickType_t ticks) {
  if (ticks != portMAX_DELAY)
    vTaskDelay(ticks);
}

#define T547_QUEUE_ROWS 16

// The driver's only heap_caps_malloc() is the lookup table, its only xQueueCreate() the row queue
#define heap_caps_malloc(size, caps) heap_caps_malloc((size), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#undef xQueueCreate
#define xQueueCreate(length, item_size) xQueueGenericCreate(T547_QUEUE_ROWS, (item_size), queueQUEUE_TYPE_BASE)

#define xTaskCreatePinnedToCore(function, name, stack, argument, priority, handle, core) \
  t547_task_create((function), (argument), (handle), (core))
#define vTaskDelete(handle) ((void) (handle))
#define vTaskDelay(ticks) t547_task_delay(ticks)
