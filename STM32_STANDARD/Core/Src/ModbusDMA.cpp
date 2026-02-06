#include "ModbusDMA.h"

// =================================================================================
// DEFINES & ENUMS
// =================================================================================

enum MbFunc {
    MB_FUNC_READ_HOLDING   = 0x03,
    MB_FUNC_WRITE_SINGLE   = 0x06,
    MB_FUNC_WRITE_MULTIPLE = 0x10
};

enum MbException {
    MB_EX_ILLEGAL_FUNCTION  = 0x01,
    MB_EX_ILLEGAL_DATA_ADDR = 0x02,
    MB_EX_ILLEGAL_DATA_VAL  = 0x03
};

// Map này để check limit, bạn có thể sửa nếu cần
enum RegMap {
    REG_YEAR = 1, 
    REG_STATE_VIEW = 17
};

// =================================================================================
// CONSTRUCTOR
// =================================================================================

ModbusDMA::ModbusDMA(USART_TypeDef* usart, DMA_Channel_TypeDef* dmaTx, DMA_Channel_TypeDef* dmaRx, GpioPin dePin)
    : m_usart(usart), m_dmaTx(dmaTx), m_dmaRx(dmaRx), m_dePin(dePin), 
      m_rxLen(0), m_frameReceived(false), 
      m_dataChanged(false), m_feedbackReq(false), m_packetCounter(0)
{
    for(int i = 0; i < REG_COUNT; i++) m_holdingRegisters[i] = 0;
}

// =================================================================================
// INIT (FIXED BAUDRATE)
// =================================================================================

void ModbusDMA::init(uint32_t baudRate, uint8_t slaveId) {
    m_baudRate = baudRate;
    m_slaveId  = slaveId;
    
    // 1. Cấu hình DE (RS485 Direction)
    m_dePin.init(GpioPin::Mode::OutputPP_50MHz);
    setModeRX(); // Luôn lắng nghe trước

    // 2. Bật Clock DMA
    RCC->AHBENR |= RCC_AHBENR_DMA1EN;

    // 3. Cấu hình USART & GPIO TX/RX
    // [FIX QUAN TRỌNG]: Ép cứng xung nhịp 72MHz/36MHz để tính Baudrate chính xác
    // thay vì tin tưởng biến SystemCoreClock (có thể đang sai là 8MHz).
    uint32_t pclk; 
    IRQn_Type usartIrq;

    if (m_usart == USART1) {
        RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
        pclk = 72000000; // APB2 chạy full 72MHz
        usartIrq = USART1_IRQn;
        
        GpioPin tx(GPIOA, 9);  tx.init(GpioPin::Mode::AF_PP_50MHz);
        GpioPin rx(GPIOA, 10); rx.init(GpioPin::Mode::InputFloat); // Input Floating là chuẩn cho RX
    } 
    else if (m_usart == USART2) {
        RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
        pclk = 36000000; // APB1 chạy max 36MHz
        usartIrq = USART2_IRQn;

        GpioPin tx(GPIOA, 2);  tx.init(GpioPin::Mode::AF_PP_50MHz);
        GpioPin rx(GPIOA, 3);  rx.init(GpioPin::Mode::InputFloat);
    } 
    else { // USART3
        RCC->APB1ENR |= RCC_APB1ENR_USART3EN;
        pclk = 36000000; // APB1 chạy max 36MHz
        usartIrq = USART3_IRQn;

        GpioPin tx(GPIOB, 10); tx.init(GpioPin::Mode::AF_PP_50MHz);
        GpioPin rx(GPIOB, 11); rx.init(GpioPin::Mode::InputFloat);
    }

    // 4. Tính Baudrate (Công thức chuẩn STM32)
    // BRR = (PCLK + Baud/2) / Baud -> Làm tròn số học
    m_usart->BRR = (pclk + (m_baudRate / 2)) / m_baudRate;

    // 5. Cấu hình Thanh ghi điều khiển (CR1, CR3)
    m_usart->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_IDLEIE; // Bật TX, RX, Ngắt IDLE
    m_usart->CR3 = USART_CR3_DMAT | USART_CR3_DMAR;                // Bật DMA TX/RX

    // 6. Cấu hình DMA RX (Luôn chạy để hứng dữ liệu)
    m_dmaRx->CCR &= ~DMA_CCR_EN;
    m_dmaRx->CPAR  = (uint32_t)&(m_usart->DR);
    m_dmaRx->CMAR  = (uint32_t)m_rxBuf;
    m_dmaRx->CNDTR = BUF_SIZE;
    m_dmaRx->CCR   = DMA_CCR_PL_1 | DMA_CCR_MINC | DMA_CCR_EN; // Priority High, Memory Increment

    // 7. Cấu hình DMA TX (Chờ lệnh gửi mới bật)
    m_dmaTx->CCR &= ~DMA_CCR_EN;
    m_dmaTx->CPAR  = (uint32_t)&(m_usart->DR);
    m_dmaTx->CMAR  = (uint32_t)m_txBuf;
    m_dmaTx->CCR   = DMA_CCR_PL_0 | DMA_CCR_MINC | DMA_CCR_DIR; // Priority Medium, Mem->Periph

    // 8. Cấu hình NVIC (Ngắt)
    NVIC_SetPriority(usartIrq, 0); 
    NVIC_EnableIRQ(usartIrq);
    
    // Tính toán IRQn cho DMA TX (Hơi magic một chút nhưng chuẩn xác)
    // DMA1 Channel 1 (0x40020008) -> Index 0
    // DMA1 Channel 2 (0x4002001C) -> Index 1 -> Offset 0x14 (20 bytes)
    uint32_t dmaOffset = ((uint32_t)m_dmaTx - (uint32_t)DMA1_Channel1);
    uint8_t chIdx = (dmaOffset / 0x14); 
    IRQn_Type dmaIrq = (IRQn_Type)(DMA1_Channel1_IRQn + chIdx);
    
    NVIC_SetPriority(dmaIrq, 1);
    NVIC_EnableIRQ(dmaIrq);

    // 9. Start USART
    m_usart->CR1 |= USART_CR1_UE;
}

