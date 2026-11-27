#include <Wire.h>
#include <EEPROM.h>
#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>

hd44780_I2Cexp lcd;

// ======================= настройки =======================
// подсветка
const unsigned long PWM_PERIOD_US = 2000; // период ШИМ подсветки: 500 Гц, без видимого мерцания
const uint8_t BL_DUTY_LOW = 30;           // обычная яркость, %
const uint8_t BL_DUTY_HIGH = 100;         // яркий режим: удержание сброса и завершение намотки
const unsigned long LONG_PRESS_MS = 2000; // удержание сброса для смены яркости

// геркон: защита от ложных срабатываний
const unsigned long QUIET_US = 20000;        // 20 мс тишины на входе: конец дребезга, оборот засчитан
const unsigned long MIN_PULSE_US = 1500;     // замыкание короче 1.5 мс не считается: наводки и задев кромкой магнита
const unsigned long MIN_TURN_GAP_US = 25000; // между оборотами не может быть меньше 25 мс: отсечка вибрационных дребезгов

// кнопки
const unsigned long DEBOUNCE_MS = 50;       // антидребезг всех кнопок
const unsigned long REPEAT_DELAY_MS = 500;  // задержка автоповтора + и -
const unsigned long REPEAT_INTERVAL_MS = 100; // темп автоповтора после задержки

// цель намотки
const unsigned long TARGET_DEFAULT = 7000; // витков, если в EEPROM ничего не сохранено
const unsigned long TARGET_MIN = 100;
const unsigned long TARGET_MAX = 99999;
const unsigned long STEP_TURNS = 100;      // шаг изменения цели кнопками + и -
const uint16_t TARGET_MAGIC = 0x7CE7;      // метка валидности сохранённой цели
const unsigned long EDIT_BLINK_MS = 700;   // мигание надписи в редакторе цели

// скорость вращения
const unsigned long RPM_WINDOW_MS = 250; // окно измерения оборотов для показа об/мин

// визуал
const unsigned long SPINNER_INTERVAL_MS = 180; // кадр анимации спиннера
const uint8_t BAR_COLS = 12;                   // сегментов в прогресс-баре

const int reedPin = 2;
const int resetPin = 3;
const int plusPin = 4;    // увеличить цель
const int minusPin = 5;   // уменьшить цель
const int okPin = 6;      // подтвердить цель
// =========================================================

struct TargetState
{
    uint16_t magic;
    unsigned long value;
};

// кнопка: состояния для антидребезга, событий нажатия и автоповтора
struct Button
{
    uint8_t pin;
    bool prevRaw = false;
    bool stable = false;
    bool prevStable = false;
    unsigned long lastRawChangeMs = 0;
    unsigned long pressStartMs = 0;
    unsigned long lastRepeatMs = 0;
};

Button btnReset;
Button btnPlus;
Button btnMinus;
Button btnOk;

volatile unsigned long turns = 0;

// последний фронт на герконе, время в микросекундах
volatile unsigned long lastEdgeUs = 0;
volatile uint8_t lastEdgeLevel = HIGH;

bool blSupported = false;
uint8_t blDuty = BL_DUTY_LOW;
bool blOnPhase = false;
unsigned long pwmCycleStart = 0;

bool sessionActive = false;       // геркон в сессии замыкания: от первого LOW до тишины при HIGH
unsigned long sessionFirstLowUs = 0;
unsigned long lastCountedUs = 0;  // micros() зачёта последнего оборота
bool ignoreReedUntilOpen = false; // после сброса не считать, пока геркон не разомкнётся

bool resetLongFired = false;

unsigned long targetTurns = TARGET_DEFAULT;
unsigned long editTarget = TARGET_DEFAULT;

// режим интерфейса: намотка или правка цели
const uint8_t MODE_WIND = 0;
const uint8_t MODE_EDIT = 1;
uint8_t uiMode = MODE_WIND;

unsigned long rpmPrevTurns = 0;
unsigned long rpmLastMs = 0;
unsigned long rpmSmoothed = 0;

unsigned long displayedTurns = 0; // что сейчас на экране
unsigned long displayedRpm = 0;
uint8_t shownCursorPhase = 255;
unsigned long shownEditValue = 0;
unsigned long lastDebugMs = 0;    // троттлинг отладочного вывода

// первая строка: 0 - бренд, 1 - прогресс-бар, 2 - катушка готова
const uint8_t L1_BRAND = 0;
const uint8_t L1_BAR = 1;
const uint8_t L1_DONE = 2;
uint8_t shownMode = 255;
uint8_t shownBarFull = 255;
uint8_t shownBarPartial = 255;

