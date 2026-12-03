#include <WiFi.h>
#include <PubSubClient.h>
#include "DHT.h"
#include <ArduinoJson.h>

// --- HÁLÓZATI ÉS MQTT BEÁLLÍTÁSOK ---
const char* ssid = "Szabolcs iPhone-ja";
const char* password = "Igen1234";
const char* mqtt_server = "broker.emqx.io";
const int mqtt_port = 1883;
const char* mqtt_topic = "szakdolgozat/sensor/dht22";

// --- HARDVER LÁBAK ÉS HATÁRÉRTÉK ---
#define DHTPIN 10
#define DHTTYPE DHT22
#define RELAY_PIN 5
#define TEMP_THRESHOLD 25.0 // Bekapcsolási küszöb (°C)

// Ha a relé modulod fordított logikájú (Active-LOW), cseréld fel a HIGH és LOW értékeket!
#define RELAY_ON HIGH
#define RELAY_OFF LOW

// --- IDŐZÍTŐK ---
const unsigned long sendInterval = 2000;      // Mintavételezés (2 mp)
const unsigned long reconnectInterval = 5000; // MQTT újracsatlakozási próba (5 mp)
const unsigned long timeoutInterval = 60000;  // Watchdog limit (60 mp)

unsigned long lastMsgTime = 0;
unsigned long lastReconnectAttempt = 0;
unsigned long lastConnectedTime = 0;
bool isRelayActive = false;

DHT dht(DHTPIN, DHTTYPE);
WiFiClient espClient;
PubSubClient mqttClient(espClient);

void setup() {
    Serial.begin(115200);
    dht.begin();

    // Relé inicializálása kikapcsolt állapotban
    pinMode(RELAY_PIN, OUTPUT);
    digitalWrite(RELAY_PIN, RELAY_OFF);

    // Wi-Fi csatlakozás (maximum 15 mp várakozás, hogy ne akadjon el a rendszer)
    Serial.print("Csatlakozás a Wi-Fi hálózathoz: ");
    Serial.println(ssid);
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);

    unsigned long wifiStart = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < 15000) {
        delay(500);
        Serial.print(".");
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\nWi-Fi csatlakoztatva! IP: " + WiFi.localIP().toString());
    } else {
        Serial.println("\nWi-Fi nem elérhető, a Watchdog figyeli a kapcsolatot.");
    }

    mqttClient.setServer(mqtt_server, mqtt_port);
    lastConnectedTime = millis();
}

void tryMqttReconnect() {
    if (WiFi.status() != WL_CONNECTED) return;

    // Egyedi kliensazonosító, hogy a publikus bróker ne dobja le ütközés miatt
    String clientId = "ESP32_Szakdolgozat_" + String(random(1000, 9999));
    Serial.print("MQTT csatlakozás próbálkozás...");

    if (mqttClient.connect(clientId.c_str())) {
        Serial.println(" Sikeres!");
    } else {
        Serial.print(" Sikertelen, hibakód: ");
        Serial.println(mqttClient.state());
    }
}

void checkWatchdog() {
    if (WiFi.status() == WL_CONNECTED && mqttClient.connected()) {
        lastConnectedTime = millis();
    } else if (millis() - lastConnectedTime > timeoutInterval) {
        Serial.println("Kritikus hiba: 60 mp óta nincs kapcsolat. Wi-Fi modem leállítása...");
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
        delay(1500);
        Serial.println("Rendszer újraindítása tiszta lappal!");
        ESP.restart();
    }
}

void loop() {
    // 1. Kapcsolat fenntartása (nem blokkoló)
    if (mqttClient.connected()) {
        mqttClient.loop();
    } else if (millis() - lastReconnectAttempt > reconnectInterval) {
        lastReconnectAttempt = millis();
        tryMqttReconnect();
    }

    // 2. Hardveres Watchdog ellenőrzése
    checkWatchdog();

    // 3. Szenzorolvasás, Edge relévezérlés és MQTT publikálás 2 másodpercenként
    if (millis() - lastMsgTime >= sendInterval) {
        lastMsgTime = millis();

        float temperature = dht.readTemperature();
        float humidity = dht.readHumidity();

        if (isnan(temperature) || isnan(humidity)) {
            Serial.println("Hiba: Nem sikerült kiolvasni a DHT22 szenzort!");
            return;
        }

        // LOKÁLIS DÖNTÉSHOZATAL (Edge Computing - internet nélkül is fut)
        if (temperature > TEMP_THRESHOLD) {
            digitalWrite(RELAY_PIN, RELAY_ON);
            isRelayActive = true;
            Serial.println("Hőmérséklet > 25°C -> Relé BEKAPCSOLVA (Hűtés aktív)");
        } else {
            digitalWrite(RELAY_PIN, RELAY_OFF);
            isRelayActive = false;
            Serial.println("Hőmérséklet ideális -> Relé KIKAPCSOLVA");
        }

        // JSON csomag összeállítása és elküldése MQTT-n
        if (mqttClient.connected()) {
            StaticJsonDocument<256> doc;
            doc["type"] = "sensor_data";
            doc["temperature"] = temperature;
            doc["humidity"] = humidity;
            doc["relay"] = isRelayActive;

            char jsonBuffer[256];
            serializeJson(doc, jsonBuffer);

            if (mqttClient.publish(mqtt_topic, jsonBuffer)) {
                Serial.print("MQTT elküldve: ");
                Serial.println(jsonBuffer);
            } else {
                Serial.println("Hiba az MQTT üzenet küldésekor!");
            }
        }
    }
}