#include "SystemUtils.h"

volatile uint32_t msTicks = 0;

void SystemClock_Config_72MHz(void) {
    RCC->CR |= RCC_CR_HSEON;
    while (!(RCC->CR & RCC_CR_HSERDY));
    FLASH->ACR |= FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY_2;
    RCC->CFGR |= RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL9 | RCC_CFGR_PPRE1_DIV2;
    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY));
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL);
}

void SystemClock_Config_Tick() { 
    SysTick_Config(72000000 / 1000); 
}

// QUAN TRỌNG: SysTick_Handler vẫn phải giữ extern "C" để chip gọi được ngắt
extern "C" void SysTick_Handler(void) { 
    msTicks++; 
}

uint32_t millis() { 
    return msTicks; 
}

void DWT_Init(void) {
    if (!(CoreDebug->DEMCR & CoreDebug_DEMCR_TRCENA_Msk)) 
        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0; 
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

// ĐÃ SỬA: Bỏ "extern C", chỉ để void Delay_us như bình thường
void Delay_us(volatile uint32_t microseconds) {
    uint32_t start = DWT->CYCCNT; 
    microseconds *= 72;
    while ((DWT->CYCCNT - start) < microseconds);
}