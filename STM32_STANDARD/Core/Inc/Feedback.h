#ifndef FEEDBACK_H
#define FEEDBACK_H
#include "stm32f1xx.h"
#include "GpioPin.h"

// Forward declaration để không cần include SystemUtils ở đây
extern uint32_t millis(); 

class Feedback {
public:
    // Thêm tham số activeHigh để linh hoạt với phần cứng
    Feedback(GpioPin pLed, bool ledActiveHigh, GpioPin pBuzz, bool buzzActiveHigh);

    void init();
    
    // Kêu bíp 1 cái ngắn
    void trigger(); 
    
    // Kêu bíp theo chuỗi
    void beep(uint8_t count, uint16_t onT=100, uint16_t offT=100);
    
    // Đặt trong while(1)
    void update();  

private:
    GpioPin led, buzz;
    bool ledActiveHigh, buzzActiveHigh; // Lưu cấu hình phần cứng

    uint32_t stateStartTime;
    uint8_t beepCount;
    bool isActive, outputState;
    uint16_t onDur, offDur;
    uint32_t lastLedBlink;
    
    // Helper để bật/tắt thiết bị dựa trên cấu hình ActiveHigh/Low
    void writeBuzz(bool state);
    void toggleLed();
};

#endif // FEEDBACK_H