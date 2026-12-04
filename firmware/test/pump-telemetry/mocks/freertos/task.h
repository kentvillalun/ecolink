#pragma once

int xTaskCreatePinnedToCore(void (*entry)(void*), const char* name, unsigned stackSize,
                          void* argument, int priority, void* handle, int core);
