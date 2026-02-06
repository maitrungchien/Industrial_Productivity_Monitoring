/* SoftI2C.h */
#ifndef SOFT_I2C_H
#define SOFT_I2C_H

#include "GpioPin.h"

class SoftI2C {
public:
    SoftI2C(GpioPin pScl, GpioPin pSda);

    void init();
    void start();
    void stop();
    
    bool writeByte(uint8_t d);
    uint8_t readByte(bool ack);

private:
    GpioPin m_scl, m_sda;
    // Hàm delay mới cho cpp mới
    void delayHalfCycle(); 
};

#endif