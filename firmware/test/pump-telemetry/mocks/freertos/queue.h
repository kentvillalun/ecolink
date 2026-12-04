#pragma once

#include "FreeRTOS.h"

QueueHandle_t xQueueCreate(unsigned length, unsigned itemSize);
int xQueueReceive(QueueHandle_t queue, void* item, unsigned timeout);
int xQueueOverwrite(QueueHandle_t queue, const void* item);
void vQueueDelete(QueueHandle_t queue);
