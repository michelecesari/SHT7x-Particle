/*
 * SHT7x.h - Library for Sensirion SHT71/SHT75 sensor
 * for Particle Photon (Wiring/Arduino compatible)
 *
 * Sensirion proprietary 2-wire serial protocol.
 * Supports temperature, humidity and dew point readings.
 *
 * Minimal usage:
 *   SHT7x sht(D0, D1);   // DATA, SCK
 *   sht.read();
 *   float t = sht.temperature();
 *   int   h = sht.humidity();
 */

#ifndef SHT7x_H
#define SHT7x_H

#include "Particle.h"

// ── Supply voltage (used for d1 in temperature conversion) ──────────────────
// Supported values: 5.0, 4.0, 3.5, 3.0, 2.5  (default 3.3V → uses 3.0 coefficients)
#ifndef SHT7x_VDD
  #define SHT7x_VDD 3.3f
#endif

// ── Measurement wait timeout: cycles of 10ms (default 1000 = 10 seconds) ───
#ifndef SHT7x_TIMEOUT_CYCLES
  #define SHT7x_TIMEOUT_CYCLES 1000
#endif

// ── Error codes returned by read() ──────────────────────────────────────────
#define SHT7x_OK           0
#define SHT7x_ERR_ACK_T   1   // ACK not received after temperature command
#define SHT7x_ERR_ACK_H   2   // ACK not received after humidity command
#define SHT7x_ERR_TIMEOUT  3   // Timeout waiting for measurement to complete


class SHT7x {
public:
    /*
     * Constructor.
     * @param pinData  Data pin  (e.g. D0) – open-drain, requires external 10kΩ pull-up
     * @param pinSck   Clock pin (e.g. D1)
     */
    SHT7x(int pinData, int pinSck);

    /*
     * Performs a full measurement (temperature + humidity).
     * Internally: reset → start → command → wait → read × 2.
     * Must be called before reading temperature() / humidity() / dewPoint().
     *
     * @return SHT7x_OK or one of the SHT7x_ERR_* codes
     */
    int read();

    /*
     * Temperature in °C (available after read()).
     * Datasheet §4.3 formula, d1 selected based on SHT7x_VDD, d2=0.01 (14-bit).
     */
    float temperature() const { return _temperature; }

    /*
     * Relative humidity in %RH (available after read()).
     * Datasheet §4.1 linearised formula + temperature compensation §4.2.
     */
    float humidity() const { return _humidity; }

    /*
     * Dew point in °C (available after read()).
     * Magnus approximation, valid for 0–50°C above water.
     */
    float dewPoint() const { return _dewPoint; }

    /*
     * Returns the last error code (useful to inspect after read()).
     */
    int lastError() const { return _lastError; }

private:
    int _pinData;
    int _pinSck;

    float _temperature;
    float _humidity;
    float _dewPoint;
    int   _lastError;

    // ── Bus primitives ───────────────────────────────────────────────────────
    void  _sckHigh();
    void  _sckLow();
    void  _dataHigh();
    void  _dataLow();

    // ── Sensirion protocol ───────────────────────────────────────────────────
    void  _softReset();
    void  _startTransmission();
    bool  _sendCommand(uint8_t cmd);   // returns true if ACK received
    bool  _waitDataReady();
    int   _read16bits();               // reads 2 data bytes + requests CRC (discarded)

    // ── Conversions (datasheet §4) ───────────────────────────────────────────
    float _convertTemperature(int raw);
    float _convertHumidity(int raw, float tempC);
    float _computeDewPoint(float rh, float tempC);

    // ── Command constants (datasheet Table 4) ────────────────────────────────
    static const uint8_t CMD_MEASURE_TEMP = 0x03;  // 000 00011
    static const uint8_t CMD_MEASURE_HUM  = 0x05;  // 000 00101
};

#endif // SHT7x_H