bool autoBright = false;

const char spinnerFrames[4] = {'|', '/', '-', '\\'};
unsigned long lastSpinMs = 0;
uint8_t spinFrame = 0;

void reedISR()
{
    lastEdgeLevel = digitalRead(reedPin);
    lastEdgeUs = micros();
}

// ============ встроенная диагностика шины ============

void i2cBusScan()
{
    Serial.println("I2C bus scan:");
    uint8_t found = 0;

    for (uint8_t addr = 1; addr < 127; addr++)
    {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0)
        {
            Serial.print("  device: 0x");
            Serial.println(addr, HEX);
            found++;
        }
    }

    if (found == 0)
        Serial.println("  no devices");
}

void debugReject(unsigned long closedUs)
{
    unsigned long now = millis();
    if (now - lastDebugMs < 250)
        return; // не засорять порт при серийных помехах
    lastDebugMs = now;

    Serial.print("Reed rejected: ");
    Serial.print(closedUs);
    Serial.println(" us");
}

// ==================== CGRAM-символы ====================
// 0 - иконка катушки, 1..7 - частичное заполнение полосы,
// полный сегмент - встроенный символ 0xFF

void defineCustomChars()
{
    uint8_t spool[8] = {
        0b01110, 0b10001, 0b10101, 0b10001,
        0b01110, 0b00000, 0b00000, 0b00000
    };
    lcd.createChar(0, spool);

    for (uint8_t lvl = 1; lvl <= 7; lvl++)
    {
        uint8_t rows[8];
        for (uint8_t r = 0; r < 8; r++)
            rows[r] = (r >= 8 - lvl) ? 0b11111 : 0b00000;
        lcd.createChar(lvl, rows);
    }
}

// ============== EEPROM: только цель намотки ==============
// счётчик витков не сохраняется и всегда стартует с нуля,
// в память пишется исключительно подтверждённая кнопкой OK цель

bool loadTarget(unsigned long &out)
{
    TargetState s;
    EEPROM.get(0, s);
    if (s.magic != TARGET_MAGIC)
        return false;
    if (s.value < TARGET_MIN || s.value > TARGET_MAX)
        return false;
    out = s.value;
    return true;
}

void saveTarget(unsigned long value)
{
    TargetState s;
    s.magic = TARGET_MAGIC;
    s.value = value;
    EEPROM.put(0, s);
}

// ======================================================

bool blHold = false;

// на время перерисовки ШИМ подсветки приостанавливается: бит подсветки
// ездит на шине внутри каждой записи библиотеки, и без паузы любая
// перерисовка в тусклом режиме давала бы вспышку на полную яркость
void lcdHoldBegin()
{
    if (blSupported && !blHold)
    {
        blHold = true;
        lcd.noBacklight();
    }
}

void lcdHoldEnd()
{
    blHold = false;
}

// hd44780 умеет только включать и выключать подсветку, диммирования
// у I2C-переходников нет, поэтому яркость задаём программным ШИМом
void backlightTick()
{
    if (!blSupported || blHold)
        return;

    unsigned long now = micros();

    if (now - pwmCycleStart >= PWM_PERIOD_US)
    {
        pwmCycleStart = now;
        blOnPhase = true;
        lcd.backlight();
    }
    else if (blOnPhase && now - pwmCycleStart >= PWM_PERIOD_US * blDuty / 100)
    {
        blOnPhase = false;
        lcd.noBacklight();
    }
}

// один оборот = одна сессия замыкания геркона. все фронты дребезга
// с промежутками меньше QUIET_US сливаются в одну сессию. сессия
// засчитывается, только если замыкание было достаточно долгим
// (MIN_PULSE_US отсеивает наводки) и после паузы между оборотами
// (MIN_TURN_GAP_US отсеивает вибрационные повторные срабатывания)
void pollReed()
{
    noInterrupts();
    unsigned long edgeUs = lastEdgeUs;
    uint8_t edgeLevel = lastEdgeLevel;
    interrupts();

    unsigned long now = micros();

    if (edgeLevel == HIGH)
        ignoreReedUntilOpen = false; // после сброса ждём реального размыкания

    if (edgeLevel == LOW)
    {
        if (ignoreReedUntilOpen || sessionActive)
            return;

        if (now - lastCountedUs < MIN_TURN_GAP_US)
            return; // слишком рано после зачёта: вибрация, не оборот

        sessionActive = true;
        sessionFirstLowUs = edgeUs;
    }
    else if (sessionActive)
    {
        if (now - edgeUs < QUIET_US)
            return; // дребезг ещё продолжается

        sessionActive = false;

        unsigned long closedUs = edgeUs - sessionFirstLowUs;

        if (closedUs >= MIN_PULSE_US)
        {
            lastCountedUs = now;
            noInterrupts();
            turns++;
            interrupts();
        }
        else
        {
            debugReject(closedUs);
        }
    }
}

