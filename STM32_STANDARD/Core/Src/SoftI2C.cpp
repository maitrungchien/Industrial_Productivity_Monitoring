/* SoftI2C.cpp */
#include "SoftI2C.h"
#include "SystemUtils.h" // Dùng Delay_us

SoftI2C::SoftI2C(GpioPin pScl, GpioPin pSda) 
    : m_scl(pScl), m_sda(pSda) 
{
}

void SoftI2C::delayHalfCycle() {
    Delay_us(5); // Dùng Delay_us thay vì vòng for
}

void SoftI2C::init() {
    m_scl.init(GpioPin::Mode::OutputOD_2MHz);
    m_sda.init(GpioPin::Mode::OutputOD_2MHz);
    m_scl.set(); 
    m_sda.set();
}

void SoftI2C::start() {
    m_sda.set(); m_scl.set(); delayHalfCycle();
    m_sda.reset(); delayHalfCycle();
    m_scl.reset(); 
}

void SoftI2C::stop() {
    m_sda.reset(); m_scl.reset(); delayHalfCycle();
    m_scl.set(); delayHalfCycle();
    m_sda.set(); delayHalfCycle();
}

bool SoftI2C::writeByte(uint8_t d) {
    for(int i=0; i<8; i++) {
        if(d & 0x80) m_sda.set(); else m_sda.reset();
        d <<= 1;
        delayHalfCycle();
        m_scl.set(); delayHalfCycle(); 
        m_scl.reset(); 
    }
    
    // ACK Handling
    m_sda.set(); 
    delayHalfCycle();
    m_scl.set(); delayHalfCycle();
    
    bool ack = !m_sda.read(); 
    
    m_scl.reset();
    return ack;
}

uint8_t SoftI2C::readByte(bool ack) {
    uint8_t d = 0;
    m_sda.set(); 
    
    for(int i=0; i<8; i++) {
        d <<= 1;
        delayHalfCycle();
        m_scl.set(); delayHalfCycle();
        if(m_sda.read()) d |= 1;
        m_scl.reset();
    }
    
    if(ack) m_sda.reset(); else m_sda.set();
    
    delayHalfCycle();
    m_scl.set(); delayHalfCycle();
    m_scl.reset();
    m_sda.set(); 
    
    return d;
}