/* App.cpp */
#include "App.h"
#include "SystemUtils.h" // Dùng millis()

// --- DEFINES & ENUMS (Định nghĩa lại để App.cpp hiểu) ---

enum MbReg {
    MB_FPS          = 0,
    MB_RTC_YEAR     = 1,
    MB_RTC_MONTH    = 2,
    MB_RTC_DATE     = 3,
    MB_RTC_HOUR     = 4,
    MB_RTC_MIN      = 5,
    MB_RTC_SEC      = 6,
    MB_TARGET_DAY   = 7,
    MB_TARGET_HOUR  = 8,
    MB_ACTUAL_PROD  = 9,
    MB_S1_START     = 10,
    MB_S1_END       = 11,
    MB_S2_START     = 12,
    MB_S2_END       = 13,
    MB_S3_START     = 14,
    MB_S3_END       = 15,
    MB_CMD_SHORT    = 16, 
    MB_STATE_VIEW   = 17
};

enum RamAddr {
    RAM_TARGET_DAY  = 0,
    RAM_TARGET_HOUR = 1,
    RAM_ACTUAL_PROD = 2,
    RAM_S1_START    = 3, RAM_S1_END = 4,
    RAM_S2_START    = 5, RAM_S2_END = 6,
    RAM_S3_START    = 7, RAM_S3_END = 8,
    RAM_RESET_DAY   = 10
};

enum RemoteKey {
    KEY_NONE      = 0,
    KEY_SHIFT_1   = 1,
    KEY_SHIFT_2   = 2,
    KEY_SHIFT_3   = 3,
    KEY_TIME      = 4,
    KEY_TARGET    = 5,
    KEY_TEST      = 10,
    KEY_LEFT      = 11, KEY_RIGHT     = 12,
    KEY_SAVE      = 11, KEY_CONFIRM   = 12,
    KEY_EXIT      = 9
};

// --- DATA MAPS ---

const int8_t App::KEY_LUT[16] = { -1, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0, -1, -1, -1, -1, -1 };

const App::Range App::LIMIT_LUT[2][4] = { 
    { {1, 31}, {1, 12}, {0, 23}, {0, 59} }, 
    { {0, 23}, {0, 59}, {0, 23}, {0, 59} }  
};

const uint8_t App::STATE_TO_MB_MAP[7] = { 0, 15, 11, 12, 13, 10, 14 }; 

const App::StateHandler App::stateHandlers[7] = { 
    &App::onNormal, &App::onSetting, &App::onSetting, &App::onSetting, 
    &App::onSetting, &App::onTestLed, &App::onSetting 
};

const App::ModbusHandler App::CMD_HANDLER_LUT[16] = { 
    nullptr,            &App::actionView1,   &App::actionView2,   &App::actionView3, 
    &App::actionClock,  nullptr,             nullptr,             nullptr, 
    nullptr,            nullptr,             &App::actionTest,    &App::actionSetS1, 
    &App::actionSetS2,  &App::actionSetS3,   &App::actionSetTime, &App::actionSetTarget 
};

const App::SyncPipeline App::DATA_CHANGE_PIPELINE[4] = { 
    &App::syncControl, &App::syncShiftRegs, &App::syncProdRegs, &App::syncTimeRegs 
};

// --- IMPLEMENTATION (Giữ nguyên logic cũ của bạn) ---

void App::init(RTC_DS1307* _rtc, LedBoard* _led, Feedback* _fb, RFInput* _rf, ModbusDMA* _mb, GpioPin* _btn) {
    m_rtc = _rtc; m_led = _led; m_fb  = _fb; m_rf  = _rf; m_mb  = _mb; m_btn = _btn;
    m_rtc->readTime();
    state = NORMAL; showClockMode = false; viewShiftID = 0; lastFpsTime = 0; 
    isHourTargetModified = false; lastBtnState = false; lastBtnTime = 0;
    lastCheckHour = m_rtc->hour;
    loadNVRAM();
    lastResetDay = m_rtc->readRam(RAM_RESET_DAY);
    if (lastResetDay > 31) lastResetDay = 0; 
}

