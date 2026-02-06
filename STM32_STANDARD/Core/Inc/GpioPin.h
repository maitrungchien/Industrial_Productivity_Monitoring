/* GpioPin.h */
#ifndef GPIO_PIN_H
#define GPIO_PIN_H

#include "stm32f1xx.h"

class GpioPin {
public:
    enum class Mode {
        // --- INPUT ---
        InputFloat      = 0x04, // CNF=01, MODE=00
        InputPullDown   = 0x08, // CNF=10, MODE=00 (ODR=0)
        InputPullUp     = 0x09, // CNF=10, MODE=00 (ODR=1) - Custom logic

        // --- OUTPUT GENERAL PURPOSE (GPIO) ---
        OutputPP_2MHz   = 0x02, // CNF=00, MODE=10
        OutputOD_2MHz   = 0x06, // CNF=01, MODE=10
        
        OutputPP_50MHz  = 0x03, // CNF=00, MODE=11 (Nên dùng cho chân LED)
        OutputOD_50MHz  = 0x07, // CNF=01, MODE=11 (Nên dùng cho SoftI2C)

        // --- ALTERNATE FUNCTION (Cho UART, SPI, TIM, PWM...) ---
        AF_PP_50MHz     = 0x0B, // CNF=10, MODE=11 (Dùng cho TX UART, PWM)
        AF_OD_50MHz     = 0x0F  // CNF=11, MODE=11 (Dùng cho I2C cứng)
    };

    GpioPin(GPIO_TypeDef* port, uint16_t pin);

    void init(Mode mode);

    // Các hàm inline giữ nguyên để đảm bảo tốc độ tối đa
    inline void set() const    { m_port->BSRR = m_mask; }
    inline void reset() const  { m_port->BRR  = m_mask; }
    inline void toggle() const { m_port->ODR ^= m_mask; }
    inline bool read() const   { return (m_port->IDR & m_mask) != 0; }

private:
    GPIO_TypeDef* m_port;
    uint16_t m_pin;
    uint32_t m_mask;
};

#endif // GPIO_PIN_H