// антидребезг сырого входа кнопки
void updateButton(Button &b, unsigned long now)
{
    bool raw = digitalRead(b.pin) == LOW;
    if (raw != b.prevRaw)
    {
        b.prevRaw = raw;
        b.lastRawChangeMs = now;
    }
    if (now - b.lastRawChangeMs >= DEBOUNCE_MS)
        b.stable = raw;
}

void logButtonEvent(const char *name, bool pressed)
{
    Serial.print(name);
    Serial.println(pressed ? " pressed" : " released");
}

// все кнопки разом: сброс и яркость, плюс/минус в редакторе цели,
// подтверждение. намотка идёт в любом режиме интерфейса
void pollButtons()
{
    unsigned long now = millis();

    // --- сброс: короткое - обнулить счёт, удержание - яркость,
    //     в редакторе цели - выход без сохранения ---
    updateButton(btnReset, now);
    bool resetPressed = btnReset.stable && !btnReset.prevStable;
    bool resetReleased = !btnReset.stable && btnReset.prevStable;
    if (resetPressed)
    {
        btnReset.pressStartMs = now;
        logButtonEvent("Reset", true);
    }
    if (resetReleased)
        logButtonEvent("Reset", false);

    if (btnReset.stable && !resetLongFired && uiMode == MODE_WIND &&
        now - btnReset.pressStartMs >= LONG_PRESS_MS)
    {
        resetLongFired = true;
        blDuty = (blDuty == BL_DUTY_LOW) ? BL_DUTY_HIGH : BL_DUTY_LOW;
        Serial.print("Brightness: ");
        Serial.print(blDuty);
        Serial.println("%");
    }

    if (resetReleased)
    {
        if (uiMode == MODE_EDIT)
        {
            uiMode = MODE_WIND;
            shownMode = 255;          // перерисовать первую строку
            displayedTurns = ~0UL;    // перерисовать вторую
        }
        else if (!resetLongFired)
        {
            noInterrupts();
            turns = 0;
            interrupts();
            sessionActive = false;
            ignoreReedUntilOpen = true; // магнит в зоне геркона не даст ложного оборота
        }
        resetLongFired = false;
    }
    btnReset.prevStable = btnReset.stable;

    // --- плюс: шаг цели, при удержании автоповтор ---
    updateButton(btnPlus, now);
    if (btnPlus.stable && !btnPlus.prevStable)
    {
        btnPlus.pressStartMs = now;
        btnPlus.lastRepeatMs = now;
        logButtonEvent("Plus", true);
        if (uiMode == MODE_EDIT && editTarget < TARGET_MAX)
            editTarget += STEP_TURNS;
    }
    else if (btnPlus.stable && uiMode == MODE_EDIT &&
             now - btnPlus.pressStartMs >= REPEAT_DELAY_MS &&
             now - btnPlus.lastRepeatMs >= REPEAT_INTERVAL_MS)
    {
        btnPlus.lastRepeatMs = now;
        if (editTarget < TARGET_MAX)
            editTarget += STEP_TURNS;
    }
    btnPlus.prevStable = btnPlus.stable;

    // --- минус: зеркально ---
    updateButton(btnMinus, now);
    if (btnMinus.stable && !btnMinus.prevStable)
    {
        btnMinus.pressStartMs = now;
        btnMinus.lastRepeatMs = now;
        logButtonEvent("Minus", true);
        if (uiMode == MODE_EDIT && editTarget > TARGET_MIN)
            editTarget -= STEP_TURNS;
    }
    else if (btnMinus.stable && uiMode == MODE_EDIT &&
             now - btnMinus.pressStartMs >= REPEAT_DELAY_MS &&
             now - btnMinus.lastRepeatMs >= REPEAT_INTERVAL_MS)
    {
        btnMinus.lastRepeatMs = now;
        if (editTarget > TARGET_MIN)
            editTarget -= STEP_TURNS;
    }
    btnMinus.prevStable = btnMinus.stable;

    // --- ок: открыть редактор цели, повторное - сохранить ---
    updateButton(btnOk, now);
    bool okPressed = btnOk.stable && !btnOk.prevStable;
    if (okPressed)
    {
        logButtonEvent("Ok", true);
        if (uiMode == MODE_WIND)
        {
            uiMode = MODE_EDIT;
            editTarget = targetTurns;
            shownEditValue = 0;       // заставит перерисовать значение цели
            shownCursorPhase = 255;
            drawLineEditLine1();
        }
        else
        {
            uiMode = MODE_WIND;
            targetTurns = editTarget;
            saveTarget(targetTurns);
            shownMode = 255;
            displayedTurns = ~0UL;
            Serial.print("Target: ");
            Serial.println(targetTurns);
        }
    }
    btnOk.prevStable = btnOk.stable;
}

