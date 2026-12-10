/*
  AquaSmart AI — ESP32 proshivkasi
  4 ta zona: tuproq namligi sensori + rele (nasos/klapan), DHT22 havo sensori,
  suv idishi uchun suzgich (float) datchik, Telegram bot orqali boshqaruv va ogohlantirish.

  Kerakli kutubxonalar (Arduino IDE > Library Manager):
    - UniversalTelegramBot (Brian Lough)
    - ArduinoJson (Benoit Blanchon)
    - DHT sensor library (Adafruit) + Adafruit Unified Sensor
  Plata: "ESP32 Dev Module" (Boards Manager: esp32 by Espressif Systems)

  Telegram buyruqlari:
    /holat        — barcha zonalar holati
    /sugor 2      — 2-zonani qo'lda sug'orish
    /toxtat 2     — 2-zonani to'xtatish
    /avto 2       — 2-zonaning avto rejimini yoqish/o'chirish
    /yordam       — buyruqlar ro'yxati

  Mahalliy API (ilova bilan bir Wi-Fi tarmog'ida):
    GET /api                              — holat (JSON)
    GET /api/pump?z=2&on=1                — 2-zona nasosini yoqish (on=0 o'chirish)
    GET /api/set?z=2&min=55&max=75&avto=1 — namlik me'yori va avto rejim (xotirada saqlanadi)
    API_KEY berilgan bo'lsa, buyruqlarga &k=KALIT qo'shiladi.
*/

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WebServer.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include <Preferences.h>

// ======== SOZLAMALAR (o'zingiznikiga almashtiring) ========
const char* WIFI_SSID = "WIFI_NOMI";
const char* WIFI_PASS = "WIFI_PAROLI";
const char* BOT_TOKEN = "123456:ABC-BOTFATHER-BERGAN-TOKEN";
const char* CHAT_ID   = "123456789";   // faqat shu chat buyruq bera oladi (@userinfobot dan oling)
const char* API_KEY   = "";            // bo'sh bo'lmasa, /api/pump va /api/set faqat ?k=KALIT bilan ishlaydi

// Pinlar
const int SOIL_PINS[4]  = {32, 33, 34, 35};  // ADC1 pinlari (Wi-Fi bilan ishlaydi)
const int RELAY_PINS[4] = {25, 26, 27, 14};
const int DHT_PIN   = 4;
const int FLOAT_PIN = 13;                    // suv idishi suzgichi: LOW = idish bo'sh
const bool RELAY_ACTIVE_LOW = true;          // ko'p rele modullari LOW da yoqiladi

// Sensor kalibrovkasi: quruq havoda va suv ichida o'qilgan qiymatlar
const int DRY_RAW = 3300;
const int WET_RAW = 1300;

const unsigned long READ_EVERY_MS  = 3000;
const unsigned long BOT_EVERY_MS   = 2000;
const unsigned long MAX_PUMP_MS    = 20UL * 60UL * 1000UL;  // xavfsizlik: 20 daqiqadan ko'p ishlamaydi
const unsigned long ALERT_GAP_MS   = 30UL * 60UL * 1000UL;  // bir xil ogohlantirish 30 daqiqada bir marta
// ==========================================================

struct Zone {
  const char* name;
  int minM, maxM;
  bool autoMode;
  bool pump;
  float moist;
  unsigned long pumpSince;
  unsigned long lastDryAlert;
};

Zone zones[4] = {
  {"Paxta dalasi",        40, 65, true,  false, 0, 0, 0},
  {"Pomidor issiqxonasi", 55, 75, true,  false, 0, 0, 0},
  {"Uzumzor",             45, 65, true,  false, 0, 0, 0},
  {"Bodring",             60, 80, false, false, 0, 0, 0},
};

DHT dht(DHT_PIN, DHT22);
WiFiClientSecure tls;
UniversalTelegramBot bot(BOT_TOKEN, tls);
WebServer server(80);
Preferences prefs;

float airTemp = NAN, airHum = NAN;
bool tankEmpty = false;
unsigned long lastRead = 0, lastBot = 0, lastTankAlert = 0;

void setRelay(int i, bool on) {
  digitalWrite(RELAY_PINS[i], (on ^ RELAY_ACTIVE_LOW) ? HIGH : LOW);
}

void notify(const String& text) {
  if (WiFi.status() == WL_CONNECTED) bot.sendMessage(CHAT_ID, text, "");
}

void setPump(int i, bool on, const String& why) {
  Zone& z = zones[i];
  if (on && tankEmpty) {
    notify(String("⚠️ ") + z.name + ": suv idishi bo'sh, nasos yoqilmadi.");
    return;
  }
  if (z.pump == on) return;
  z.pump = on;
  z.pumpSince = on ? millis() : 0;
  setRelay(i, on);
  notify(String(on ? "💧 " : "⏹ ") + z.name + ": nasos " + (on ? "yoqildi" : "o'chirildi") + " (" + why + ")");
}

