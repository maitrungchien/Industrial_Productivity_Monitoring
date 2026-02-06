/* main.cpp */
#include "stm32f1xx.h"
#include "BoardConfig.h"
#include "SystemUtils.h" // Dùng lại thư viện cũ của bạn
#include "GpioPin.h"
#include "SoftI2C.h"
#include "LedBoard.h"
#include "RTC_DS1307.h"
#include "Feedback.h"
#include "RFInput.h"
#include "ModbusDMA.h"
#include "App.h"

// ==============================================================================
// 1. KHAI BÁO PHẦN CỨNG (WIRING)
// ==============================================================================

// I2C & RTC
GpioPin pinScl(BoardConfig::I2C_PORT, BoardConfig::SCL_PIN);
GpioPin pinSda(BoardConfig::I2C_PORT, BoardConfig::SDA_PIN);
SoftI2C i2c(pinScl, pinSda);
RTC_DS1307 rtc(i2c);

// LED 7-SEGMENT
GpioPin pinLedCk(BoardConfig::LED_PORT, BoardConfig::CK_PIN);
GpioPin pinLedSt(BoardConfig::LED_PORT, BoardConfig::ST_PIN);
GpioPin pinLedDt(BoardConfig::LED_PORT, BoardConfig::DT_PIN);
LedBoard led(pinLedCk, pinLedSt, pinLedDt, BoardConfig::LED_INVERT_STROBE);

// FEEDBACK (Còi & Đèn báo)
GpioPin pinFbLed(BoardConfig::FB_LED_PORT, BoardConfig::FB_LED_PIN);
GpioPin pinFbBuzz(BoardConfig::FB_BUZZ_PORT, BoardConfig::FB_BUZZ_PIN);
Feedback fb(pinFbLed, BoardConfig::FB_LED_ACTIVE_HIGH, 
            pinFbBuzz, BoardConfig::FB_BUZZ_ACTIVE_HIGH);

// INPUT (Nút nhấn sản xuất)
GpioPin pinBtnProd(BoardConfig::BTN_PROD_PORT, BoardConfig::BTN_PROD_PIN);

// MODBUS RS485
GpioPin pinModbusDE(BoardConfig::MODBUS_PORT, BoardConfig::MODBUS_DE_PIN);
ModbusDMA mb(BoardConfig::MB_USART, BoardConfig::MB_DMA_TX, BoardConfig::MB_DMA_RX, pinModbusDE);

// REMOTE RF
RFInput rf;

// APP LOGIC
App app;

// ==============================================================================
// 2. CẤU HÌNH DỮ LIỆU
// ==============================================================================

// Map phím Remote (Binary 4-bit -> Key ID 0-15)
const uint8_t REMOTE_MAP[16] = {0,8,4,12,2,10,6,0,1,9,5,11,3,11,7,0};

// ==============================================================================
// 3. XỬ LÝ NGẮT (INTERRUPT ROUTING)
// ==============================================================================

LedBoard* g_ledPtr = &led;
ModbusDMA* g_mbPtr = &mb;

extern "C" {
    // Ngắt DMA LED (Khớp với BoardConfig::LED_DMA là DMA1_Channel7)
    void DMA1_Channel7_IRQHandler(void) {
        if(g_ledPtr) g_ledPtr->irqHandlerTransferComplete();
    }

    // Ngắt USART Modbus (Khớp với BoardConfig::MB_USART là USART3)
    void USART3_IRQHandler(void) { 
        if(g_mbPtr) g_mbPtr->irqHandlerIdle(); 
    }
    
    // Ngắt DMA TX Modbus (Khớp với BoardConfig::MB_DMA_TX là DMA1_Channel2)
    void DMA1_Channel2_IRQHandler(void) { 
        if(g_mbPtr) g_mbPtr->irqHandlerTx(); 
    }
}

// ==============================================================================
// 4. MAIN LOOP
// ==============================================================================

int main(void) {
    // 1. Khởi tạo hệ thống (Dùng các hàm trong SystemUtils.cpp cũ)
    SystemClock_Config_72MHz(); // Cấu hình 72MHz
    SystemClock_Config_Tick();  // Cấu hình SysTick 1ms
    DWT_Init();                 // Cấu hình bộ đếm cho Delay_us
    
    BoardConfig::initGPIOClock(); // Bật Clock GPIO A, B, C...

    // 2. Khởi tạo Drivers
    i2c.init();
    rtc.init();
    
    // Init LED: Truyền Font và Map từ BoardConfig vào
    led.init(BoardConfig::LED_TIM, BoardConfig::LED_DMA, 
             BoardConfig::LED_FONT, BoardConfig::LED_FLIP_MAP);
             
    // Init Modbus
    mb.init(BoardConfig::MB_BAUDRATE, BoardConfig::MB_SLAVE_ID);
    
    // Init RF
    rf.init(REMOTE_MAP);
    
    fb.init();
    pinBtnProd.init(GpioPin::Mode::InputPullDown);

    // 3. Khởi tạo App
    app.init(&rtc, &led, &fb, &rf, &mb, &pinBtnProd);

    // 4. Báo hiệu OK
    fb.beep(2, 100, 100); 

    while (1) {
        app.loop();
        mb.poll(); 
        fb.update();
    }
}