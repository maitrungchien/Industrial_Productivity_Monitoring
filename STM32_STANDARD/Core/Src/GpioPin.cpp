/* GpioPin.cpp */
#include "GpioPin.h"

GpioPin::GpioPin(GPIO_TypeDef* port, uint16_t pin) 
    : m_port(port), m_pin(pin), m_mask(1UL << pin) 
{
}

void GpioPin::init(Mode mode) {
    // 1. Xác định thanh ghi CRL (pin 0-7) hay CRH (pin 8-15)
    volatile uint32_t* reg = (m_pin < 8) ? &m_port->CRL : &m_port->CRH;
    uint8_t shift = (m_pin % 8) * 4;
    
    uint32_t cfgVal = (uint32_t)mode;
    bool isPullUp = (mode == Mode::InputPullUp);

    // 2. Chuẩn hóa giá trị config cho Input Pull-Up
    // Hardware STM32F1 quy định: Pull-Up và Pull-Down có cùng mã config (0x8)
    // Khác nhau ở thanh ghi ODR (Output Data Register)
    if (isPullUp) {
        cfgVal = 0x08; // Đưa về mã chuẩn của hardware
    }

    // 3. Thao tác bit: Xóa 4 bit cũ -> Ghi 4 bit mới
    uint32_t current = *reg;
    current &= ~(0xF << shift);
    current |= (cfgVal << shift);
    *reg = current;

    // 4. Xử lý Pull-Up / Pull-Down bằng thanh ghi ODR
    if (isPullUp) {
        m_port->BSRR = m_mask; // Set bit -> Kéo lên (Pull Up)
    } else if (mode == Mode::InputPullDown) {
        m_port->BRR = m_mask;  // Reset bit -> Kéo xuống (Pull Down)
    }
}