float readMoisture(int pin) {
  long sum = 0;
  for (int k = 0; k < 8; k++) { sum += analogRead(pin); delay(2); }
  float raw = sum / 8.0;
  float p = (DRY_RAW - raw) * 100.0 / (DRY_RAW - WET_RAW);
  return constrain(p, 0, 100);
}

String statusText() {
  String s = "🌱 AquaSmart holati\n";
  if (!isnan(airTemp)) s += "Havo: " + String(airTemp, 1) + "°C, namlik " + String(airHum, 0) + "%\n";
  s += String("Suv idishi: ") + (tankEmpty ? "BO'SH ⚠️" : "bor ✅") + "\n\n";
  for (int i = 0; i < 4; i++) {
    Zone& z = zones[i];
    const char* st = z.moist < z.minM ? "quruq" : (z.moist > z.maxM ? "juda nam" : "me'yorda");
    s += String(i + 1) + ". " + z.name + ": " + String(z.moist, 0) + "% (" + st + ")";
    s += String(", me'yor ") + z.minM + "–" + z.maxM + "%";
    s += String(", nasos ") + (z.pump ? "yoniq" : "o'chiq");
    s += String(", avto ") + (z.autoMode ? "yoniq" : "o'chiq") + "\n";
  }
  return s;
}

void readSensors() {
  float t = dht.readTemperature(), h = dht.readHumidity();
  if (!isnan(t)) airTemp = t;
  if (!isnan(h)) airHum = h;

  bool empty = digitalRead(FLOAT_PIN) == LOW;
  if (empty && !tankEmpty) {
    for (int i = 0; i < 4; i++) if (zones[i].pump) setPump(i, false, "idish bo'sh");
    if (millis() - lastTankAlert > ALERT_GAP_MS || lastTankAlert == 0) {
      notify("🚨 Suv idishi bo'shab qoldi! Barcha nasoslar to'xtatildi.");
      lastTankAlert = millis();
    }
  }
  tankEmpty = empty;

  for (int i = 0; i < 4; i++) {
    Zone& z = zones[i];
    z.moist = readMoisture(SOIL_PINS[i]);

    if (z.pump && millis() - z.pumpSince > MAX_PUMP_MS) {
      setPump(i, false, "xavfsizlik: 20 daqiqa o'tdi, sensorni tekshiring");
      continue;
    }
    if (z.autoMode) {
      if (z.moist < z.minM && !z.pump) setPump(i, true, "avto: namlik past");
      else if (z.pump && z.moist >= (z.minM + z.maxM) / 2.0 + 6) setPump(i, false, "avto: me'yorga yetdi");
    } else if (z.moist < z.minM - 5 && millis() - z.lastDryAlert > ALERT_GAP_MS) {
      notify(String("🌵 ") + z.name + ": namlik " + String(z.moist, 0) + "%. Avto rejim o'chiq — /sugor " + (i + 1) + " yuboring.");
      z.lastDryAlert = millis();
    }
  }
}

int zoneArg(const String& text) {
  int sp = text.indexOf(' ');
  if (sp < 0) return -1;
  int n = text.substring(sp + 1).toInt();
  return (n >= 1 && n <= 4) ? n - 1 : -1;
}

void handleMessages(int count) {
  for (int m = 0; m < count; m++) {
    String chat = bot.messages[m].chat_id;
    String text = bot.messages[m].text;
    text.trim();
    if (chat != CHAT_ID) { bot.sendMessage(chat, "Bu qurilmani boshqarishga ruxsatingiz yo'q.", ""); continue; }

    if (text.startsWith("/start") || text.startsWith("/yordam")) {
      bot.sendMessage(chat, "AquaSmart buyruqlari:\n/holat — holat\n/sugor N — N-zonani sug'orish\n/toxtat N — to'xtatish\n/avto N — avto rejimni almashtirish", "");
    } else if (text.startsWith("/holat")) {
      bot.sendMessage(chat, statusText(), "");
    } else if (text.startsWith("/sugor")) {
      int i = zoneArg(text);
      if (i < 0) bot.sendMessage(chat, "Zona raqamini yozing: /sugor 1", "");
      else setPump(i, true, "Telegram orqali");
    } else if (text.startsWith("/toxtat")) {
      int i = zoneArg(text);
      if (i < 0) bot.sendMessage(chat, "Zona raqamini yozing: /toxtat 1", "");
      else setPump(i, false, "Telegram orqali");
    } else if (text.startsWith("/avto")) {
      int i = zoneArg(text);
      if (i < 0) { bot.sendMessage(chat, "Zona raqamini yozing: /avto 1", ""); continue; }
      zones[i].autoMode = !zones[i].autoMode;
      bot.sendMessage(chat, String(zones[i].name) + ": avto rejim " + (zones[i].autoMode ? "yoqildi" : "o'chirildi"), "");
    } else {
      bot.sendMessage(chat, "Tushunmadim. /yordam yuboring.", "");
    }
  }
}

