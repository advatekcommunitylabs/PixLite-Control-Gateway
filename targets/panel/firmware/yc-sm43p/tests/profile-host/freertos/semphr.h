#pragma once
typedef int *SemaphoreHandle_t;
SemaphoreHandle_t xSemaphoreCreateMutex(void);
#ifdef PANEL_SERVICES_STORE_HOST
int xSemaphoreTake(SemaphoreHandle_t lock, int timeout);
#else
void xSemaphoreTake(SemaphoreHandle_t lock, int timeout);
#endif
void xSemaphoreGive(SemaphoreHandle_t lock);