// =================================================================================
// HELPER FUNCTIONS
// =================================================================================

uint16_t ModbusDMA::calculateCRC(const uint8_t *buf, uint16_t len) {
    uint16_t crc = 0xFFFF; 
    for(uint16_t i = 0; i < len; i++) { 
        crc ^= buf[i]; 
        for(int j = 0; j < 8; j++) { 
            if(crc & 1) { crc >>= 1; crc ^= 0xA001; } else { crc >>= 1; }
        } 
    } 
    return crc;
}

bool ModbusDMA::checkLimit(uint16_t addr, uint16_t val) {
    // Logic kiểm tra giới hạn đơn giản, mở rộng nếu cần
    if (addr == REG_YEAR && (val < 2000 || val > 2099)) return false;
    if (addr == REG_STATE_VIEW && val > 20) return false;
    return true;
}

void ModbusDMA::sendDMA(uint8_t* buf, uint16_t len) {
    setModeTX(); // Kéo chân DE lên CAO
    
    // Delay nhỏ cực kỳ quan trọng để IC RS485 kịp mở cổng
    // Code gốc của bạn không có cái này có thể gây lỗi byte đầu tiên
    for(volatile int i=0; i<100; i++) __NOP(); 

    m_dmaTx->CCR &= ~DMA_CCR_EN;
    m_dmaTx->CMAR = (uint32_t)buf;
    m_dmaTx->CNDTR = len;
    
    // Bật ngắt Transfer Complete (TCIE) để biết khi nào gửi xong mà hạ chân DE
    m_dmaTx->CCR |= DMA_CCR_TCIE | DMA_CCR_EN; 
}

