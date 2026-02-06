/* RTC_DS1307.h */
#ifndef RTC_DS1307_H
#define RTC_DS1307_H

#include "SoftI2C.h"

class RTC_DS1307 {
public:
    uint8_t sec, min, hour, day, date, month, year;

    RTC_DS1307(SoftI2C& driver);

    void init();
    void readTime();
    // Prototype chuẩn: Giờ, Phút, Giây, Ngày, Tháng, Năm
    void setTime(uint8_t h, uint8_t m, uint8_t s, uint8_t D, uint8_t M, uint8_t Y);
    
    void writeRam(uint8_t offset, uint16_t val);
    uint16_t readRam(uint8_t offset);

private:
    SoftI2C& m_i2c; 
    static uint8_t bcd2dec(uint8_t n);
    static uint8_t dec2bcd(uint8_t n);
};

#endif