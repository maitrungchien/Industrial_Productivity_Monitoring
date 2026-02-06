/* LedBoard.cpp */
#include "LedBoard.h"
#include "SystemUtils.h" // [ĐÃ SỬA]: Dùng SystemUtils thay vì SystemTime

// LUT Remap
uint8_t LedBoard::REMAP_LUT[256];
bool LedBoard::isLutInit = false;

LedBoard::LedBoard(GpioPin pCk, GpioPin pSt, GpioPin pDt, bool invertStrobe) 
    : ck(pCk), st(pSt), dt(pDt), m_invertStrobe(invertStrobe), 
      isDirty(true), isTransferring(false),
      m_font(nullptr), m_flipMap(nullptr)
{
    for(int r=0; r<BoardConfig::LED_ROWS; r++) 
        for(int c=0; c<BoardConfig::LED_DIGITS; c++) 
            shadowBuf[r][c] = 0;
}

uint8_t LedBoard::calculateRemap(uint8_t v) {
    uint8_t r = 0;
    if(v & 32) r |= 2;   if(v & 2) r |= 32;
    if(v & 16) r |= 4;   if(v & 4) r |= 16;
    if(v & 1)  r |= 64;  if(v & 64) r |= 1;
    if(v & 128)r |= 128; if(v & 8) r |= 8;
    return r;
}

void LedBoard::init(TIM_TypeDef* tim, DMA_Channel_TypeDef* dma, 
                    const uint8_t* fontData, const bool* flipMap) 
{
    m_tim = tim;
    m_dma = dma;
    m_font = fontData;    
    m_flipMap = flipMap;

    ck.init(GpioPin::Mode::OutputPP_50MHz);
    dt.init(GpioPin::Mode::OutputPP_50MHz);
    st.init(GpioPin::Mode::OutputPP_50MHz);
    
    ck.reset(); dt.reset(); 
    if (m_invertStrobe) st.set(); else st.reset();

    if (!isLutInit) {
        for(int i=0; i<256; i++) REMAP_LUT[i] = calculateRemap((uint8_t)i);
        isLutInit = true;
    }

    RCC->AHBENR  |= RCC_AHBENR_DMA1EN;
    if(m_tim == TIM2) RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    else if(m_tim == TIM3) RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;
    else if(m_tim == TIM4) RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;
    
    m_tim->PSC = 71; m_tim->ARR = 4;  
    m_tim->CR2 &= ~TIM_CR2_MMS; m_tim->DIER |= TIM_DIER_UDE;

    volatile uint32_t* bsrrReg = &(BoardConfig::LED_PORT->BSRR);
    m_dma->CCR &= ~DMA_CCR_EN;
    m_dma->CPAR  = (uint32_t)bsrrReg; 
    m_dma->CMAR  = (uint32_t)dmaBuffer;      
    m_dma->CNDTR = DMA_BUF_SIZE;
    m_dma->CCR = DMA_CCR_DIR | DMA_CCR_MSIZE_1 | DMA_CCR_PSIZE_1 | DMA_CCR_MINC | DMA_CCR_TCIE;

    uint32_t dmaOffset = ((uint32_t)m_dma - (uint32_t)DMA1_Channel1);
    uint8_t chIdx = (dmaOffset / 0x14);
    IRQn_Type dmaIrq = (IRQn_Type)(DMA1_Channel1_IRQn + chIdx);
    NVIC_SetPriority(dmaIrq, 2); NVIC_EnableIRQ(dmaIrq);
    
    prepareDmaBuffer();
}

void LedBoard::prepareDmaBuffer() {
    uint32_t *p = dmaBuffer;
    uint32_t pinCk = (1 << BoardConfig::CK_PIN);
    uint32_t pinDt = (1 << BoardConfig::DT_PIN);
    
    for(int r=BoardConfig::LED_ROWS-1; r>=0; r--) {
        for(int c=0; c<BoardConfig::LED_DIGITS; c++) {
            uint8_t val = buf[r][c];
            if(m_flipMap) {
                if(m_flipMap[r * BoardConfig::LED_DIGITS + c]) {
                    val = REMAP_LUT[val];
                }
            }
            for(int k=0; k<8; k++) {
                uint32_t valSet = 0;
                uint32_t valReset = 0;
                valReset |= pinCk; 
                if(val & 0x80) valSet |= pinDt; else valReset |= pinDt;
                *p++ = (valSet) | (valReset << 16); 
                *p++ = (pinCk); 
                val <<= 1;
            }
        }
    }
}