void ModbusDMA::sendException(uint8_t func, uint8_t code) {
    m_txBuf[0] = m_slaveId; 
    m_txBuf[1] = func | 0x80;
    m_txBuf[2] = code; 
    uint16_t crc = calculateCRC(m_txBuf, 3); 
    m_txBuf[3] = crc & 0xFF; 
    m_txBuf[4] = crc >> 8; 
    sendDMA(m_txBuf, 5);
}

// =================================================================================
// PUBLIC API
// =================================================================================

uint16_t ModbusDMA::read(uint16_t index) {
    if(index < REG_COUNT) return m_holdingRegisters[index];
    return 0;
}
void ModbusDMA::write(uint16_t index, uint16_t value) {
    if(index < REG_COUNT) m_holdingRegisters[index] = value;
}
bool ModbusDMA::isDataChanged() {
    bool temp = m_dataChanged; m_dataChanged = false; return temp;
}
bool ModbusDMA::isFeedbackReq() {
    bool temp = m_feedbackReq; m_feedbackReq = false; return temp;
}

// =================================================================================
// CORE PROCESS
// =================================================================================

void ModbusDMA::poll() {
    if(!m_frameReceived) return; 

    processFrame();
    m_frameReceived = false;
    
    // Safety: Reset DMA RX nếu nó bị tắt
    if((m_dmaRx->CCR & DMA_CCR_EN) == 0) {
        m_dmaRx->CNDTR = BUF_SIZE;
        m_dmaRx->CCR |= DMA_CCR_EN;
    }
}

void ModbusDMA::processFrame() {
    // Check ID và độ dài tối thiểu
    if(m_rxLen < 4 || m_rxBuf[0] != m_slaveId) return; 

    // Check CRC
    uint16_t receivedCRC = (m_rxBuf[m_rxLen-1] << 8) | m_rxBuf[m_rxLen-2];
    if(receivedCRC != calculateCRC(m_rxBuf, m_rxLen-2)) return;

    uint8_t funcCode = m_rxBuf[1]; 
    uint16_t startAddr = (m_rxBuf[2] << 8) | m_rxBuf[3];

    switch(funcCode) {
        case MB_FUNC_READ_HOLDING: {
            uint16_t count = (m_rxBuf[4] << 8) | m_rxBuf[5];
            if(startAddr + count <= REG_COUNT) {
                m_txBuf[0] = m_slaveId; 
                m_txBuf[1] = MB_FUNC_READ_HOLDING; 
                m_txBuf[2] = count * 2; // Byte count
                for(int i = 0; i < count; i++) { 
                    m_txBuf[3 + i*2]     = m_holdingRegisters[startAddr + i] >> 8; 
                    m_txBuf[3 + i*2 + 1] = m_holdingRegisters[startAddr + i] & 0xFF; 
                }
                uint16_t txLen = 3 + count*2;
                uint16_t crc = calculateCRC(m_txBuf, txLen); 
                m_txBuf[txLen] = crc & 0xFF; m_txBuf[txLen+1] = crc >> 8;
                sendDMA(m_txBuf, txLen + 2);
                m_packetCounter++;
            } else sendException(funcCode, MB_EX_ILLEGAL_DATA_ADDR);
            break;
        }
        case MB_FUNC_WRITE_SINGLE: {
            uint16_t val = (m_rxBuf[4] << 8) | m_rxBuf[5];
            m_feedbackReq = true;
            if(startAddr < REG_COUNT && checkLimit(startAddr, val)) {
                m_holdingRegisters[startAddr] = val; 
                m_dataChanged = true;
                // Echo lại nguyên frame nhận
                for(int i = 0; i < 8; i++) m_txBuf[i] = m_rxBuf[i]; 
                sendDMA(m_txBuf, 8);
                m_packetCounter++;
            } else sendException(funcCode, (startAddr < REG_COUNT) ? MB_EX_ILLEGAL_DATA_VAL : MB_EX_ILLEGAL_DATA_ADDR);
            break;
        }
        case MB_FUNC_WRITE_MULTIPLE: {
            uint16_t count = (m_rxBuf[4] << 8) | m_rxBuf[5];
            m_feedbackReq = true;
            if(startAddr + count <= REG_COUNT) {
                bool dataValid = true; 
                for(int i = 0; i < count; i++) {
                    uint16_t val = (m_rxBuf[7 + i*2] << 8) | m_rxBuf[7 + i*2 + 1];
                    if(!checkLimit(startAddr + i, val)) { dataValid = false; break; }
                }
                if(dataValid) {
                    for(int i = 0; i < count; i++) {
                        m_holdingRegisters[startAddr + i] = (m_rxBuf[7 + i*2] << 8) | m_rxBuf[7 + i*2 + 1];
                    }
                    m_dataChanged = true;
                    // Response: Func, Addr, Count
                    m_txBuf[0] = m_slaveId; m_txBuf[1] = MB_FUNC_WRITE_MULTIPLE; 
                    m_txBuf[2] = m_rxBuf[2]; m_txBuf[3] = m_rxBuf[3];
                    m_txBuf[4] = m_rxBuf[4]; m_txBuf[5] = m_rxBuf[5];
                    uint16_t crc = calculateCRC(m_txBuf, 6); 
                    m_txBuf[6] = crc & 0xFF; m_txBuf[7] = crc >> 8; 
                    sendDMA(m_txBuf, 8);
                    m_packetCounter++;
                } else sendException(funcCode, MB_EX_ILLEGAL_DATA_VAL);
            } else sendException(funcCode, MB_EX_ILLEGAL_DATA_ADDR);
            break;
        }
        default:
            sendException(funcCode, MB_EX_ILLEGAL_FUNCTION);
            break;
    }
}

