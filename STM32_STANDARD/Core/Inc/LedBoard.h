/* LedBoard.h */
#ifndef LED_BOARD_H
#define LED_BOARD_H

#include "stm32f1xx.h"
#include "GpioPin.h"
#include "BoardConfig.h" 

class LedBoard {
public:
    static constexpr uint8_t BLANK = 0x00;
    static constexpr uint8_t DOT   = 0x08;
    
    static constexpr uint16_t TOTAL_BITS = BoardConfig::LED_ROWS * BoardConfig::LED_DIGITS * 8;
    static constexpr uint16_t DMA_BUF_SIZE = TOTAL_BITS * 2;

    // Constructor: Nhận thêm invertStrobe
    LedBoard(GpioPin pCk, GpioPin pSt, GpioPin pDt, bool invertStrobe);

    // Init: Nhận Timer, DMA, Font, FlipMap
    void init(TIM_TypeDef* tim, DMA_Channel_TypeDef* dma, 
              const uint8_t* fontData, const bool* flipMap);

    void setNum(int row, int num);
    void setNumZero(int row, int num);
    void setDig(int row, int col, uint8_t val, bool raw=false);
    void setDot(int row, int col, bool show);
    
    void commit();
    void scan(); 
    void irqHandlerTransferComplete();

private:
    GpioPin ck, st, dt;
    bool m_invertStrobe;
    TIM_TypeDef* m_tim;
    DMA_Channel_TypeDef* m_dma;
    const uint8_t* m_font;    
    const bool* m_flipMap; 

    volatile uint8_t buf[BoardConfig::LED_ROWS][BoardConfig::LED_DIGITS];
    uint8_t shadowBuf[BoardConfig::LED_ROWS][BoardConfig::LED_DIGITS];
    
    bool isDirty;
    bool isTransferring;
    uint32_t dmaBuffer[DMA_BUF_SIZE]; 
    
    static uint8_t REMAP_LUT[256]; 
    static bool isLutInit;

    uint8_t calculateRemap(uint8_t v);
    void prepareDmaBuffer(); 
};

#endif