void App::loadNVRAM() {
    targetDay   = m_rtc->readRam(RAM_TARGET_DAY); 
    targetHour  = m_rtc->readRam(RAM_TARGET_HOUR); 
    actualProd  = m_rtc->readRam(RAM_ACTUAL_PROD);
    s1_start    = m_rtc->readRam(RAM_S1_START); s1_end = m_rtc->readRam(RAM_S1_END);
    s2_start    = m_rtc->readRam(RAM_S2_START); s2_end = m_rtc->readRam(RAM_S2_END);
    s3_start    = m_rtc->readRam(RAM_S3_START); s3_end = m_rtc->readRam(RAM_S3_END);
}

// Logic tính toán (Helper)
uint32_t App::hmToMinutes(uint16_t hm) { return (hm / 100) * 60 + (hm % 100); }

uint32_t App::getShiftDurationMinutes(uint16_t start, uint16_t end) {
    if (start == end) return 0; 
    uint32_t mStart = hmToMinutes(start);
    uint32_t mEnd   = hmToMinutes(end);
    return (mEnd < mStart) ? (mEnd + 1440 - mStart) : (mEnd - mStart);
}

uint32_t App::getMinutesElapsedInShift(uint16_t start, uint16_t end, uint16_t nowHM) {
    if (start == end) return 0; 
    uint32_t mStart = hmToMinutes(start);
    uint32_t mEnd   = hmToMinutes(end);
    uint32_t mNow   = hmToMinutes(nowHM);
    uint32_t duration;

    if (mStart < mEnd) {
        duration = mEnd - mStart;
        if (mNow < mStart) return 0;
        if (mNow >= mEnd) return duration;
        return mNow - mStart;
    } else {
        duration = (1440 - mStart) + mEnd;
        if (mNow >= mStart) return mNow - mStart;            
        else if (mNow < mEnd) return (1440 - mStart) + mNow; 
        else return duration;                                
    }
}

bool App::checkShiftLogic(uint16_t _s1s, uint16_t _s1e, uint16_t _s2s, uint16_t _s2e, uint16_t _s3s, uint16_t _s3e) {
    bool on1 = (_s1s != _s1e);
    bool on2 = (_s2s != _s2e);
    bool on3 = (_s3s != _s3e);
    if (on1 && _s1e < _s1s) return false; 
    if (on2 && _s2e < _s2s) return false;
    if (on1 && on2 && _s2s < _s1e) return false; 
    if (on2 && on3 && _s3s < _s2e) return false; 
    if (on1 && !on2 && on3 && _s3s < _s1e) return false; 
    if (on3 && _s3s > _s3e) { 
        if (on1 && _s3e > _s1s) return false; 
        else if (on2 && _s3e > _s2s) return false; 
    }
    return true;
}

