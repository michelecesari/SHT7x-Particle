/*
 * SHT7x.cpp - Library for Sensirion SHT71/SHT75 sensor
 * for Particle Photon (Wiring/Arduino compatible)
 *
 * Datasheet references SHT7x V5 (December 2011):
 *   §2   Interface Specifications
 *   §3   Communication with Sensor
 *   §4   Conversion of Signal Output
 */

#include "SHT7x.h"
#include "math.h"

// ════════════════════════════════════════════════════════════════════
//  Constructor
// ════════════════════════════════════════════════════════════════════

SHT7x::SHT7x(int pinData, int pinSck)
    : _pinData(pinData), _pinSck(pinSck),
      _temperature(0.0f), _humidity(0.0f), _dewPoint(0.0f),
      _lastError(SHT7x_OK)
{
}


// ════════════════════════════════════════════════════════════════════
//  Public API
// ════════════════════════════════════════════════════════════════════

int SHT7x::read()
{
    _lastError = SHT7x_OK;

    // ── Initialise pins ──────────────────────────────────────────────
    pinMode(_pinData, OUTPUT);
    pinMode(_pinSck,  OUTPUT);
    _dataHigh();

    // ── Reset serial interface (datasheet §3.4) ──────────────────────
    _softReset();

    // ── TEMPERATURE measurement ──────────────────────────────────────
    _startTransmission();
    if (!_sendCommand(CMD_MEASURE_TEMP)) {
        _lastError = SHT7x_ERR_ACK_T;
        return _lastError;
    }
    if (!_waitDataReady()) {
        _lastError = SHT7x_ERR_TIMEOUT;
        return _lastError;
    }
    int rawT = _read16bits();
    _temperature = _convertTemperature(rawT);

    // ── Reset and HUMIDITY measurement ───────────────────────────────
    _dataHigh();
    _softReset();
    _startTransmission();
    if (!_sendCommand(CMD_MEASURE_HUM)) {
        _lastError = SHT7x_ERR_ACK_H;
        return _lastError;
    }
    if (!_waitDataReady()) {
        _lastError = SHT7x_ERR_TIMEOUT;
        return _lastError;
    }
    int rawH = _read16bits();

    // ── Conversions and compensation (datasheet §4.1, §4.2, §4.4) ───
    _humidity = _convertHumidity(rawH, _temperature);
    _dewPoint = _computeDewPoint(_humidity, _temperature);

    return SHT7x_OK;
}


// ════════════════════════════════════════════════════════════════════
//  Bus primitives
// ════════════════════════════════════════════════════════════════════

void SHT7x::_sckHigh()  { digitalWrite(_pinSck,  HIGH); delay(1); }
void SHT7x::_sckLow()   { digitalWrite(_pinSck,  LOW);  delay(1); }
void SHT7x::_dataHigh() { digitalWrite(_pinData, HIGH); delay(1); }
void SHT7x::_dataLow()  { digitalWrite(_pinData, LOW);  delay(1); }


// ════════════════════════════════════════════════════════════════════
//  Sensirion protocol
// ════════════════════════════════════════════════════════════════════

/*
 * Connection Reset Sequence (datasheet §3.4):
 * DATA high, 9 clock pulses.
 */
void SHT7x::_softReset()
{
    pinMode(_pinData, OUTPUT);
    _dataHigh();
    for (int i = 0; i < 9; i++) {
        _sckHigh();
        _sckLow();
    }
}

/*
 * Transmission Start sequence (datasheet §3.2, Fig.7):
 * DATA falls while SCK is high → SCK low → SCK high → DATA rises.
 */
void SHT7x::_startTransmission()
{
    pinMode(_pinData, OUTPUT);
    _sckHigh();
    _dataLow();
    _sckLow();
    _sckHigh();
    _dataHigh();
    _sckLow();
}

/*
 * Sends an 8-bit command (3 address bits '000' + 5 command bits).
 * Waits for ACK (DATA pulled low by sensor after the 8th clock falling edge).
 * Returns true if ACK is valid (DATA == LOW).
 */
bool SHT7x::_sendCommand(uint8_t cmd)
{
    // Full command: 000 + 5 LSBs of cmd
    // Bits 7..0: A2 A1 A0 C4 C3 C2 C1 C0
    uint8_t fullCmd = cmd & 0x1F;  // address bits are already zero

    pinMode(_pinData, OUTPUT);

    for (int bit = 7; bit >= 0; bit--) {
        if ((fullCmd >> bit) & 0x01)
            _dataHigh();
        else
            _dataLow();
        _sckHigh();
        _sckLow();
    }

    // Read ACK: sensor pulls DATA LOW after the falling edge of the 8th clock
    _sckHigh();
    pinMode(_pinData, INPUT);
    int ack = digitalRead(_pinData);
    _sckLow();

    return (ack == LOW);
}

/*
 * Waits for the sensor to pull DATA LOW, signalling end of conversion.
 * Timeout: SHT7x_TIMEOUT_CYCLES × 10 ms.
 * Returns true if DATA goes LOW within the timeout.
 */
