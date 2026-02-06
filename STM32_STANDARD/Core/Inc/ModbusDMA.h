/* ModbusDMA.h */
#ifndef MODBUS_DMA_H
#define MODBUS_DMA_H

#include "stm32f1xx.h"
#include "GpioPin.h"

class ModbusDMA {
public:
    static constexpr uint16_t REG_COUNT = 20; 
    static constexpr uint16_t BUF_SIZE  = 256;

    // Constructor mới nhận 2 kênh DMA
    ModbusDMA(USART_TypeDef* usart, DMA_Channel_TypeDef* dmaTx, DMA_Channel_TypeDef* dmaRx, GpioPin dePin);

    // Init mới nhận Baudrate và ID
    void init(uint32_t baudRate, uint8_t slaveId);

    void poll();
    uint16_t read(uint16_t index);
    void write(uint16_t index, uint16_t value);
    
    bool isDataChanged();
    bool isFeedbackReq();
    uint32_t getPacketCounter() const { return m_packetCounter; }

    void irqHandlerIdle();
    void irqHandlerTx();

private:
    USART_TypeDef* m_usart;
    DMA_Channel_TypeDef* m_dmaTx;
    DMA_Channel_TypeDef* m_dmaRx;
    GpioPin m_dePin;
    
    uint32_t m_baudRate;
    uint8_t  m_slaveId;

    uint16_t m_holdingRegisters[REG_COUNT];
    uint8_t m_rxBuf[BUF_SIZE];
    uint8_t m_txBuf[BUF_SIZE];

    volatile uint16_t m_rxLen;
    volatile bool m_frameReceived;
    bool m_dataChanged;
    bool m_feedbackReq;
    uint32_t m_packetCounter;

    uint16_t calculateCRC(const uint8_t *buf, uint16_t len);
    bool checkLimit(uint16_t addr, uint16_t val);
    
    inline void setModeTX() { m_dePin.set(); }
    inline void setModeRX() { m_dePin.reset(); }
    
    void sendDMA(uint8_t* buf, uint16_t len);
    void sendException(uint8_t func, uint8_t code);
    void processFrame();
};

#endif