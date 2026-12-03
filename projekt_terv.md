# Féléves IoT csapatprojekt javaslat

**Csapatnév:** SmartNode IoT
**Tagok:**
Kéninger Szabolcs BY7UPE

---

## 1. A probléma és a célcsoport
> **Instrukció:** Milyen valós, mindennapi (okosotthon, egészség), ipari, logisztikai vagy mezőgazdasági problémát old meg a rendszer? Ki fogja használni, kinek a munkáját vagy életét könnyíti meg? (3-4 mondat)

A kis- és középvállalkozások telephelyein, szerverhelyiségeiben, valamint az okosotthonokban a hőmérséklet és páratartalom valós idejű felügyelete, naplózása és az azonnali hűtési beavatkozás sokszor csak drága, zárt ipari SCADA rendszerekkel valósítható meg. A rendszerünk célcsoportját a létesítményüzemeltetők és a tudatos otthoni felhasználók alkotják. Számukra kínálunk egy nyílt forráskódú technológiákra épülő, költséghatékony IoT megoldást, amely automatikusan szabályozza a hűtést, felhőben archiválja az adatokat, és böngészőben futó mesterséges intelligenciával jelzi a rendellenes kiugrásokat.

## 2. Értékajánlat
> **Instrukció:** Miért hasznosabb, gyorsabb vagy jobb a ti megoldásotok a jelenlegi, hagyományos folyamatoknál? Milyen adat alapú döntést támogat?

A megoldásunk kettős, eseményvezérelt kommunikációs modellt alkalmaz: az eszközoldalon a könnyűsúlyú, ipari szabványú **MQTT** protokollt használja, a webes felület felé pedig alacsony késleltetésű **WebSocket** adatfolyamot biztosít a hagyományos, lassú HTTP lekérdezések helyett. A kritikus beavatkozás lokálisan (Edge rétegben), közvetlenül a mikrokontrolleren történik, így a hűtésvezérlés internetkimaradás esetén sem áll le. A webes Dashboard nem csupán jelenlegi és történeti grafikonokat mutat, hanem külső meteorológiai API-val (Open-Meteo) való szenzorfúzióval energiahatékony szellőztetési javaslatokat ad, miközben egy kliensoldali **Brain.js LSTM neurális hálózat** előrejelzi a következő mérési értéket és észleli a hirtelen hőmérsékleti anomáliákat.

## 3. Tervezett hardver komponensek
> **Fontos:** A projekt tudatosan egyszerű hardverrel induljon, a hangsúly a stabil adatúton és az architektúrán van!

### Szenzorok (Sense)
* **ESP32-C3 mikrokontroller:** A rendszer központi vezérlőegysége, amely Wi-Fi kapcsolaton keresztül kommunikál az MQTT brókerrel és futtatja a lokális vezérlési logikát.
* **DHT22 (AM2302) digitális hőmérséklet- és páratartalom-szenzor (GPIO 10):** 2 másodpercenkénti, nem blokkoló mintavételezéssel szolgáltatja a beltéri klímaadatokat a felügyelethez, a riasztásokhoz és az automatikus beavatkozáshoz.

### Aktuátorok (Act)
* **1 csatornás, optocsatolós 5V-os relé modul High/Low trigger jumperrel (vagy 3,3V-os relé modul) + 5V DC kisméretű ventilátor (GPIO 5):** Túlmelegedés esetén a relé fizikailag zárja a hűtőventilátor áramkörét, a beépített visszajelző LED és kapcsolási hang pedig közvetlenül is jelzi a működést.
* **Érintésvédelmi és biztonsági megfontolások:** A prototípus kizárólag törpefeszültségű (5V DC) fogyasztót kapcsol; 230V-os hálózati áram bekötése asztali tesztkörnyezetben szigorúan tilos. A relé modul optocsatolója és védődiódája galvanikusan és túlfeszültség ellen is védi az ESP32 3,3V-os GPIO lábát.

## 4. Tervezett adatút
> **Instrukció:** Szövegesen vagy listában vázoljátok fel, hogyan jut el az adat a szenzortól a megjelenítésig és a visszacsatolásig. (pl. BME280 -> ESP32 -> MQTT -> Raspberry Pi / Node-RED -> ThingsBoard dashboard)

1. **Adatgyűjtés és lokális visszacsatolás (Edge):** DHT22 szenzor (GPIO 10) -> ESP32 (`esp32_mqtt_rele.ino`). A mikrokontroller 2 másodpercenként kiolvassa a hőmérsékletet és a páratartalmat, és helyben azonnal dönt a relé (GPIO 5) kapcsolásáról.
2. **Publikálás (MQTT):** ESP32 (`PubSubClient`) -> MQTT Bróker (`broker.emqx.io`, 1883-as port) -> JSON üzenet publikálása a `szakdolgozat/sensor/dht22` csatornára (tartalmazza a hőmérsékletet, páratartalmat és a relé aktuális `true`/`false` állapotát).
3. **Központi feldolgozás (Node.js híd):** A `mqtt_server.js` backend feliratkozik a fenti MQTT topicra, és minden beérkező mérést párhuzamosan két irányba továbbít.
4. **Felhőalapú archiválás:** Node.js (`firebase-admin`, Zero-Trust `firebase-key.json` hitelesítés) -> Google Firebase Realtime Database, idősoros (Time-Series) hierarchiában (`sensor_logs/ESP32_Nappali/dátum/időpont`).
5. **Valós idejű megjelenítés és analitika:** Node.js WebSocket szerver (8080-as port) -> Webes Dashboard (`index.html`), amely élőben frissíti a KPI kártyákat, a Relé Aktuátor állapotjelzőt, a Chart.js grafikonokat (vonal, oszlop, műszer), a kinti időjárás-alapú tanácsadót (Open-Meteo API) és a Brain.js LSTM neurális hálózatot.

