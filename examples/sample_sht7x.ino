/*
 * esempio_sht7x.ino
 *
 * Usage example for the SHT7x library on Particle Photon.
 * Functional equivalent of the original temperatura_umidità.ino,
 * with all low-level protocol logic hidden inside the library.
 *
 * Hardware wiring:
 *   SHT7x pin 1 (SCK)  → D1
 *   SHT7x pin 4 (DATA) → D0  (with 10kΩ pull-up to 3.3V)
 *   SHT7x pin 2 (VDD)  → D2  (powered via GPIO, optional)
 *   SHT7x pin 3 (GND)  → GND
 */

#include "SHT7x.h"
#include "MQTT/MQTT.h"

// ── Sensor: DATA=D0, SCK=D1 ─────────────────────────────────────────────────
SHT7x sht(D0, D1);

// ── MQTT ─────────────────────────────────────────────────────────────────────
void callback(char* topic, byte* payload, unsigned int length);
byte server[] = { 192, 168, 0, 7 };
MQTT client(server, 1883, callback);

int L = 0;


// ════════════════════════════════════════════════════════════════════════════
void setup()
{
    // Network
    IPAddress myAddress(192, 168, 0, 6);
    IPAddress netmask(255, 255, 255, 0);
    IPAddress gateway(192, 168, 0, 1);
    IPAddress dns(192, 168, 0, 1);
    WiFi.setStaticIP(myAddress, netmask, gateway, dns);
    WiFi.useStaticIP();
    WiFi.selectAntenna(ANT_EXTERNAL);

    RGB.control(true);
    RGB.color(0, 0, 0);

    // Boiler relay
    pinMode(D3, OUTPUT);
    digitalWrite(D3, LOW);

    // Sensor power via GPIO
    pinMode(D2, OUTPUT);
    digitalWrite(D2, LOW);

    // MQTT
    client.connect("sparkclient");
    if (client.isConnected()) {
        client.subscribe("sensore");
    }
}


// ════════════════════════════════════════════════════════════════════════════
void misura()
{
    // Power up sensor and wait for stabilisation (datasheet §3.1: min 11ms)
    digitalWrite(D2, HIGH);
    delay(1000);

    // ── Single call: the entire protocol is handled inside the library ────────
    int err = sht.read();

    if (err == SHT7x_OK) {
        float temperatura = sht.temperature();
        float umidita     = sht.humidity();
        // float rugiada  = sht.dewPoint();  // available if needed

        int hstatus = 1;
        String payload = "{\"idx\":12,\"nvalue\":0,\"svalue\":\""
                         + String(temperatura) + ";"
                         + String((int)umidita) + ";"
                         + String(hstatus) + "\"}";
        client.publish("domoticz/in", payload);
    } else {
        Particle.publish("SHT7x_error", String(err));
    }

    // Power down sensor
    pinMode(D0, OUTPUT);
    digitalWrite(D0, LOW);
    digitalWrite(D1, LOW);
    digitalWrite(D2, LOW);
}


// ════════════════════════════════════════════════════════════════════════════
void callback(char* topic, byte* payload, unsigned int length)
{
    char p[length + 1];
    memcpy(p, payload, length);
    p[length] = NULL;
    String message(p);

    if (message.equals("accendi")) {
        digitalWrite(D3, HIGH);
        client.publish("domoticz/in", "caldaia accesa");
    } else if (message.equals("spegni")) {
        digitalWrite(D3, LOW);
        client.publish("domoticz/in", "caldaia spenta");
    }
}


void reconnect()
{
    client.connect("sparkclient");
    client.subscribe("sensore");
}


// ════════════════════════════════════════════════════════════════════════════
void loop()
{
    if (!client.isConnected()) {
        reconnect();
    }

    delay(5000);
    L++;
    if (L == 25) {          // measure every ~5 minutes
        misura();
        L = 0;
    }
    delay(5000);
    client.loop();
}