void LedBoard::commit() {
    if(!isDirty || isTransferring) return;
    __disable_irq();
    for(int r=0; r<BoardConfig::LED_ROWS; r++) 
        for(int c=0; c<BoardConfig::LED_DIGITS; c++) 
            buf[r][c] = shadowBuf[r][c];
    prepareDmaBuffer();
    __enable_irq();
    isDirty = false;
    scan(); 
}

void LedBoard::scan() {
    if (isTransferring) return;
    isTransferring = true;
    if (m_invertStrobe) st.set(); else st.reset();
    m_dma->CCR &= ~DMA_CCR_EN;
    m_dma->CNDTR = DMA_BUF_SIZE;
    m_dma->CCR |= DMA_CCR_EN;
    m_tim->CNT = 0;
    m_tim->CR1 |= TIM_CR1_CEN;
}

void LedBoard::irqHandlerTransferComplete() {
    m_tim->CR1 &= ~TIM_CR1_CEN;
    m_dma->CCR &= ~DMA_CCR_EN;

    uint32_t dmaOffset = ((uint32_t)m_dma - (uint32_t)DMA1_Channel1);
    uint8_t chIdx = (dmaOffset / 0x14);
    DMA1->IFCR = (0xF << (chIdx * 4));

    // [ĐÃ SỬA]: Dùng Delay_us của SystemUtils
    if (m_invertStrobe) {
        st.reset();
        Delay_us(1); 
        st.set();
    } else {
        st.set();
        Delay_us(1);
        st.reset();
    }
    
    isTransferring = false;
}

void LedBoard::setNum(int row, int num) {
    if(row >= BoardConfig::LED_ROWS) return; 
    
    // Logic mảng tạm động
    uint8_t tempDigits[10]; 
    int totalDigits = BoardConfig::LED_DIGITS;
    if(totalDigits > 10) totalDigits = 10;

    int tempNum = num;
    for(int i = totalDigits - 1; i >= 0; i--) {
        tempDigits[i] = tempNum % 10;
        tempNum /= 10;
    }

    bool show = false;
    for(int i = 0; i < totalDigits; i++) {
        if (i == totalDigits - 1) show = true;
        if (tempDigits[i] != 0) show = true;
        
        uint8_t val = BLANK;
        if (show) val = m_font ? m_font[tempDigits[i]] : tempDigits[i];
        
        if (shadowBuf[row][i] != val) {
            shadowBuf[row][i] = val;
            isDirty = true;
        }
    }
}

void LedBoard::setNumZero(int row, int num) {
    if(row >= BoardConfig::LED_ROWS) return;
    for(int col = BoardConfig::LED_DIGITS - 1; col >= 0; col--) {
        int digit = num % 10;
        num /= 10;
        uint8_t val = m_font ? m_font[digit] : digit;
        if(shadowBuf[row][col] != val) {
            shadowBuf[row][col] = val;
            isDirty = true;
        }
    }
}

void LedBoard::setDig(int row, int col, uint8_t v, bool raw) {
    if(row < BoardConfig::LED_ROWS && col < BoardConfig::LED_DIGITS) {
        uint8_t newVal;
        if (raw) newVal = v;
        else     newVal = m_font ? m_font[v % 10] : BLANK;
        
        if (shadowBuf[row][col] != newVal) {
            shadowBuf[row][col] = newVal;
            isDirty = true;
        }
    }
}

void LedBoard::setDot(int row, int col, bool show) {
    if(row < BoardConfig::LED_ROWS && col < BoardConfig::LED_DIGITS) {
        uint8_t oldVal = shadowBuf[row][col];
        if(show) shadowBuf[row][col] |= DOT; 
        else     shadowBuf[row][col] &= ~DOT;
        if (shadowBuf[row][col] != oldVal) isDirty = true;
    }
}