// обороты в минуту: считаем дельту за окно и сглаживаем,
// чтобы цифры не прыгали при ручной намотке
void rpmTick(unsigned long currentTurns, unsigned long now)
{
    if (now - rpmLastMs < RPM_WINDOW_MS)
        return;

    unsigned long delta = currentTurns - rpmPrevTurns;
    rpmPrevTurns = currentTurns;
    unsigned long dt = now - rpmLastMs;
    rpmLastMs = now;

    unsigned long instRpm = delta * 60000UL / dt;
    rpmSmoothed = (rpmSmoothed * 3 + instRpm) / 4;
}

// 7 000 вместо 7000: число читается быстрее во время намотки
void formatTurns(unsigned long v, char *out, size_t n)
{
    if (v < 10000)
        snprintf(out, n, "%lu", v);
    else
        snprintf(out, n, "%lu %03lu", v / 1000, v % 1000);
}

void displayLine2(unsigned long value, unsigned long rpm)
{
    char tb[12];
    char buf[17];
    formatTurns(value, tb, sizeof(tb));
    lcdHoldBegin();
    snprintf(buf, sizeof(buf), "T:%s %4lurpm", tb, rpm);
    lcd.setCursor(0, 1);
    lcd.print(buf);
    lcdHoldEnd();
}

void drawLine1Brand()
{
    lcdHoldBegin();
    lcd.setCursor(0, 0);
    lcd.write((uint8_t)0);
    lcd.print(" PICKUP WINDER ");
    lcdHoldEnd();
}

void drawLine1Bar(unsigned long value)
{
    unsigned long sub = value * (BAR_COLS * 8UL) / targetTurns;
    if (sub > BAR_COLS * 8UL)
        sub = BAR_COLS * 8UL;
    uint8_t full = sub / 8;
    uint8_t partial = sub % 8;

    lcdHoldBegin();
    lcd.setCursor(0, 0);
    for (uint8_t i = 0; i < BAR_COLS; i++)
    {
        if (i < full)
            lcd.write((uint8_t)255);
        else if (i == full && partial > 0)
            lcd.write(partial);
        else
            lcd.print(' ');
    }

    unsigned long pct = value * 100 / targetTurns;
    if (pct > 100)
        pct = 100;
    char buf[6];
    snprintf(buf, sizeof(buf), "%3lu%%", pct);
    lcd.print(buf);
    lcdHoldEnd();
}

void drawLine1Done()
{
    lcdHoldBegin();
    lcd.setCursor(0, 0);
    lcd.write((uint8_t)0);
    lcd.print(" COIL COMPLETE ");
    lcdHoldEnd();
}

void drawLineEditLine1()
{
    lcdHoldBegin();
    lcd.setCursor(0, 0);
    lcd.write((uint8_t)0);
    lcd.print(" EDIT TARGET   ");
    lcdHoldEnd();
}

void drawLineEditLine(unsigned long value)
{
    char tb[12];
    char buf[17];
    formatTurns(value, tb, sizeof(tb));
    lcdHoldBegin();
    snprintf(buf, sizeof(buf), "New: %s      ", tb);
    lcd.setCursor(0, 1);
    lcd.print(buf);
    lcdHoldEnd();
}

void setup()
{
    pinMode(reedPin, INPUT_PULLUP);
    pinMode(resetPin, INPUT_PULLUP);
    pinMode(plusPin, INPUT_PULLUP);
    pinMode(minusPin, INPUT_PULLUP);
    pinMode(okPin, INPUT_PULLUP);

    Serial.begin(9600);

    Wire.begin();
    i2cBusScan();

    // дисплей при шатком контакте может не подняться с первого раза:
    // вместо остановки повторяем попытки каждую секунду, устройство
    // оживает само, как только контакт вернётся
    for (;;)
    {
        int status = lcd.begin(16, 2);
        if (status == 0)
            break;
        Serial.print("LCD init error: ");
        Serial.println(status);
        Serial.println("Check wiring, contrast pot, address 0x27/0x3F");
        delay(1000);
    }

    Serial.println("LCD init OK");

    // 400 кГц на шине: транзакции короче, ШИМ подсветки точнее и чаще
    Wire.setClock(400000);

    blSupported = (lcd.backlight() == 0);
    Serial.println(blSupported ? "Backlight PWM enabled" : "No backlight control");

    defineCustomChars();

    unsigned long saved = 0;
    if (loadTarget(saved))
    {
        targetTurns = saved;
        Serial.print("Target from EEPROM: ");
        Serial.println(targetTurns);
    }
    else
    {
        saveTarget(targetTurns);
        Serial.print("Target default: ");
        Serial.println(targetTurns);
    }

    rpmLastMs = millis();

    drawLine1Brand();
    shownMode = L1_BRAND;
    displayLine2(0, 0);

    attachInterrupt(digitalPinToInterrupt(reedPin), reedISR, CHANGE);
}

