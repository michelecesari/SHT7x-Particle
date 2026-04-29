# SHT7x Library for Particle Photon

Arduino/Wiring-compatible library for the **Sensirion SHT71 / SHT75** humidity and temperature sensor, written for the **Particle Photon**.

The sensor uses a proprietary 2-wire serial protocol (not I²C), which is implemented here entirely in software (bit-banging).

---

## Features

- Temperature reading in °C
- Relative humidity reading in %RH (linearised + temperature compensated)
- Dew point calculation
- Error codes for ACK failures and measurement timeout
- Configurable supply voltage (affects temperature conversion coefficient)
- Configurable measurement timeout

---

## Hardware Wiring

| SHT7x Pin | Name | Connect to |
|:---------:|------|------------|
| 1 | SCK  | D1 (or any GPIO) |
| 2 | VDD  | 3.3V (or a GPIO for software power control) |
| 3 | GND  | GND |
| 4 | DATA | D0 (or any GPIO) + **10kΩ pull-up to 3.3V** |

> The DATA line is open-drain: the external 10kΩ pull-up resistor is **required**.

---

## Installation

Copy `SHT7x.h` and `SHT7x.cpp` into your Particle project folder, then include the header in your sketch:

```cpp
#include "SHT7x.h"
```

---

## Usage

```cpp
#include "SHT7x.h"

// Instantiate with DATA pin, SCK pin
SHT7x sht(D0, D1);

void loop() {
    int err = sht.read();

    if (err == SHT7x_OK) {
        float t = sht.temperature();  // °C
        float h = sht.humidity();     // %RH
        float d = sht.dewPoint();     // °C
    } else {
        // handle error — see error codes below
    }
}
```

---

## API Reference

### Constructor

```cpp
SHT7x sht(int pinData, int pinSck);
```

### Methods

| Method | Returns | Description |
|--------|---------|-------------|
| `sht.read()` | `int` | Performs a full measurement. Call this first. |
| `sht.temperature()` | `float` | Temperature in °C (available after `read()`) |
| `sht.humidity()` | `float` | Relative humidity in %RH (available after `read()`) |
| `sht.dewPoint()` | `float` | Dew point in °C (available after `read()`) |
| `sht.lastError()` | `int` | Last error code |

### Error codes

| Code | Value | Meaning |
|------|:-----:|---------|
| `SHT7x_OK` | 0 | Success |
| `SHT7x_ERR_ACK_T` | 1 | No ACK received after temperature command |
| `SHT7x_ERR_ACK_H` | 2 | No ACK received after humidity command |
| `SHT7x_ERR_TIMEOUT` | 3 | Timeout waiting for measurement to complete |

---

## Configuration

You can override defaults by defining these macros **before** the `#include`:

```cpp
#define SHT7x_VDD 3.3f              // Supply voltage (default: 3.3V)
                                    // Accepted: 5.0, 4.0, 3.5, 3.0, 2.5
#define SHT7x_TIMEOUT_CYCLES 1000   // Timeout in units of 10ms (default: 10s)
#include "SHT7x.h"
```

---

## Datasheet Reference

All conversion formulas and communication sequences follow the official **Sensirion SHT7x Datasheet V5 (December 2011)**:

- §3.2 — Transmission Start sequence
- §3.3 — Measurement sequence
- §3.4 — Connection Reset sequence
- §4.1 — Humidity conversion (linearisation)
- §4.2 — Temperature compensation of humidity
- §4.3 — Temperature conversion
- §4.4 — Dew point calculation (Magnus approximation)

---

## Notes

- The SHT7x protocol is **not I²C**, despite the similar appearance.
- Keep the DATA and SCK lines **shorter than 10cm** or route VDD/GND between them to avoid crosstalk (datasheet §1.8).
- To avoid self-heating, do not measure more than **once per second** at 12-bit resolution (datasheet §3.3).
- If the sensor is powered via a GPIO (as in the example), wait at least **11ms** after power-up before sending commands (datasheet §3.1).

---

## License

MIT License — free to use, modify and distribute.