// =================================================================================
// INTERRUPT HANDLERS (CRITICAL SECTIONS)
// =================================================================================

void ModbusDMA::irqHandlerIdle() {
    // Ngắt IDLE: Xảy ra khi nhận xong 1 frame
    if (m_usart->SR & USART_SR_IDLE) {
        volatile uint32_t tmp = m_usart->SR;
        tmp = m_usart->DR; (void)tmp; // Clear IDLE flag bằng chuỗi đọc SR -> DR

        // Dừng DMA RX để tính toán
        m_dmaRx->CCR &= ~DMA_CCR_EN; 
        
        uint16_t received = BUF_SIZE - m_dmaRx->CNDTR;
        if (received > 0) {
            m_rxLen = received;
            m_frameReceived = true;
        }

        // Reset buffer DMA ngay lập tức để sẵn sàng cho frame tiếp theo
        m_dmaRx->CNDTR = BUF_SIZE; 
        m_dmaRx->CCR |= DMA_CCR_EN;
    }
}

void ModbusDMA::irqHandlerTx() {
    // Ngắt DMA TX Complete: Xảy ra khi DMA đã đẩy hết data vào USART DR
    // Cần kiểm tra flag TC của kênh DMA
    
    // Tính bit flag dựa trên địa chỉ kênh DMA (Logic Generic)
    uint32_t dmaOffset = ((uint32_t)m_dmaTx - (uint32_t)DMA1_Channel1);
    uint8_t chIdx = (dmaOffset / 0x14); 
    // TCIF flag nằm ở bit: 1, 5, 9, 13... => (index * 4) + 1
    uint32_t tcifFlag = 1 << (chIdx * 4 + 1);
    
    if (DMA1->ISR & tcifFlag) {
        DMA1->IFCR = tcifFlag; // Xóa cờ ngắt DMA
        m_dmaTx->CCR &= ~DMA_CCR_EN; // Tắt DMA TX
        
        // [QUAN TRỌNG]: Đợi USART thực sự gửi xong byte cuối cùng
        // DMA xong chỉ có nghĩa là RAM -> DR xong. DR -> Shift Reg -> Pin vẫn đang chạy.
        // Nếu cắt DE ngay lúc này sẽ mất byte cuối.
        while (!(m_usart->SR & USART_SR_TC)); 
        
        setModeRX(); // Kéo chân DE xuống thấp để nhận
    }
}