void App::updateProductionLogic() {
    static uint32_t lastCalcTime = 0;
    if (millis() - lastCalcTime < 1000) return; 
    lastCalcTime = millis();

    uint16_t nowHM = m_rtc->hour * 100 + m_rtc->min;
    uint32_t mNow = hmToMinutes(nowHM);
    uint32_t mS1  = hmToMinutes(s1_start);
    
    if (m_rtc->date != lastResetDay) {
        if (mNow >= mS1) {
            actualProd = 0; targetHour = 0; lastResetDay = m_rtc->date;
            m_rtc->writeRam(RAM_ACTUAL_PROD, actualProd); 
            m_rtc->writeRam(RAM_RESET_DAY, lastResetDay); 
            m_mb->write(MB_ACTUAL_PROD, actualProd);
            m_fb->beep(2, 200, 100); 
        }
    }

    uint32_t d1 = getShiftDurationMinutes(s1_start, s1_end);
    uint32_t d2 = getShiftDurationMinutes(s2_start, s2_end);
    uint32_t d3 = getShiftDurationMinutes(s3_start, s3_end);
    uint32_t totalDuration = d1 + d2 + d3;
                             
    if (totalDuration > 0) {
        uint32_t elapsed = 0;
        bool isNextDayBeforeReset = (mNow < mS1);
        if (isNextDayBeforeReset && s1_start < s1_end) elapsed += d1; 
        else elapsed += getMinutesElapsedInShift(s1_start, s1_end, nowHM);
        if (isNextDayBeforeReset && s2_start < s2_end) elapsed += d2;
        else elapsed += getMinutesElapsedInShift(s2_start, s2_end, nowHM);
        if (isNextDayBeforeReset && s3_start < s3_end) elapsed += d3; 
        else elapsed += getMinutesElapsedInShift(s3_start, s3_end, nowHM);

        if (!isNextDayBeforeReset && s3_start > s3_end) {
             uint32_t mS3End   = hmToMinutes(s3_end);
             uint32_t mS3Start = hmToMinutes(s3_start);
             if (mNow >= mS3End && mNow < mS3Start) {
                 uint32_t e3_wrong = getMinutesElapsedInShift(s3_start, s3_end, nowHM);
                 if (elapsed >= e3_wrong) elapsed -= e3_wrong;
             }
        }
        uint32_t newTarget = (uint32_t)(((uint64_t)targetDay * elapsed) / totalDuration);
        if (newTarget != targetHour) {
            targetHour = newTarget;
            m_mb->write(MB_TARGET_HOUR, targetHour);
        }
    }
    if (m_rtc->hour != lastCheckHour) {
        if (targetHour > 0 && actualProd < targetHour) m_fb->beep(3, 600, 300); 
        lastCheckHour = m_rtc->hour;
    }
}

int App::getKeyVal(uint8_t k) { return (k >= 16) ? -1 : KEY_LUT[k]; }

bool App::isValidInput(uint8_t val) {
    uint8_t nextBuf[12]; 
    for(int i=0; i<12; i++) nextBuf[i] = editBuf[i]; 
    nextBuf[cursor] = val; 
    int modeIdx = -1;
    if (state == SET_TIME) modeIdx = 0;
    else if ((state >= SET_SHIFT_1 && state <= SET_SHIFT_3) || (state == SET_TARGET && cursor >= 4 && cursor <= 7)) modeIdx = 1;
    if (modeIdx == -1 || cursor < 4 || cursor > 11) return true;
    int pairIdx = (cursor - 4) / 2; 
    uint8_t combinedVal = nextBuf[4 + (pairIdx * 2)] * 10 + nextBuf[4 + (pairIdx * 2) + 1];
    Range limit = LIMIT_LUT[modeIdx][pairIdx];
    return (combinedVal >= limit.min && combinedVal <= limit.max);
}

bool App::tryUpdateShifts(uint16_t n_s1s, uint16_t n_s1e, uint16_t n_s2s, uint16_t n_s2e, uint16_t n_s3s, uint16_t n_s3e) {
    if (checkShiftLogic(n_s1s, n_s1e, n_s2s, n_s2e, n_s3s, n_s3e)) {
        s1_start = n_s1s; s1_end = n_s1e; 
        s2_start = n_s2s; s2_end = n_s2e; 
        s3_start = n_s3s; s3_end = n_s3e;
        m_rtc->writeRam(RAM_S1_START, s1_start); m_rtc->writeRam(RAM_S1_END, s1_end); 
        m_rtc->writeRam(RAM_S2_START, s2_start); m_rtc->writeRam(RAM_S2_END, s2_end); 
        m_rtc->writeRam(RAM_S3_START, s3_start); m_rtc->writeRam(RAM_S3_END, s3_end);
        m_fb->beep(1, 100, 0); 
        return true;
    } else { m_fb->beep(3, 100, 100); return false; }
}

