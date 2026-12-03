const WebSocket = require('ws');
const mqtt = require('mqtt');
const admin = require('firebase-admin');

// --- 1. FIREBASE ADMIN INICIALIZÁLÁSA ---
const serviceAccount = require('./firebase-key.json');

admin.initializeApp({
    credential: admin.credential.cert(serviceAccount),
    databaseURL: "https://szakdolgozat-36eb8-default-rtdb.europe-west1.firebasedatabase.app/"
});

const db = admin.database();
console.log("🔥 Firebase Admin inicializálva!");

// --- 2. WEBSOCKET SZERVER A DASHBOARD SZÁMÁRA ---
const WS_PORT = 8080;
const wss = new WebSocket.Server({ port: WS_PORT });
console.log(`🌐 WebSocket szerver fut a ${WS_PORT}-as porton.`);

wss.on('connection', (ws) => {
    ws.isAlive = true;
    console.log("🟢 Új Dashboard kliens csatlakozott!");

    ws.on('pong', () => {
        ws.isAlive = true;
    });

    ws.on('close', () => {
        console.log("⚪ Egy Dashboard kliens lecsatlakozott.");
    });
});

// 30 másodperces Heartbeat (halott kapcsolatok takarítása)
const heartbeatInterval = setInterval(() => {
    wss.clients.forEach((ws) => {
        if (ws.isAlive === false) return ws.terminate();
        ws.isAlive = false;
        ws.ping();
    });
}, 30000);

wss.on('close', () => {
    clearInterval(heartbeatInterval);
});

// --- 3. MQTT KLIENS (ADATFOGADÁS AZ ESP32-TŐL) ---
const MQTT_BROKER = 'mqtt://broker.emqx.io';
const MQTT_TOPIC = 'szakdolgozat/sensor/dht22';

const mqttClient = mqtt.connect(MQTT_BROKER);

mqttClient.on('connect', () => {
    console.log(`📡 Csatlakozva az MQTT brókerhez (${MQTT_BROKER})`);
    mqttClient.subscribe(MQTT_TOPIC, (err) => {
        if (!err) {
            console.log(`📥 Feliratkozva a csatornára: ${MQTT_TOPIC}`);
        } else {
            console.error("🔴 MQTT feliratkozási hiba:", err);
        }
    });
});

mqttClient.on('reconnect', () => {
    console.log("🔄 Újracsatlakozás az MQTT brókerhez...");
});

mqttClient.on('error', (err) => {
    console.error("🔴 MQTT hiba:", err);
});

// Amikor új mérési adat érkezik az ESP32-től
mqttClient.on('message', (topic, message) => {
    const dataString = message.toString();

    // A) Azonnali továbbítás (Broadcast) a megnyitott weboldalak felé
    wss.clients.forEach((client) => {
        if (client.readyState === WebSocket.OPEN) {
            client.send(dataString);
        }
    });

    // B) Idősoros (Time-Series) mentés a Firebase felhőbe
    try {
        const jsonData = JSON.parse(dataString);

        if (jsonData.type === 'sensor_data') {
            const now = new Date();
            const dateFolder = now.toISOString().split('T')[0];
            const timeFolder = now.toLocaleTimeString('hu-HU').replace(/:/g, '-');

            const exactRef = db.ref(`sensor_logs/ESP32_Nappali/${dateFolder}/${timeFolder}`);

            const cleanDataToSave = {
                hőmérséklet: jsonData.temperature,
                pára: jsonData.humidity,
                hűtés_aktív: Boolean(jsonData.relay)
            };

            exactRef.set(cleanDataToSave)
                .then(() => {
                    console.log(`☁️ Adat mentve: ${dateFolder} -> ${timeFolder} (${jsonData.temperature}°C, ${jsonData.humidity}%)`);
                })
                .catch((err) => {
                    console.error("🔴 Firebase mentési hiba:", err);
                });
        }
    } catch (error) {
        console.error("🔴 Hiba: A beérkező MQTT csomag nem érvényes JSON formátum.");
    }
});