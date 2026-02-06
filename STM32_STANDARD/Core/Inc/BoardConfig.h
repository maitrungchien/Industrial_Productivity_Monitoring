/* BoardConfig.h */
#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

#include "stm32f1xx.h"

namespace BoardConfig {
    // --- LED 7-SEGMENT DIMENSIONS (QUAN TRỌNG: Cần định nghĩa cái này trước) ---
    static constexpr uint8_t LED_ROWS   = 3;
    static constexpr uint8_t LED_DIGITS = 4;

    // --- I2C PINS ---
    static constexpr GPIO_TypeDef* I2C_PORT = GPIOB;
    static constexpr uint16_t      SCL_PIN  = 6;
    static constexpr uint16_t      SDA_PIN  = 7;

    // --- LED 7-SEGMENT PINS ---
    static constexpr GPIO_TypeDef* LED_PORT = GPIOC;
    static constexpr uint16_t      CK_PIN   = 10;
    static constexpr uint16_t      ST_PIN   = 11;
    static constexpr uint16_t      DT_PIN   = 12;
    static constexpr bool          LED_INVERT_STROBE = true;

    // --- LED RESOURCE ---
    static constexpr TIM_TypeDef* LED_TIM = TIM4;
    static constexpr DMA_Channel_TypeDef* LED_DMA = DMA1_Channel7;

    // --- FEEDBACK (LED & BUZZER) ---
    static constexpr GPIO_TypeDef* FB_LED_PORT  = GPIOB;
    static constexpr uint16_t      FB_LED_PIN   = 2;
    static constexpr bool          FB_LED_ACTIVE_HIGH = true;

    static constexpr GPIO_TypeDef* FB_BUZZ_PORT = GPIOD;
    static constexpr uint16_t      FB_BUZZ_PIN  = 2;
    static constexpr bool          FB_BUZZ_ACTIVE_HIGH = true;

    // --- INPUT BUTTONS ---
    static constexpr GPIO_TypeDef* BTN_PROD_PORT = GPIOB;
    static constexpr uint16_t      BTN_PROD_PIN  = 9;
    
    // --- MODBUS ---
    static constexpr GPIO_TypeDef* MODBUS_PORT = GPIOA;
    static constexpr uint16_t      MODBUS_DE_PIN  = 6;
    static constexpr USART_TypeDef* MB_USART    = USART3;
    static constexpr DMA_Channel_TypeDef* MB_DMA_TX = DMA1_Channel2;
    static constexpr DMA_Channel_TypeDef* MB_DMA_RX = DMA1_Channel3;
    static constexpr uint32_t      MB_BAUDRATE = 115200;
    static constexpr uint8_t       MB_SLAVE_ID = 1;

    // --- RF REMOTE INPUT PINS ---
    static constexpr GPIO_TypeDef* RF_D0_PORT = GPIOA;
    static constexpr uint16_t      RF_D0_PIN  = 0;
    static constexpr GPIO_TypeDef* RF_D1_PORT = GPIOB;
    static constexpr uint16_t      RF_D1_PIN  = 3;
    static constexpr GPIO_TypeDef* RF_D2_PORT = GPIOB;
    static constexpr uint16_t      RF_D2_PIN  = 4;
    static constexpr GPIO_TypeDef* RF_D3_PORT = GPIOB;
    static constexpr uint16_t      RF_D3_PIN  = 5;

    // --- DỮ LIỆU LED ---
    static const uint8_t LED_FONT[10] = { 
        0x77, 0x11, 0xB6, 0xB3, 0xD1, 0xE3, 0xE7, 0x31, 0xF7, 0xF3 
    };

    static const bool LED_FLIP_MAP[12] = {
        0, 0, 1, 0,  
        0, 0, 1, 0,  
        0, 0, 0, 0   
    };

    // --- INIT FUNCTION ---
    inline void initGPIOClock() {
        RCC->APB2ENR |= RCC_APB2ENR_AFIOEN | RCC_APB2ENR_IOPAEN | 
                        RCC_APB2ENR_IOPBEN | RCC_APB2ENR_IOPCEN | RCC_APB2ENR_IOPDEN;
        AFIO->MAPR = (AFIO->MAPR & ~AFIO_MAPR_SWJ_CFG) | AFIO_MAPR_SWJ_CFG_JTAGDISABLE;
    }
}

#endif // BOARD_CONFIG_H