void App::actionView1()     { state=NORMAL; showClockMode=false; viewShiftID=1; }
void App::actionView2()     { state=NORMAL; showClockMode=false; viewShiftID=2; }
void App::actionView3()     { state=NORMAL; showClockMode=false; viewShiftID=3; }
void App::actionClock()     { state=NORMAL; showClockMode=true;  viewShiftID=0; }
void App::actionTest()      { state=TEST_LED; testStartTime=millis(); }
void App::actionSetS1()     { enterSetting(SET_SHIFT_1); }
void App::actionSetS2()     { enterSetting(SET_SHIFT_2); }
void App::actionSetS3()     { enterSetting(SET_SHIFT_3); }
void App::actionSetTime()   { enterSetting(SET_TIME); }
void App::actionSetTarget() { enterSetting(SET_TARGET); }

void App::syncControl() {
    uint16_t reg16 = m_mb->read(MB_CMD_SHORT);
    if (reg16 != 0) { handleShortPress((uint8_t)reg16); m_mb->write(MB_CMD_SHORT, 0); return; }
    uint16_t req = m_mb->read(MB_STATE_VIEW); 
    uint16_t cur = (state == NORMAL) ? (showClockMode ? 4 : viewShiftID) : STATE_TO_MB_MAP[state];
    if(req != cur && req < 16 && CMD_HANDLER_LUT[req]) { (this->*CMD_HANDLER_LUT[req])(); m_fb->trigger(); }
}

void App::syncShiftRegs() {
    uint16_t t_s1s = m_mb->read(MB_S1_START), t_s1e = m_mb->read(MB_S1_END);
    uint16_t t_s2s = m_mb->read(MB_S2_START), t_s2e = m_mb->read(MB_S2_END);
    uint16_t t_s3s = m_mb->read(MB_S3_START), t_s3e = m_mb->read(MB_S3_END);
    if(t_s1s!=s1_start || t_s1e!=s1_end || t_s2s!=s2_start || t_s2e!=s2_end || t_s3s!=s3_start || t_s3e!=s3_end) {
        if (!tryUpdateShifts(t_s1s, t_s1e, t_s2s, t_s2e, t_s3s, t_s3e)) {
            m_mb->write(MB_S1_START, s1_start); m_mb->write(MB_S1_END, s1_end); 
            m_mb->write(MB_S2_START, s2_start); m_mb->write(MB_S2_END, s2_end); 
            m_mb->write(MB_S3_START, s3_start); m_mb->write(MB_S3_END, s3_end);
        }
    }
}

void App::syncProdRegs() {
    uint16_t mbDay = m_mb->read(MB_TARGET_DAY); 
    uint16_t mbProd = m_mb->read(MB_ACTUAL_PROD);
    if(mbDay != targetDay || mbProd != actualProd) {
        targetDay = mbDay; actualProd = mbProd;
        m_rtc->writeRam(RAM_TARGET_DAY, targetDay); m_rtc->writeRam(RAM_ACTUAL_PROD, actualProd);
    }
}

void App::syncTimeRegs() {
    uint16_t mYear = m_mb->read(MB_RTC_YEAR) - 2000;
    if(mYear != m_rtc->year || m_mb->read(MB_RTC_MONTH) != m_rtc->month || 
       m_mb->read(MB_RTC_DATE) != m_rtc->date || m_mb->read(MB_RTC_HOUR) != m_rtc->hour || 
       m_mb->read(MB_RTC_MIN) != m_rtc->min   || m_mb->read(MB_RTC_SEC)   != m_rtc->sec) 
    {
        m_rtc->setTime(m_mb->read(MB_RTC_HOUR), m_mb->read(MB_RTC_MIN), m_mb->read(MB_RTC_SEC), 
                       m_mb->read(MB_RTC_DATE), m_mb->read(MB_RTC_MONTH), mYear);
    }
}

