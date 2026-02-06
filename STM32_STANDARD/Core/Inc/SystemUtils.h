#ifndef SYSTEM_UTILS_H
#define SYSTEM_UTILS_H

#include "stm32f1xx.h"

// Khai báo các hàm hệ thống để các file khác gọi được
void SystemClock_Config_72MHz(void);
void SystemClock_Config_Tick(void);
void DWT_Init(void);
uint32_t millis(void);

// Hàm Delay dùng cho SoftI2C
void Delay_us(volatile uint32_t microseconds);

#endif