## 5. Automatizált működési szabály
> **Instrukció:** Írjatok le legalább egy olyan feltételt, amikor a rendszer emberi beavatkozás nélkül, lokálisan (edge rétegben) vagy a felhőben döntést hoz!
* *Példa:* "HA a talajnedvesség 30% alá esik ÉS az esőérzékelő nem jelez csapadékot, AKKOR a relé 10 percre bekapcsolja az öntözést."

* **Elsődleges lokális szabály (Edge réteg – ESP32):** HA a DHT22 szenzor által mért beltéri hőmérséklet meghaladja a 25,0 °C-ot, AKKOR az ESP32 emberi beavatkozás és internetkapcsolat nélkül, közvetlenül bekapcsolja a GPIO 5 lábra kötött relét (elindítja a hűtést), és az aktív állapotot továbbítja a szerver felé. HA a hőmérséklet 25,0 °C-ra vagy az alá csökken, AKKOR a relé automatikusan kikapcsol.
* **Kiegészítő kliensoldali szabályok (Dashboard):** HA a beltéri hőmérséklet 24,0 °C felett van ÉS az Open-Meteo API által mért kinti hőmérséklet alacsonyabb a bentinél, AKKOR a rendszer aktív szellőztetési javaslatot jelenít meg. HA a Brain.js neurális hálózat tanulási hibája (Loss) meghaladja a 0,05-ös küszöböt, AKKOR a felület vizuális anomália-riasztást ad.

## 6. Kockázatkezelés
> **Instrukció:** Nevezzetek meg legalább két technikai (pl. instabil Wi-Fi, korlátozott felhő-erőforrás) vagy projektmenedzsment (pl. késő alkatrész) kockázatot, és a kezelésük módját!

1. **Instabil Wi-Fi vagy lefagyó rádiómodul (Technikai):** Hálózati szakadáskor az ESP32 Wi-Fi modemje beragadhat, megszakítva az adatátvitelt. *Kezelés:* Nem blokkoló, 5 másodpercenkénti MQTT újracsatlakozási ciklus és egy 60 másodperces hardveres Watchdog beépítése (`WiFi.disconnect(true)`, `WiFi.mode(WIFI_OFF)`, majd `ESP.restart()`). A lokális relévezérlés a kapcsolat megszakadása alatt is zavartalanul fut tovább.
2. **Publikus MQTT bróker túlterhelése vagy hálózati port-blokkolás (Technikai):** Bizonyos publikus tesztbrókerek (pl. `test.mosquitto.org`) vagy tűzfalak `ECONNRESET` hibával bontják a kapcsolatot. *Kezelés:* Stabil publikus bróker (`broker.emqx.io`) használata véletlenszerűen generált egyedi kliensazonosítóval, valamint helyi Eclipse Mosquitto bróker futtatásának lehetősége zárt hálózati bemutató esetére.
3. **Böngésző memóriatúlcsordulása és beragadó WebSocket kapcsolatok (Technikai):** A 2 másodpercenként érkező folyamatos adatfolyam hosszabb futásnál lassíthatja a kliensoldalt. *Kezelés:* FIFO csúszóablak algoritmus (maximum 20 megjelenített pont a Chart.js grafikonokon és 10 pont az AI tanítóadatában), a Node.js szerveren pedig 30 másodperces Ping/Pong Heartbeat és a kliensen 3 másodperces automatikus újracsatlakozás.
4. **Hardveralkatrészek késése vagy elérhetetlensége fejlesztés közben (Projektmenedzsment):** A relé modul beszerzése vagy a fizikai panel hiánya hátráltathatja a szoftveres tesztelést. *Kezelés:* Egy Node.js alapú virtuális ESP32 MQTT szimulátor (`teszt_esp32.js`) elkészítése, amely a valós JSON formátumban, 22,0 °C és 27,5 °C között hullámzó tesztadatokkal és reléállapotokkal validálja a teljes adatutat (MQTT -> Node.js -> Firebase -> Dashboard).

## 7. Első mérföldkő (MVP) az 5. hét végére
> **Instrukció:** Mi az a legkisebb, működő, tesztelhető verzió (Minimum Viable Product), amit az 5. hét végére garantáltan be tudtok mutatni? (Ne ígérjetek túl sokat, a stabil alap a fontos!)

Az 5. hét végére bemutatjuk a teljes, stabil alap-adatutat és a lokális automatizálást: az ESP32 (vagy tesztüzemben a virtuális MQTT szimulátor) 2 másodpercenként kiolvassa a hőmérséklet- és páratartalom-értékeket, 25,0 °C felett automatikusan kapcsolja a relét, az adatokat pedig MQTT brókeren keresztül továbbítja a Node.js szervernek. A szerver WebSocketen valós időben megjeleníti a méréseket és a relé állapotát a webes Dashboardon. (A felhős Firebase idősoros archiválás, a dinamikus időjárás-API integráció és a Brain.js AI anomália-detektálás erre a stabil alapra épül rá a következő fázisban.)