bool SHT7x::_waitDataReady()
{
    pinMode(_pinData, INPUT);
    for (int i = 0; i < SHT7x_TIMEOUT_CYCLES; i++) {
        delay(10);
        if (digitalRead(_pinData) == LOW)
            return true;
    }
    return false;
}

/*
 * Reads 16 measurement bits (2 bytes, MSB first) plus the CRC byte.
 * Sends ACK after each byte; CRC is requested but discarded to keep
 * the sensor communication state consistent.
 * Returns the raw 16-bit value (int).
 *
 * Note: SHT7x uses 14 bits for temperature and 12 bits for humidity,
 * both right-justified within the 16-bit result.
 */
int SHT7x::_read16bits()
{
    int value = 0;

    pinMode(_pinData, INPUT);

    // ── First byte (bits 15..8) ──────────────────────────────────────
    for (int bit = 15; bit >= 8; bit--) {
        _sckHigh();
        if (digitalRead(_pinData))
            value |= (1 << bit);
        _sckLow();
    }

    // ACK after first byte
    pinMode(_pinData, OUTPUT);
    _dataLow();
    _sckHigh();
    _sckLow();
    _dataHigh();

    // ── Second byte (bits 7..0) ──────────────────────────────────────
    pinMode(_pinData, INPUT);
    for (int bit = 7; bit >= 0; bit--) {
        _sckHigh();
        if (digitalRead(_pinData))
            value |= (1 << bit);
        _sckLow();
    }

    // ACK after second byte → requests the CRC byte
    pinMode(_pinData, OUTPUT);
    _dataLow();
    _sckHigh();
    _sckLow();
    _dataHigh();

    // ── Read and discard CRC (8 bits) ───────────────────────────────
    // Required to complete the communication sequence correctly
    pinMode(_pinData, INPUT);
    delay(100);
    for (int i = 0; i < 8; i++) {
        _sckHigh();
        _sckLow();
    }

    // Final ACK: DATA high = no-ACK, terminates the communication
    pinMode(_pinData, OUTPUT);
    _dataHigh();
    _sckHigh();
    _sckLow();

    return value;
}


// ════════════════════════════════════════════════════════════════════
//  Conversions (datasheet §4)
// ════════════════════════════════════════════════════════════════════

/*
 * Temperature conversion (datasheet §4.3, Table 8).
 * T = d1 + d2 * SOT
 * d2 = 0.01 (14-bit resolution), d1 depends on supply voltage.
 */
float SHT7x::_convertTemperature(int raw)
{
    float d1;

#if   SHT7x_VDD >= 4.75f
    d1 = -40.1f;
#elif SHT7x_VDD >= 3.75f
    d1 = -39.8f;
#elif SHT7x_VDD >= 3.25f
    d1 = -39.7f;
#elif SHT7x_VDD >= 2.75f
    d1 = -39.6f;
#else
    d1 = -39.4f;
#endif

    const float d2 = 0.01f;   // 14-bit resolution
    float t = d1 + d2 * (float)raw;
    return roundf(t * 100.0f) / 100.0f;   // round to 2 decimal places
}

/*
 * Humidity conversion (datasheet §4.1 + §4.2, Table 6 + Table 7).
 * RH_linear = c1 + c2*SO + c3*SO²          (12-bit)
 * RH_true   = (T - 25) * (t1 + t2*SO) + RH_linear  (temperature compensation)
 * Values above 99%RH are clamped to 100%RH (datasheet §4.1).
 */
float SHT7x::_convertHumidity(int raw, float tempC)
{
    // 12-bit coefficients (datasheet Table 6)
    const float c1 = -2.0468f;
    const float c2 =  0.0367f;
    const float c3 = -1.5955e-6f;

    float rhLin = c1 + c2 * (float)raw + c3 * (float)raw * (float)raw;

    // Temperature compensation coefficients (datasheet Table 7, 12-bit)
    const float t1 = 0.01f;
    const float t2 = 0.00008f;

    float rhTrue = (tempC - 25.0f) * (t1 + t2 * (float)raw) + rhLin;

    if (rhTrue > 100.0f) rhTrue = 100.0f;
    if (rhTrue <   0.0f) rhTrue =   0.0f;

    return rhTrue;
}

/*
 * Dew point calculation (datasheet §4.4, Table 9).
 * Magnus approximation, valid for 0–50°C above water:
 *   Tn = 243.12 °C,  m = 17.62
 */
float SHT7x::_computeDewPoint(float rh, float tempC)
{
    const float Tn = 243.12f;
    const float m  = 17.62f;

    if (rh <= 0.0f) return -99.0f;   // guard against log(0)

    float lnRh = log(rh / 100.0f);
    float mT   = m * tempC / (Tn + tempC);
    float td   = Tn * (lnRh + mT) / (m - lnRh - mT);

    return roundf(td * 100.0f) / 100.0f;
}