void App::syncModbus() {
    if(m_mb->isFeedbackReq()) m_fb->trigger();
    if(m_mb->isDataChanged()) { for(const auto& handler : DATA_CHANGE_PIPELINE) (this->*handler)(); }
    else {
        if(millis() - lastFpsTime >= 1000) { 
            lastFpsTime = millis(); 
            static uint32_t lp = 0; uint32_t c = m_mb->getPacketCounter(); 
            m_mb->write(MB_FPS, (uint16_t)(c - lp)); lp = c; 
        }
        m_mb->write(MB_RTC_YEAR, 2000 + m_rtc->year); m_mb->write(MB_RTC_MONTH, m_rtc->month);
        m_mb->write(MB_RTC_DATE, m_rtc->date); m_mb->write(MB_RTC_HOUR, m_rtc->hour);
        m_mb->write(MB_RTC_MIN, m_rtc->min); m_mb->write(MB_RTC_SEC, m_rtc->sec);
        m_mb->write(MB_TARGET_DAY, targetDay); m_mb->write(MB_TARGET_HOUR, targetHour);
        m_mb->write(MB_ACTUAL_PROD, actualProd);
        m_mb->write(MB_S1_START, s1_start); m_mb->write(MB_S1_END, s1_end);
        m_mb->write(MB_S2_START, s2_start); m_mb->write(MB_S2_END, s2_end);
        m_mb->write(MB_S3_START, s3_start); m_mb->write(MB_S3_END, s3_end);
        uint16_t statusVal = 0; 
        if (state == NORMAL) statusVal = showClockMode ? 4 : viewShiftID; 
        else statusVal = STATE_TO_MB_MAP[state]; 
        m_mb->write(MB_STATE_VIEW, statusVal);
    }
}

void App::onNormal(uint8_t k) { 
    if (k == KEY_TIME) { showClockMode = !showClockMode; viewShiftID = 0; } 
    else if (k >= KEY_SHIFT_1 && k <= KEY_SHIFT_3) { viewShiftID = (viewShiftID == k) ? 0 : k; showClockMode = false; } 
}

void App::onTestLed(uint8_t k) { state = NORMAL; showClockMode = false; viewShiftID = 0; }

void App::onSetting(uint8_t k) {
    int minC = (state >= SET_SHIFT_1 && state <= SET_SHIFT_3) ? 4 : 0;
    if(k == KEY_LEFT) { cursor--; if(cursor < minC) cursor = 11; blinkS = false; blinkT = millis(); } 
    if(k == KEY_RIGHT) { cursor++; if(cursor > 11) cursor = minC; blinkS = false; blinkT = millis(); }
    int v = getKeyVal(k);
    if(v != -1 && isValidInput(v)) {
        if(state == SET_TARGET && cursor >= 4 && cursor <= 7) isHourTargetModified = true;
        editBuf[cursor] = v;
        blinkS = false; blinkT = millis(); 
    }
}

void App::handleShortPress(uint8_t k) { m_fb->trigger(); (this->*stateHandlers[state])(k); }

void App::enterSetting(State s) {
    state = s; isLongPressHandled = true; m_fb->trigger(); viewShiftID = 0;
    switch(s) {
        case SET_TARGET: cursor = 0; isHourTargetModified = false; loadToBuf(targetDay, targetHour, actualProd); break;
        case SET_TIME: m_rtc->readTime(); cursor = 0; loadToBuf(2000+m_rtc->year, m_rtc->date*100+m_rtc->month, m_rtc->hour*100+m_rtc->min); break;
        case SET_SHIFT_1: case SET_SHIFT_2: case SET_SHIFT_3: {
            cursor = 4; uint16_t n=0, st=0, en=0;
            if(s==SET_SHIFT_1) { n=1; st=s1_start; en=s1_end; } 
            else if(s==SET_SHIFT_2) { n=2; st=s2_start; en=s2_end; } 
            else { n=3; st=s3_start; en=s3_end; }
            loadToBuf(n, st, en); break;
        } 
        default: break;
    }
}

