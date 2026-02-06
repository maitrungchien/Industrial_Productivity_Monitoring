/* App.h */
#ifndef APP_H
#define APP_H

#include "SystemUtils.h" // [QUAY VỀ]: Dùng SystemUtils
#include "RTC_DS1307.h"
#include "LedBoard.h"
#include "Feedback.h"
#include "RFInput.h"
#include "ModbusDMA.h"
#include "BoardConfig.h" 

enum State { NORMAL=0, SET_TARGET, SET_SHIFT_1, SET_SHIFT_2, SET_SHIFT_3, TEST_LED, SET_TIME };

class App {
public:
    void init(RTC_DS1307* _rtc, LedBoard* _led, Feedback* _fb, RFInput* _rf, ModbusDMA* _mb, GpioPin* _btn);
    void loop();

private:
    RTC_DS1307* m_rtc;
    LedBoard* m_led;
    Feedback* m_fb;
    RFInput* m_rf;
    ModbusDMA* m_mb;
    GpioPin* m_btn;

    // State & Data
    State state;
    bool showClockMode;
    uint8_t viewShiftID;
    
    uint16_t targetDay, targetHour, actualProd;
    uint16_t s1_start, s1_end, s2_start, s2_end, s3_start, s3_end;
    
    uint8_t lastResetDay; 
    uint8_t lastCheckHour;
    
    uint8_t editBuf[12];
    int8_t cursor;
    uint32_t blinkT;
    bool blinkS;

    // Input Handling
    uint8_t lastKey;
    uint32_t pressTime;
    bool isLongPressHandled;
    bool isHourTargetModified;
    uint32_t lastFpsTime;
    uint32_t testStartTime;
    bool lastBtnState;
    uint32_t lastBtnTime;

    // Helpers & LUTs
    struct Range { uint8_t min; uint8_t max; };
    static const int8_t KEY_LUT[16];
    static const Range LIMIT_LUT[2][4];
    static const uint8_t STATE_TO_MB_MAP[7];

    typedef void (App::*StateHandler)(uint8_t);
    using ModbusHandler = void (App::*)();
    using SyncPipeline = void (App::*)();

    static const StateHandler stateHandlers[7];
    static const ModbusHandler CMD_HANDLER_LUT[16];
    static const SyncPipeline DATA_CHANGE_PIPELINE[4];

    // Internal Logic Methods
    int getKeyVal(uint8_t k);
    uint32_t hmToMinutes(uint16_t hm);
    uint32_t getShiftDurationMinutes(uint16_t start, uint16_t end);
    uint32_t getMinutesElapsedInShift(uint16_t start, uint16_t end, uint16_t nowHM);
    bool checkShiftLogic(uint16_t _s1s, uint16_t _s1e, uint16_t _s2s, uint16_t _s2e, uint16_t _s3s, uint16_t _s3e);
    
    void loadNVRAM();
    bool isValidInput(uint8_t val);
    bool tryUpdateShifts(uint16_t n_s1s, uint16_t n_s1e, uint16_t n_s2s, uint16_t n_s2e, uint16_t n_s3s, uint16_t n_s3e);
    void updateProductionLogic();

    // Modbus Actions
    void actionView1(); void actionView2(); void actionView3(); void actionClock();
    void actionTest(); void actionSetS1(); void actionSetS2(); void actionSetS3();
    void actionSetTime(); void actionSetTarget();
    
    // Sync Logic
    void syncControl();
    void syncShiftRegs();
    void syncProdRegs();
    void syncTimeRegs();
    void syncModbus();

    // State Handlers
    void onNormal(uint8_t k);
    void onTestLed(uint8_t k);
    void onSetting(uint8_t k);
    
    void handleShortPress(uint8_t k);
    void enterSetting(State s);
    void loadToBuf(uint16_t v1, uint16_t v2, uint16_t v3);
    bool saveData();
    void updateDisplay();
    void checkProductionButton();
};

#endif // APP_H