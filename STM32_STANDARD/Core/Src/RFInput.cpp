/* RFInput.cpp */
#include "RFInput.h"
#include "GpioPin.h"
#include "BoardConfig.h" // Include file cấu hình

// Khởi tạo static member
volatile uint8_t RFInput::logicalKey = 0;
const uint8_t* RFInput::keyMap = nullptr;

// Mảng map mặc định (dùng tạm phòng khi user quên truyền)
// 0,8,4,12... là thứ tự xuất hiện của mã nhị phân từ module RF
static const uint8_t DEFAULT_MAP[16] = {0,8,4,12,2,10,6,0,1,9,5,11,3,11,7,0};

void RFInput::init(const uint8_t* userMap) {
    // 1. Lưu map người dùng truyền vào
    if (userMap != nullptr) {
        keyMap = userMap;
    } else {
        keyMap = DEFAULT_MAP; // Fallback an toàn
    }

    // 2. Cấu hình GPIO từ BoardConfig
    // D0
    GpioPin p0(BoardConfig::RF_D0_PORT, BoardConfig::RF_D0_PIN);
    p0.init(GpioPin::Mode::InputPullDown);

    // D1
    GpioPin p1(BoardConfig::RF_D1_PORT, BoardConfig::RF_D1_PIN);
    p1.init(GpioPin::Mode::InputPullDown);

    // D2
    GpioPin p2(BoardConfig::RF_D2_PORT, BoardConfig::RF_D2_PIN);
    p2.init(GpioPin::Mode::InputPullDown);

    // D3
    GpioPin p3(BoardConfig::RF_D3_PORT, BoardConfig::RF_D3_PIN);
    p3.init(GpioPin::Mode::InputPullDown);

    // 3. Cấu hình EXTI (Mapping Port vào Line)
    // Lưu ý: Đoạn này vẫn phụ thuộc vào số thứ tự Pin (0, 3, 4, 5)
    // Để tổng quát hóa hoàn toàn cần hàm Helper phức tạp hơn, 
    // nhưng ở mức độ project này ta config tay đoạn map Port là đủ.
    
    // Helper lambda để map port (A=0, B=1...) vào thanh ghi EXTICR
    auto configExtiPort = [](GPIO_TypeDef* port, uint16_t pin) {
        uint8_t portCode = 0;
        if (port == GPIOB) portCode = 1;
        else if (port == GPIOC) portCode = 2;
        else if (port == GPIOD) portCode = 3;
        
        // Tính toán vị trí trong mảng EXTICR (0..3) và vị trí shift
        // EXTICR[0]: Pin 0-3, EXTICR[1]: Pin 4-7...
        uint32_t idx = pin / 4;
        uint32_t shift = (pin % 4) * 4;
        
        uint32_t tmp = AFIO->EXTICR[idx];
        tmp &= ~(0xF << shift);
        tmp |= (portCode << shift);
        AFIO->EXTICR[idx] = tmp;
    };

    configExtiPort(BoardConfig::RF_D0_PORT, BoardConfig::RF_D0_PIN); // Line 0
    configExtiPort(BoardConfig::RF_D1_PORT, BoardConfig::RF_D1_PIN); // Line 3
    configExtiPort(BoardConfig::RF_D2_PORT, BoardConfig::RF_D2_PIN); // Line 4
    configExtiPort(BoardConfig::RF_D3_PORT, BoardConfig::RF_D3_PIN); // Line 5

    // Trigger & Enable (Cho Line 0, 3, 4, 5)
    // Lưu ý: Nếu đổi Pin trong BoardConfig, nhớ sửa bit mask ở đây
    uint32_t lineMask = (1 << BoardConfig::RF_D0_PIN) | 
                        (1 << BoardConfig::RF_D1_PIN) | 
                        (1 << BoardConfig::RF_D2_PIN) | 
                        (1 << BoardConfig::RF_D3_PIN);
                        
    EXTI->RTSR |= lineMask;
    EXTI->FTSR |= lineMask;
    EXTI->IMR  |= lineMask;

    // NVIC (Giả sử các Line không thay đổi quá nhiều)
    NVIC_SetPriority(EXTI0_IRQn, 3);   NVIC_EnableIRQ(EXTI0_IRQn);
    NVIC_SetPriority(EXTI3_IRQn, 3);   NVIC_EnableIRQ(EXTI3_IRQn);
    NVIC_SetPriority(EXTI4_IRQn, 3);   NVIC_EnableIRQ(EXTI4_IRQn);
    NVIC_SetPriority(EXTI9_5_IRQn, 3); NVIC_EnableIRQ(EXTI9_5_IRQn);
    
    updateState();
}

void RFInput::updateState() {
    uint8_t k = 0;
    // Đọc trạng thái dựa trên cấu hình BoardConfig
    // Dùng GpioPin::read() inline sẽ tiện hơn nhưng ở đây ta cần truy cập nhanh
    // hoặc tạo object tạm thời cũng được vì compiler sẽ optimize.
    
    // Đọc trực tiếp IDR của Port cấu hình (Nhanh gọn)
    if(BoardConfig::RF_D0_PORT->IDR & (1 << BoardConfig::RF_D0_PIN)) k |= 8; // Bit 3
    if(BoardConfig::RF_D1_PORT->IDR & (1 << BoardConfig::RF_D1_PIN)) k |= 4; // Bit 2
    if(BoardConfig::RF_D2_PORT->IDR & (1 << BoardConfig::RF_D2_PIN)) k |= 2; // Bit 1
    if(BoardConfig::RF_D3_PORT->IDR & (1 << BoardConfig::RF_D3_PIN)) k |= 1; // Bit 0
    
    if (keyMap) {
        logicalKey = keyMap[k & 0x0F];
    }
}

// ISRs vẫn giữ nguyên vì chúng gắn với Hardware Vector Table
extern "C" {
    void EXTI0_IRQHandler(void) {
        if (EXTI->PR & (1<<0)) { EXTI->PR = (1<<0); RFInput::updateState(); }
    }
    void EXTI3_IRQHandler(void) {
        if (EXTI->PR & (1<<3)) { EXTI->PR = (1<<3); RFInput::updateState(); }
    }
    void EXTI4_IRQHandler(void) {
        if (EXTI->PR & (1<<4)) { EXTI->PR = (1<<4); RFInput::updateState(); }
    }
    void EXTI9_5_IRQHandler(void) {
        if (EXTI->PR & (1<<5)) { EXTI->PR = (1<<5); RFInput::updateState(); }
    }
}