void App::loadToBuf(uint16_t v1, uint16_t v2, uint16_t v3) {
    if (v1 > 9999) v1 = 9999; if (v2 > 9999) v2 = 9999; if (v3 > 9999) v3 = 9999;
    editBuf[3]=v1%10; v1/=10; editBuf[2]=v1%10; v1/=10; editBuf[1]=v1%10; v1/=10; editBuf[0]=v1%10;
    editBuf[7]=v2%10; v2/=10; editBuf[6]=v2%10; v2/=10; editBuf[5]=v2%10; v2/=10; editBuf[4]=v2%10;
    editBuf[11]=v3%10; v3/=10; editBuf[10]=v3%10; v3/=10; editBuf[9]=v3%10; v3/=10; editBuf[8]=v3%10;
}

bool App::saveData() {
    uint16_t v1 = editBuf[0]*1000 + editBuf[1]*100 + editBuf[2]*10 + editBuf[3];
    uint16_t v2 = editBuf[4]*1000 + editBuf[5]*100 + editBuf[6]*10 + editBuf[7];
    uint16_t v3 = editBuf[8]*1000 + editBuf[9]*100 + editBuf[10]*10 + editBuf[11];
    switch(state) {
        case SET_TARGET: targetDay = v1; actualProd = v3; m_rtc->writeRam(RAM_TARGET_DAY, targetDay); m_rtc->writeRam(RAM_ACTUAL_PROD, actualProd); return true;
        case SET_TIME: m_rtc->setTime(v3/100, v3%100, 0, v2/100, v2%100, v1%100); return true;
        case SET_SHIFT_1: case SET_SHIFT_2: case SET_SHIFT_3: {
            uint16_t t_s1s=s1_start, t_s1e=s1_end, t_s2s=s2_start, t_s2e=s2_end, t_s3s=s3_start, t_s3e=s3_end;
            if(state==SET_SHIFT_1) { t_s1s=v2; t_s1e=v3; } else if(state==SET_SHIFT_2) { t_s2s=v2; t_s2e=v3; } else { t_s3s=v2; t_s3e=v3; } 
            return tryUpdateShifts(t_s1s, t_s1e, t_s2s, t_s2e, t_s3s, t_s3e);
        } 
        default: return false;
    }
}

void App::updateDisplay() {
    static uint32_t lastRefresh = 0; if (millis() - lastRefresh < 50) return; lastRefresh = millis();
    static uint32_t lastRead=0; if(millis()-lastRead > 500){ m_rtc->readTime(); lastRead=millis(); }
    bool blink = (millis()/500)%2==0; 

    if(state == NORMAL) {
        if(viewShiftID > 0) { 
            m_led->setDig(2, 3, viewShiftID); m_led->setDig(2, 2, LedBoard::BLANK, true); m_led->setDig(2, 1, LedBoard::BLANK, true); m_led->setDig(2, 0, LedBoard::BLANK, true);
            uint16_t st = (viewShiftID==1)?s1_start:(viewShiftID==2)?s2_start:s3_start;
            uint16_t en = (viewShiftID==1)?s1_end:(viewShiftID==2)?s2_end:s3_end; 
            m_led->setNumZero(1, st); m_led->setDot(1, 1, blink); m_led->setDot(1, 2, blink); 
            m_led->setNumZero(0, en); m_led->setDot(0, 1, blink); m_led->setDot(0, 2, blink); 
        } else if(showClockMode) { 
            m_led->setNum(2, 2000 + m_rtc->year); m_led->setNumZero(1, m_rtc->date * 100 + m_rtc->month); m_led->setDot(1, 1, true); m_led->setDot(1, 2, false);
            m_led->setNumZero(0, m_rtc->hour * 100 + m_rtc->min); m_led->setDot(0, 1, blink); m_led->setDot(0, 2, blink); 
        } else { 
            m_led->setNum(2, targetDay); m_led->setNum(1, targetHour); m_led->setNum(0, actualProd % 10000); 
            for(int r=0; r<3; r++) for(int c=0; c<4; c++) m_led->setDot(r, c, false);
        }
    } 
    else if(state == TEST_LED) {
        uint32_t elapsed = millis() - testStartTime; int step = elapsed / 300;
        if (step > 19) { state = NORMAL; showClockMode = false; viewShiftID = 0; for(int i=0; i<3; i++) for(int j=0; j<4; j++) m_led->setDig(i, j, LedBoard::BLANK, true); }
        else if (step <= 9) { for(int i=0; i<3; i++) for(int j=0; j<4; j++){ m_led->setDig(i, j, step); m_led->setDot(i, j, false); } } 
        else { for(int i=0; i<3; i++) for(int j=0; j<4; j++){ m_led->setDig(i, j, step-10); m_led->setDot(i, j, true); } } 
    } 
    else {
        if(millis() - blinkT > 300){ blinkS = !blinkS; blinkT = millis(); }
        for(int i=0; i<12; i++) { 
            int b = 2 - (i / 4), p = i % 4; 
            if((state >= SET_SHIFT_1 && state <= SET_SHIFT_3) && b == 2 && p < 3) { m_led->setDig(b, p, LedBoard::BLANK, true); continue; }
            if(i == cursor && !blinkS) m_led->setDig(b, p, LedBoard::BLANK, true); else m_led->setDig(b, p, editBuf[i]); 
        }
        if(state >= SET_SHIFT_1 || state == SET_TIME){ 
            m_led->setDot(1, 1, true); m_led->setDot(1, 2, true); m_led->setDot(0, 1, true); m_led->setDot(0, 2, true); 
            if(state == SET_TIME) m_led->setDot(1, 2, false); 
        }
    }
    m_led->commit();
}

