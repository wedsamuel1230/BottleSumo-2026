#pragma once
// One generic non-blocking byte queue; enough for control.cpp's command queue.
#include <stddef.h>
#include <string.h>
#include "FreeRTOS.h"

struct SimQueue {
  size_t item_size;
  size_t capacity;
  size_t head;
  size_t count;
  uint8_t *buf;
};

typedef SimQueue *QueueHandle_t;

inline QueueHandle_t xQueueCreate(UBaseType_t length, UBaseType_t item_size) {
  SimQueue *q = new SimQueue();
  q->item_size = item_size;
  q->capacity = length;
  q->head = 0;
  q->count = 0;
  q->buf = new uint8_t[size_t(length) * item_size]();
  return q;
}

inline BaseType_t xQueueSend(QueueHandle_t q, const void *item, TickType_t) {
  if (!q || q->count >= q->capacity) return pdFALSE;
  const size_t slot = (q->head + q->count) % q->capacity;
  memcpy(q->buf + slot * q->item_size, item, q->item_size);
  ++q->count;
  return pdTRUE;
}

inline BaseType_t xQueueReceive(QueueHandle_t q, void *item, TickType_t) {
  if (!q || q->count == 0) return pdFALSE;
  memcpy(item, q->buf + q->head * q->item_size, q->item_size);
  q->head = (q->head + 1) % q->capacity;
  --q->count;
  return pdTRUE;
}
