/* RTC_DS1307.cpp */
#include "RTC_DS1307.h"

#define DS1307_ADDR 0xD0

RTC_DS1307::RTC_DS1307(SoftI2C& driver) : m_i2c(driver) {}

uint8_t RTC_DS1307::bcd2dec(uint8_t n) { return ((n/16 * 10) + (n % 16)); }
uint8_t RTC_DS1307::dec2bcd(uint8_t n) { return ((n/10 * 16) + (n % 10)); }

void RTC_DS1307::init() { m_i2c.init(); }

void RTC_DS1307::readTime() {
    m_i2c.start(); m_i2c.writeByte(DS1307_ADDR); m_i2c.writeByte(0x00); m_i2c.stop();

    m_i2c.start(); m_i2c.writeByte(DS1307_ADDR | 1);
    sec   = bcd2dec(m_i2c.readByte(true) & 0x7F);
    min   = bcd2dec(m_i2c.readByte(true));
    hour  = bcd2dec(m_i2c.readByte(true) & 0x3F);
    day   = m_i2c.readByte(true);
    date  = bcd2dec(m_i2c.readByte(true));
    month = bcd2dec(m_i2c.readByte(true));
    year  = bcd2dec(m_i2c.readByte(false));
    m_i2c.stop();
}

void RTC_DS1307::setTime(uint8_t h, uint8_t m, uint8_t s, uint8_t D, uint8_t M, uint8_t Y) {
    m_i2c.start(); m_i2c.writeByte(DS1307_ADDR); m_i2c.writeByte(0x00);
    m_i2c.writeByte(dec2bcd(s) & 0x7F);
    m_i2c.writeByte(dec2bcd(m));
    m_i2c.writeByte(dec2bcd(h));
    m_i2c.writeByte(1); // Thứ mặc định (không quan trọng)
    m_i2c.writeByte(dec2bcd(D));
    m_i2c.writeByte(dec2bcd(M));
    m_i2c.writeByte(dec2bcd(Y));
    m_i2c.stop();
}

void RTC_DS1307::writeRam(uint8_t offset, uint16_t val) {
    if (offset > 27) return;
    uint8_t addr = 0x08 + offset * 2;
    m_i2c.start(); m_i2c.writeByte(DS1307_ADDR); m_i2c.writeByte(addr);
    m_i2c.writeByte(val >> 8);
    m_i2c.writeByte(val & 0xFF);
    m_i2c.stop();
}

uint16_t RTC_DS1307::readRam(uint8_t offset) {
    if (offset > 27) return 0;
    uint8_t addr = 0x08 + offset * 2;
    m_i2c.start(); m_i2c.writeByte(DS1307_ADDR); m_i2c.writeByte(addr); m_i2c.stop();
    
    m_i2c.start(); m_i2c.writeByte(DS1307_ADDR | 1);
    uint8_t h = m_i2c.readByte(true);
    uint8_t l = m_i2c.readByte(false);
    m_i2c.stop();
    return (h << 8) | l;
}