#include "Feedback.h"
#include "SystemUtils.h"

Feedback::Feedback(GpioPin pLed, bool lHigh, GpioPin pBuzz, bool bHigh) 
    : led(pLed), ledActiveHigh(lHigh), 
      buzz(pBuzz), buzzActiveHigh(bHigh), 
      isActive(false) 
{
}

void Feedback::init() {
    // Dùng mode Output Push-Pull 2MHz là đủ cho LED/Còi
    led.init(GpioPin::Mode::OutputPP_2MHz);
    buzz.init(GpioPin::Mode::OutputPP_2MHz);
    
    // Trạng thái ban đầu: Tắt
    writeBuzz(false); 
    
    // LED thì tùy, ở đây cho sáng lúc khởi động rồi tắt sau cũng được
    // hoặc tắt luôn.
    if(ledActiveHigh) led.reset(); else led.set();
    
    lastLedBlink = millis();
}

void Feedback::writeBuzz(bool state) {
    // state = true nghĩa là "Muốn Kêu"
    if (state) {
        if (buzzActiveHigh) buzz.set(); else buzz.reset();
    } else {
        if (buzzActiveHigh) buzz.reset(); else buzz.set();
    }
}

void Feedback::toggleLed() {
    led.toggle();
}

void Feedback::trigger() { 
    beep(1, 100, 0); 
}

void Feedback::beep(uint8_t count, uint16_t onT, uint16_t offT) {
    if(count == 0) return;
    beepCount = count; onDur = onT; offDur = offT;
    isActive = true; outputState = true;
    stateStartTime = millis();
    writeBuzz(true); // Bật còi
}

void Feedback::update() {
    // Blink LED báo trạng thái (Heartbeat) - 1000ms
    if(millis() - lastLedBlink >= 100) {
        lastLedBlink = millis();
        toggleLed();
    }

    // Xử lý còi chip (Non-blocking State Machine)
    if (!isActive) return;

    uint32_t elapsed = millis() - stateStartTime;
    
    if (outputState) { // Đang kêu (ON)
        if (elapsed >= onDur) {
            writeBuzz(false); // Tắt
            outputState = false; 
            stateStartTime = millis();
            
            beepCount--;
            if (beepCount == 0) isActive = false;
        }
    } else { // Đang nghỉ (OFF) giữa các tiếng bíp
        if (elapsed >= offDur) {
            writeBuzz(true); // Bật lại
            outputState = true; 
            stateStartTime = millis();
        }
    }
}