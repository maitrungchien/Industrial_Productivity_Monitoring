/* RFInput.h */
#ifndef RF_INPUT_H
#define RF_INPUT_H

#include "stm32f1xx.h"

class RFInput {
public:
    // Biến lưu kết quả sau khi đã map
    static volatile uint8_t logicalKey;

    // Init nhận vào con trỏ tới mảng Map (16 phần tử)
    // map[raw_value] = logical_key
    void init(const uint8_t* userMap);
    
    // Hàm cập nhật trạng thái (gọi từ ISR)
    static void updateState();

    // Scan polling (ít dùng vì đã có ngắt)
    void scan() {} 

private:
    // Con trỏ tới mảng map do user cung cấp
    static const uint8_t* keyMap;
};

#endif // RF_INPUT_H