void App::checkProductionButton() {
    bool rawReading = m_btn->read(); static bool stableState = false; static uint32_t lastDebounceTime = 0; static bool lastRawReading = false;
    if (rawReading != lastRawReading) lastDebounceTime = millis(); lastRawReading = rawReading;
    if ((millis() - lastDebounceTime) > 50) { 
        if (rawReading != stableState) { 
            stableState = rawReading; 
            if (stableState == true) { 
                actualProd++; m_rtc->writeRam(RAM_ACTUAL_PROD, actualProd); m_mb->write(MB_ACTUAL_PROD, actualProd); 
                m_fb->trigger(); lastBtnTime = millis(); 
            } 
        } 
    }
    lastBtnState = stableState;
}

void App::loop() {
    checkProductionButton(); m_rf->scan(); updateProductionLogic(); 
    uint8_t key = RFInput::logicalKey; uint32_t now = millis();
    
    if(key != 0 && key == lastKey) { 
        if(now - pressTime > 1000 && !isLongPressHandled) { 
            if(state != NORMAL && state != TEST_LED) { 
                if (key == KEY_SAVE || key == KEY_CONFIRM) { if (saveData()) { state = NORMAL; m_fb->trigger(); } isLongPressHandled = true; } 
                else if (key == KEY_EXIT) { state = NORMAL; m_fb->trigger(); isLongPressHandled = true; } 
            } 
            if(state == NORMAL) { 
                if(key == KEY_TEST && (now - pressTime > 3000)) { state = TEST_LED; testStartTime = now; m_fb->trigger(); isLongPressHandled = true; } 
                else if(key == KEY_SHIFT_1) enterSetting(SET_SHIFT_1); else if(key == KEY_SHIFT_2) enterSetting(SET_SHIFT_2); else if(key == KEY_SHIFT_3) enterSetting(SET_SHIFT_3); 
                else if(key == KEY_TARGET)  enterSetting(SET_TARGET);  else if(key == KEY_TIME)    enterSetting(SET_TIME); 
            } 
        } 
    } 
    else if(key != 0 && key != lastKey) { pressTime = now; lastKey = key; isLongPressHandled = false; } 
    else if(key == 0 && lastKey != 0) { if(!isLongPressHandled) handleShortPress(lastKey); lastKey = 0; }
    
    updateDisplay(); syncModbus();
}