void handleApi() {
  JsonDocument doc;
  doc["harorat"] = airTemp;
  doc["havo_namligi"] = airHum;
  doc["idish_bosh"] = tankEmpty;
  JsonArray arr = doc["zonalar"].to<JsonArray>();
  for (int i = 0; i < 4; i++) {
    JsonObject o = arr.add<JsonObject>();
    o["id"] = i + 1;
    o["nomi"] = zones[i].name;
    o["namlik"] = round(zones[i].moist);
    o["min"] = zones[i].minM;
    o["max"] = zones[i].maxM;
    o["nasos"] = zones[i].pump;
    o["avto"] = zones[i].autoMode;
  }
  String out;
  serializeJson(doc, out);
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", out);
}

// Ilovadan kelgan buyruqlar uchun umumiy tekshiruv: kalit va zona raqami
int apiZone() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  if (strlen(API_KEY) > 0 && server.arg("k") != API_KEY) {
    server.send(403, "application/json", "{\"xato\":\"kalit noto'g'ri\"}");
    return -1;
  }
  int z = server.arg("z").toInt();
  if (z < 1 || z > 4) {
    server.send(400, "application/json", "{\"xato\":\"zona 1-4 bo'lishi kerak\"}");
    return -1;
  }
  return z - 1;
}

void handlePump() {
  int i = apiZone();
  if (i < 0) return;
  bool on = server.arg("on") == "1";
  setPump(i, on, "ilova orqali");
  server.send(200, "application/json", String("{\"ok\":true,\"nasos\":") + (zones[i].pump ? "true" : "false") + "}");
}

void saveLimits(int i) {
  char key[8];
  snprintf(key, sizeof(key), "z%d", i);
  prefs.putUInt(key, (zones[i].minM << 8) | (zones[i].maxM << 1) | (zones[i].autoMode ? 1 : 0));
}

void loadLimits() {
  for (int i = 0; i < 4; i++) {
    char key[8];
    snprintf(key, sizeof(key), "z%d", i);
    uint32_t v = prefs.getUInt(key, 0);
    if (v == 0) continue;
    int mn = (v >> 8) & 0xFF, mx = (v >> 1) & 0x7F;
    if (mn < mx && mx <= 100) { zones[i].minM = mn; zones[i].maxM = mx; zones[i].autoMode = v & 1; }
  }
}

void handleSet() {
  int i = apiZone();
  if (i < 0) return;
  int mn = server.hasArg("min") ? server.arg("min").toInt() : zones[i].minM;
  int mx = server.hasArg("max") ? server.arg("max").toInt() : zones[i].maxM;
  if (mn < 0 || mx > 100 || mn + 5 > mx) {
    server.send(400, "application/json", "{\"xato\":\"me'yor noto'g'ri\"}");
    return;
  }
  zones[i].minM = mn;
  zones[i].maxM = mx;
  if (server.hasArg("avto")) zones[i].autoMode = server.arg("avto") == "1";
  saveLimits(i);
  server.send(200, "application/json", "{\"ok\":true}");
}

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < 4; i++) { pinMode(RELAY_PINS[i], OUTPUT); setRelay(i, false); }
  pinMode(FLOAT_PIN, INPUT_PULLUP);
  analogReadResolution(12);
  dht.begin();
  prefs.begin("aquasmart", false);
  loadLimits();

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Wi-Fi ga ulanmoqda");
  for (int k = 0; k < 40 && WiFi.status() != WL_CONNECTED; k++) { delay(500); Serial.print("."); }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Ulandi. IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("Wi-Fi yo'q: avto sug'orish baribir ishlaydi.");
  }

  tls.setCACert(TELEGRAM_CERTIFICATE_ROOT);
  server.on("/api", handleApi);
  server.on("/api/pump", handlePump);
  server.on("/api/set", handleSet);
  server.begin();

  readSensors();
  notify("✅ AquaSmart qurilmasi ishga tushdi.\n\n" + statusText());
}

void loop() {
  server.handleClient();

  if (millis() - lastRead > READ_EVERY_MS) {
    lastRead = millis();
    readSensors();
  }

  if (WiFi.status() != WL_CONNECTED) {
    static unsigned long lastTry = 0;
    if (millis() - lastTry > 30000) { lastTry = millis(); WiFi.reconnect(); }
    return;
  }

  if (millis() - lastBot > BOT_EVERY_MS) {
    lastBot = millis();
    int n = bot.getUpdates(bot.last_message_received + 1);
    while (n) {
      handleMessages(n);
      n = bot.getUpdates(bot.last_message_received + 1);
    }
  }
}