void loop()
{
    backlightTick();
    pollReed();
    pollButtons();

    unsigned long now = millis();

    noInterrupts();
    unsigned long currentTurns = turns;
    interrupts();

    rpmTick(currentTurns, now);

    // достижение плана намотки: полная яркость, чтобы было видно
    // через комнату; сброс возвращает обычную
    if (!autoBright && currentTurns >= targetTurns)
    {
        autoBright = true;
        if (blSupported)
            blDuty = BL_DUTY_HIGH;
    }
    else if (autoBright && currentTurns == 0)
    {
        autoBright = false;
        if (blSupported)
            blDuty = BL_DUTY_LOW;
    }

    if (uiMode == MODE_EDIT)
    {
        // надпись EDIT TARGET стоит неподвижно, мигает только курсор
        // после числа: без перерисовки всей строки, без мерцания
        if (editTarget != shownEditValue)
        {
            drawLineEditLine(editTarget);
            shownEditValue = editTarget;
            shownCursorPhase = 255; // курсор стёрт перерисовкой строки
        }

        uint8_t cursorPhase = (now / EDIT_BLINK_MS) & 1;
        if (cursorPhase != shownCursorPhase)
        {
            shownCursorPhase = cursorPhase;
            char tb[12];
            formatTurns(editTarget, tb, sizeof(tb));
            lcdHoldBegin();
            lcd.setCursor(5 + strlen(tb), 1);
            if (cursorPhase)
                lcd.write((uint8_t)255);
            else
                lcd.print(' ');
            lcdHoldEnd();
        }
    }
    else
    {
        // первая строка: бренд, прогресс-бар или завершение
        uint8_t mode = L1_BRAND;
        uint8_t barFull = 255;
        uint8_t barPartial = 255;

        if (currentTurns >= targetTurns)
            mode = L1_DONE;
        else if (currentTurns > 0)
        {
            mode = L1_BAR;
            unsigned long sub = currentTurns * (BAR_COLS * 8UL) / targetTurns;
            if (sub > BAR_COLS * 8UL)
                sub = BAR_COLS * 8UL;
            barFull = sub / 8;
            barPartial = sub % 8;
        }

        if (mode != shownMode || barFull != shownBarFull || barPartial != shownBarPartial)
        {
            if (mode == L1_BRAND)
                drawLine1Brand();
            else if (mode == L1_DONE)
                drawLine1Done();
            else
                drawLine1Bar(currentTurns);

            shownMode = mode;
            shownBarFull = barFull;
            shownBarPartial = barPartial;
        }

        // спиннер в свободной ячейке первой строки: крутится, пока
        // геркон ловит обороты. в режиме бара ячейка занята процентами
        if (now - lastSpinMs >= SPINNER_INTERVAL_MS && shownMode != L1_BAR)
        {
            lastSpinMs = now;
            spinFrame = (spinFrame + 1) & 3;
            lcdHoldBegin();
            lcd.setCursor(15, 0);
            if (sessionActive || rpmSmoothed > 0)
                lcd.print(spinnerFrames[spinFrame]);
            else
                lcd.print(' ');
            lcdHoldEnd();
        }

        // тахометр обновляет строку только при сдвиге на 5 об/мин:
        // так перерисовок в разы меньше и экран выглядит спокойнее
        unsigned long rpmDiff = rpmSmoothed > displayedRpm ? rpmSmoothed - displayedRpm
                                                           : displayedRpm - rpmSmoothed;
        if (currentTurns != displayedTurns || rpmDiff >= 5 ||
            (rpmSmoothed == 0 && displayedRpm != 0))
        {
            displayLine2(currentTurns, rpmSmoothed);
            displayedTurns = currentTurns;
            displayedRpm = rpmSmoothed;
        }
    }
}
