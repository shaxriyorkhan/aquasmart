# AquaSmart ESP32 qurilmasi

Dala zonalaridagi namlikni o'lchaydi, nasoslarni avtomatik yoqib-o'chiradi va Telegram orqali ogohlantirish yuboradi hamda buyruq qabul qiladi.

## Kerakli qismlar

| Qism | Soni | Izoh |
|---|---|---|
| ESP32 DevKit (38 pin) | 1 | Wi-Fi bilan |
| Sig'imli (capacitive) tuproq namligi sensori v1.2 | 4 | Rezistiv sensor tez zanglaydi |
| 4 kanalli 5V rele moduli | 1 | Nasos yoki elektromagnit klapan uchun |
| DHT22 havo sensori | 1 | Harorat va havo namligi |
| Suzgich (float) datchik | 1 | Suv idishi bo'shaganini bildiradi |
| 5V 2A quvvat manbai | 1 | Nasoslar uchun alohida manba |

## Ulanish sxemasi

| Qurilma | ESP32 pini |
|---|---|
| 1–4-zona namlik sensori (AOUT) | GPIO 32, 33, 34, 35 |
| Rele IN1–IN4 | GPIO 25, 26, 27, 14 |
| DHT22 DATA | GPIO 4 (10 kΩ rezistor bilan 3.3V ga) |
| Suzgich datchik | GPIO 13 va GND |
| Sensorlar VCC / GND | 3.3V / GND |
| Rele VCC / GND | 5V (VIN) / GND |

Nasoslarni rele kontaktlari orqali alohida manbaga ulang. ESP32 pinidan to'g'ridan-to'g'ri nasos quvvatlamang.

## O'rnatish

1. Arduino IDE ni o'rnating. **Boards Manager** orqali `esp32 by Espressif Systems` platasini qo'shing.
2. **Library Manager** orqali quyidagilarni o'rnating: `UniversalTelegramBot`, `ArduinoJson` (7-versiya), `DHT sensor library` va `Adafruit Unified Sensor`.
3. Telegramda [@BotFather](https://t.me/BotFather) ga `/newbot` yozing va bot tokenini oling.
4. [@userinfobot](https://t.me/userinfobot) orqali o'z chat ID raqamingizni bilib oling.
5. `AquaSmart_ESP32.ino` faylining boshidagi `WIFI_SSID`, `WIFI_PASS`, `BOT_TOKEN`, `CHAT_ID` qiymatlarini almashtiring.
6. Plata sifatida **ESP32 Dev Module** ni tanlab, proshivkani yuklang.
7. Serial Monitor (115200) da qurilmaning IP manzili chiqadi. Telegramga "Qurilma ishga tushdi" xabari keladi.

## Sensorni sozlash (kalibrovka)

Sensorni quruq havoda ushlab, Serial Monitor da `analogRead` qiymatini yozib oling, bu `DRY_RAW` bo'ladi. Keyin suvga botiring, bu `WET_RAW` bo'ladi. Ikkala qiymatni kodda almashtiring.

## Telegram buyruqlari

- `/holat`: barcha zonalar, havo va suv idishi holati
- `/sugor 2`: 2-zonani qo'lda sug'orish
- `/toxtat 2`: 2-zonani to'xtatish
- `/avto 2`: 2-zonaning avto rejimini almashtirish
- `/yordam`: buyruqlar ro'yxati

## Xavfsizlik

- Faqat `CHAT_ID` dagi foydalanuvchi qurilmani boshqara oladi.
- Nasos 20 daqiqadan ortiq uzluksiz ishlamaydi. Bu sensor buzilsa, dala suv bosib ketishining oldini oladi.
- Suv idishi bo'shasa, barcha nasoslar to'xtatiladi.
- Wi-Fi uzilsa ham avtomatik sug'orish ishlashda davom etadi.

## Mahalliy API

Ilova qurilma bilan bir Wi-Fi tarmog'ida bo'lsa, **Profil → Qurilma (ESP32)** bo'limida IP manzilni kiritib ulanadi. So'ng **Dalalar** bo'limida dalani tahrirlang: «Qo'shimcha sozlamalar» ichida «ESP32 sensor» va kanal raqamini tanlang. Shundan so'ng sensorlar jonli o'qiladi, nasos ilovadan boshqariladi, dalaning namlik me'yori esa qurilmaga yuboriladi.

| So'rov | Vazifasi |
|---|---|
| `GET /api` | Holat (JSON): zonalar namligi, me'yor, nasos, avto rejim, harorat, havo namligi, suv idishi |
| `GET /api/pump?z=2&on=1` | 2-zona nasosini yoqish (`on=0`: o'chirish) |
| `GET /api/set?z=2&min=55&max=75&avto=1` | Namlik me'yori va avto rejim. Qurilma xotirasida saqlanadi, qayta yoqilganda ham qoladi |

`API_KEY` qiymati berilsa, `/api/pump` va `/api/set` faqat `&k=KALIT` bilan ishlaydi. Kalitni ilovadagi «Kalit» maydoniga yozing.

Eslatma: brauzerlar xavfsiz (https) sahifadan mahalliy `http://` qurilmaga ulanishni bloklaydi. Shuning uchun qurilmaga ulanish uchun `index.html` faylini kompyuter yoki telefonda to'g'ridan-to'g'ri oching.

DHT22 sensori issiqxonaga o'rnatilsa, ilova uning harorat va namligidan issiqxona iqlimini (VPD) hisoblaydi.
