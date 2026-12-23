# Ultrazvučni anemometar (ESP32 WROOM + 4× HC-SR04)

Hipotetički projekat: merenje brzine i smera vetra u horizontalnoj ravni, sa neprepravljenim (stock) modulima. Kod i šema nisu provereni na hardveru.

## 1. Princip rada

Dva para senzora stoje pod uglom od 90°. U svakom paru moduli gledaju jedan ka drugom.

**Trik za stock module:** oba modula iz para okidaju se istim signalom. Svaki emituje svoj paket, a zatim prvo čuje direktan paket sa naspramne strane (put L), mnogo pre bilo kakvog odjeka (put 2L). Tako se u jednom okidanju dobijaju oba smera.

Pošto moduli ne počinju da emituju u potpuno istom trenutku, ne koristi se samo širina ECHO impulsa, nego se vremena mere unakrsno, istim tajmerom:

- t12 = pad ECHO(S2) − rast ECHO(S1)
- t21 = pad ECHO(S1) − rast ECHO(S2)

Ovo pretpostavlja da rast ECHO signala stalno kasni isto za emitovanim paketom. To treba proveriti osciloskopom.

Brzina po osi:

    v = L/2 · (1/t12 − 1/t21)

## Funkcije

- Merenje brzine i smera vetra
- Web server na ESP32 sa grafičkim prikazom (kompas i grafikon) i svim brojčanim podacima
- Slanje na Home Assistant preko MQTT, sa automatskim otkrivanjem (MQTT discovery)
- Kalibracija nule dugmetom na web stranici, sačuvana u memoriji ESP32

## 2. Komponente

| Komada | Stavka |
|---|---|
| 1 | ESP32 WROOM razvojna ploča |
| 4 | HC-SR04 (po mogućstvu iz iste serije) |
| 4 | otpornik 1 kΩ |
| 4 | otpornik 2 kΩ |
| 1 | krstasti nosač (krut: aluminijum ili 3D štampa) |
| 1 | stabilno napajanje 5 V |
| 1 | kondenzator 100 µF na napajanju senzora |

## 3. Raspored

                 S3 (sever)
                     |
    S1 (zapad) ------+------ S2 (istok)
                     |
                 S4 (jug)

- Rastojanje između naspramnih pretvarača: L ≈ 20 cm (izmeriti i upisati u kod).
- Sve pločice orijentisane isto (pinovi nadole), pa T jednog gleda u R drugog.

## 4. Povezivanje

| Signal | ESP32 pin |
|---|---|
| TRIG S1 + S2 (zajedno) | GPIO25 |
| TRIG S3 + S4 (zajedno) | GPIO26 |
| ECHO S1 | GPIO34 |
| ECHO S2 | GPIO35 |
| ECHO S3 | GPIO32 |
| ECHO S4 | GPIO33 |
| VCC svih senzora | 5 V |
| GND svih senzora | GND (zajednički) |

ECHO daje 5 V, pa svaki ide preko razdelnika:

    ECHO ---[1 kΩ]---+--- GPIO
                     |
                   [2 kΩ]
                     |
                    GND

## 5. Softver (Arduino-ESP32 3.x)

Vremena hvata MCPWM capture periferija, po jedna grupa za svaki par. Merenje radi u `loop()`, a web i MQTT u posebnom zadatku.

Potrebna biblioteka: PubSubClient. Ostalo dolazi uz ESP32 paket. Pre otpremanja upisati Wi-Fi i MQTT podatke.

```cpp
#include <math.h>
#include <algorithm>
#include <WiFi.h>
#include <WebServer.h>
#include <PubSubClient.h>   // biblioteka: PubSubClient (Nick O'Leary)
#include <Preferences.h>
#include "driver/mcpwm_cap.h"

// ---- podesiti ----
const char *WIFI_SSID = "IME_MREZE";
const char *WIFI_PASS = "LOZINKA";
const char *MQTT_HOST = "192.168.1.10";   // Home Assistant / broker
const int   MQTT_PORT = 1883;
const char *MQTT_USER = "mqtt_korisnik";
const char *MQTT_PASS = "mqtt_lozinka";
const char *T_STATE  = "anemometar/state";
const char *T_STATUS = "anemometar/status";

const float L = 0.200f;        // m, izmeriti
const float TEMP_C = 20.0f;    // samo za kalibraciju nule
const int N = 21;              // merenja po medijani

struct Echo {
  volatile uint32_t rise, fall;
  volatile bool done;
};

struct Data {
  bool ok;
  float speed, dir, vx, vy;
  float avg, avgDir, gust;          // prosek 1 min, udar 10 min
  float t12, t21, t34, t43;         // us
  float c, temp;                    // procena
  uint32_t stamp;                   // millis poslednjeg merenja
  uint32_t seq;
};

Echo echo[4];
const int ECHO_PIN[4] = {34, 35, 32, 33};
const int TRIG_PIN[2] = {25, 26};
float tickSec[2];
float offs[2][2] = {{0, 0}, {0, 0}};

bool IRAM_ATTR onCap(mcpwm_cap_channel_handle_t,
                     const mcpwm_capture_event_data_t *e, void *arg) {
  Echo *x = (Echo *)arg;
  if (e->cap_edge == MCPWM_CAP_EDGE_POS) {
    x->rise = e->cap_value;
  } else {
    x->fall = e->cap_value;
    x->done = true;
  }
  return false;
}

void setupPair(int p) {
  mcpwm_cap_timer_handle_t timer = NULL;
  mcpwm_capture_timer_config_t tc = {};
  tc.group_id = p;
  tc.clk_src = MCPWM_CAPTURE_CLK_SRC_DEFAULT;
  ESP_ERROR_CHECK(mcpwm_new_capture_timer(&tc, &timer));

  for (int i = 0; i < 2; i++) {
    mcpwm_cap_channel_handle_t ch = NULL;
    mcpwm_capture_channel_config_t cc = {};
    cc.gpio_num = ECHO_PIN[2 * p + i];
    cc.prescale = 1;
    cc.flags.pos_edge = true;
    cc.flags.neg_edge = true;
    ESP_ERROR_CHECK(mcpwm_new_capture_channel(timer, &cc, &ch));

    mcpwm_capture_event_callbacks_t cb = {};
    cb.on_cap = onCap;
    ESP_ERROR_CHECK(mcpwm_capture_channel_register_event_callbacks(
        ch, &cb, &echo[2 * p + i]));
    ESP_ERROR_CHECK(mcpwm_capture_channel_enable(ch));
  }

  ESP_ERROR_CHECK(mcpwm_capture_timer_enable(timer));
  ESP_ERROR_CHECK(mcpwm_capture_timer_start(timer));
  uint32_t hz;
  ESP_ERROR_CHECK(mcpwm_capture_timer_get_resolution(timer, &hz));
  tickSec[p] = 1.0f / hz;
}

// jedno okidanje para: a = S1/S3, b = S2/S4
bool measure(int p, float &tab, float &tba) {
  Echo &a = echo[2 * p], &b = echo[2 * p + 1];
  a.done = b.done = false;

  digitalWrite(TRIG_PIN[p], HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN[p], LOW);

  delay(60);  // cekanje da se odjeci smire
  if (!a.done || !b.done) return false;

  tab = (uint32_t)(b.fall - a.rise) * tickSec[p];
  tba = (uint32_t)(a.fall - b.rise) * tickSec[p];

  // odbaci ocigledno pogresna merenja
  float t0 = L / 343.0f;
  return tab > 0.7f * t0 && tab < 1.3f * t0 &&
         tba > 0.7f * t0 && tba < 1.3f * t0;
}

bool median(int p, float &tab, float &tba) {
  float x[N], y[N];
  int n = 0;
  for (int i = 0; i < N; i++) {
    if (measure(p, x[n], y[n])) n++;
  }
  if (n < N / 2) return false;
  std::sort(x, x + n);
  std::sort(y, y + n);
  tab = x[n / 2];
  tba = y[n / 2];
  return true;
}

Data shared = {};
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
volatile bool calRequest = false;

WebServer server(80);
WiFiClient wifi;
PubSubClient mqtt(wifi);
Preferences prefs;

Data snapshot() {
  portENTER_CRITICAL(&mux);
  Data d = shared;
  portEXIT_CRITICAL(&mux);
  return d;
}

void publishData(const Data &d) {
  portENTER_CRITICAL(&mux);
  shared = d;
  portEXIT_CRITICAL(&mux);
}

// ---------- istorija za prosek i udare ----------
struct Sample { uint32_t ms; float speed, vx, vy; };
const int HN = 300;
Sample hist[HN];
int hHead = 0, hCount = 0;

void addHistory(Data &d) {
  hist[hHead] = {millis(), d.speed, d.vx, d.vy};
  hHead = (hHead + 1) % HN;
  if (hCount < HN) hCount++;

  float sum = 0, sx = 0, sy = 0, gust = 0;
  int n = 0;
  for (int i = 0; i < hCount; i++) {
    uint32_t age = millis() - hist[i].ms;
    if (age <= 600000) gust = max(gust, hist[i].speed);
    if (age <= 60000) {
      sum += hist[i].speed;
      sx += hist[i].vx;
      sy += hist[i].vy;
      n++;
    }
  }
  d.avg = n ? sum / n : 0;
  d.gust = gust;
  // smer se usrednjava vektorski
  d.avgDir = fmodf(atan2f(-sx, -sy) * 180.0f / PI + 360.0f, 360.0f);
}

// ---------- kalibracija ----------
void calibrate() {
  float t0 = L / (331.3f + 0.606f * TEMP_C);
  float fresh[2][2];
  for (int p = 0; p < 2; p++) {
    float a, b;
    if (!median(p, a, b)) {
      Serial.println("Kalibracija nije uspela, nema signala");
      return;
    }
    fresh[p][0] = a - t0;
    fresh[p][1] = b - t0;
  }
  memcpy(offs, fresh, sizeof(offs));
  prefs.putBytes("offs", offs, sizeof(offs));
  hCount = hHead = 0;
  Serial.println("Kalibracija sacuvana");
}

// ---------- JSON ----------
const char *cardinal(float deg) {
  static const char *n[8] = {"S", "SI", "I", "JI", "J", "JZ", "Z", "SZ"};
  return n[(int)((deg + 22.5f) / 45.0f) % 8];
}

void makeJson(const Data &d, char *buf, size_t len) {
  bool fresh = d.ok && millis() - d.stamp < 10000;
  snprintf(buf, len,
    "{\"ok\":%s,\"seq\":%lu,\"speed\":%.2f,\"kmh\":%.1f,\"dir\":%.0f,"
    "\"card\":\"%s\",\"vx\":%.2f,\"vy\":%.2f,\"avg\":%.2f,\"avgdir\":%.0f,"
    "\"gust\":%.2f,\"t12\":%.1f,\"t21\":%.1f,\"t34\":%.1f,\"t43\":%.1f,"
    "\"c\":%.1f,\"temp\":%.1f,\"rssi\":%d,\"uptime\":%lu}",
    fresh ? "true" : "false", (unsigned long)d.seq,
    d.speed, d.speed * 3.6f, d.dir, cardinal(d.dir), d.vx, d.vy,
    d.avg, d.avgDir, d.gust, d.t12, d.t21, d.t34, d.t43,
    d.c, d.temp, (int)WiFi.RSSI(), (unsigned long)(millis() / 1000));
}

// ---------- web stranica ----------
const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="sr"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Anemometar</title>
<style>
body{font-family:sans-serif;background:#111;color:#eee;margin:0 auto;max-width:420px;padding:12px;text-align:center}
svg,canvas{width:100%}
table{width:100%;border-collapse:collapse;text-align:left}
td{padding:6px;border-bottom:1px solid #333}
td+td{text-align:right}
#big{font-size:44px}
#st{color:#fa0}
button{padding:10px 16px;margin:14px}
</style></head><body>
<h2>Ultrazvučni anemometar</h2>
<div id="st">Povezivanje...</div>
<svg viewBox="0 0 300 300">
<circle cx="150" cy="150" r="120" fill="none" stroke="#666" stroke-width="3"/>
<g fill="#eee" font-size="18" text-anchor="middle">
<text x="150" y="22">S</text><text x="288" y="156">I</text>
<text x="150" y="292">J</text><text x="12" y="156">Z</text></g>
<g id="arrow"><path d="M150 140L132 85H143V35H157V85H168Z" fill="#4af"/></g>
<circle cx="150" cy="150" r="5" fill="#eee"/>
</svg>
<div><span id="big">--</span> m/s</div>
<div id="from">--</div>
<h4>Brzina, poslednjih 120 merenja</h4>
<canvas id="g" width="400" height="140"></canvas>
<table id="t"></table>
<button onclick="cal()">Kalibriši nulu (senzori pokriveni)</button>
<script>
const rows=[["speed","Brzina","m/s"],["kmh","Brzina","km/h"],["dir","Smer","°"],
["avg","Prosek 1 min","m/s"],["avgdir","Prosečan smer","°"],["gust","Udar 10 min","m/s"],
["vx","Komponenta X","m/s"],["vy","Komponenta Y","m/s"],
["t12","t Z→I","µs"],["t21","t I→Z","µs"],["t34","t S→J","µs"],["t43","t J→S","µs"],
["c","Brzina zvuka (procena)","m/s"],["temp","Temperatura (procena)","°C"],
["rssi","WiFi signal","dBm"],["uptime","Radi","s"]];
const h=[];let last=-1;
function draw(){
 const c=document.getElementById("g"),x=c.getContext("2d");
 const m=Math.max(1,...h);
 x.clearRect(0,0,400,140);
 x.fillStyle="#aaa";x.fillText(m.toFixed(1)+" m/s",2,10);
 x.strokeStyle="#4af";x.lineWidth=2;x.beginPath();
 h.forEach((v,i)=>{const px=i*400/119,py=136-v/m*120;i?x.lineTo(px,py):x.moveTo(px,py)});
 x.stroke();
}
async function tick(){
 try{
  const d=await (await fetch("/api")).json();
  st.textContent=d.ok?"":"Nema svežih merenja";
  big.textContent=d.speed.toFixed(2);
  from.textContent="Duva sa: "+d.card+" ("+d.dir+"°)";
  document.getElementById("arrow").setAttribute("transform","rotate("+d.dir+" 150 150)");
  t.innerHTML=rows.map(r=>"<tr><td>"+r[1]+"</td><td>"+d[r[0]]+" "+r[2]+"</td></tr>").join("");
  if(d.ok&&d.seq!==last){last=d.seq;h.push(d.speed);if(h.length>120)h.shift();draw();}
 }catch(e){st.textContent="Veza sa ESP32 prekinuta";}
 setTimeout(tick,1000);
}
function cal(){
 if(confirm("Senzori su pokriveni i vazduh miruje?"))fetch("/calibrate",{method:"POST"});
}
tick();
</script></body></html>)HTML";

// ---------- MQTT / Home Assistant ----------
void discovery(const char *key, const char *name, const char *unit,
               const char *devClass, const char *stateClass) {
  char topic[96], msg[640], cls[48] = "";
  if (devClass) snprintf(cls, sizeof(cls), "\"device_class\":\"%s\",", devClass);
  snprintf(topic, sizeof(topic), "homeassistant/sensor/anemometar/%s/config", key);
  snprintf(msg, sizeof(msg),
    "{\"name\":\"%s\",\"unique_id\":\"anemometar_%s\",\"state_topic\":\"%s\","
    "\"value_template\":\"{{ value_json.%s }}\",\"unit_of_measurement\":\"%s\","
    "%s\"state_class\":\"%s\",\"availability_topic\":\"%s\",\"expire_after\":30,"
    "\"device\":{\"identifiers\":[\"anemometar_esp32\"],\"name\":\"Anemometar\"}}",
    name, key, T_STATE, key, unit, cls, stateClass, T_STATUS);
  mqtt.publish(topic, msg, true);
}

void mqttConnect() {
  if (!mqtt.connect("anemometar_esp32", MQTT_USER, MQTT_PASS,
                    T_STATUS, 0, true, "offline")) return;
  mqtt.publish(T_STATUS, "online", true);
  discovery("speed", "Brzina vetra", "m/s", "wind_speed", "measurement");
  discovery("dir", "Smer vetra", "°", "wind_direction", "measurement_angle");
  discovery("avg", "Prosek 1 min", "m/s", "wind_speed", "measurement");
  discovery("gust", "Udar vetra", "m/s", "wind_speed", "measurement");
  discovery("vx", "Komponenta X", "m/s", "wind_speed", "measurement");
  discovery("vy", "Komponenta Y", "m/s", "wind_speed", "measurement");
  discovery("temp", "Temperatura (procena)", "°C", "temperature", "measurement");
}

// mreza radi u posebnom zadatku da merenje ne blokira web
void netTask(void *) {
  uint32_t lastTry = 0, lastPub = 0;
  for (;;) {
    server.handleClient();
    if (WiFi.status() == WL_CONNECTED) {
      if (!mqtt.connected() && millis() - lastTry > 5000) {
        lastTry = millis();
        mqttConnect();
      }
      mqtt.loop();
      Data d = snapshot();
      if (mqtt.connected() && d.ok && millis() - d.stamp < 10000 &&
          millis() - lastPub > 5000) {
        lastPub = millis();
        char buf[512];
        makeJson(d, buf, sizeof(buf));
        mqtt.publish(T_STATE, buf);
      }
    }
    delay(5);
  }
}

// ---------- setup / loop ----------
void setup() {
  Serial.begin(115200);
  for (int p = 0; p < 2; p++) {
    pinMode(TRIG_PIN[p], OUTPUT);
    digitalWrite(TRIG_PIN[p], LOW);
    setupPair(p);
  }

  prefs.begin("anemo", false);
  if (prefs.getBytesLength("offs") == sizeof(offs))
    prefs.getBytes("offs", offs, sizeof(offs));

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) delay(500);
  Serial.print("Web: http://");
  Serial.println(WiFi.localIP());

  server.on("/", []() { server.send_P(200, "text/html", PAGE); });
  server.on("/api", []() {
    char buf[512];
    makeJson(snapshot(), buf, sizeof(buf));
    server.send(200, "application/json", buf);
  });
  server.on("/calibrate", HTTP_POST, []() {
    calRequest = true;
    server.send(200, "text/plain", "OK");
  });
  server.begin();
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setBufferSize(768);
  xTaskCreatePinnedToCore(netTask, "net", 8192, NULL, 1, NULL, 0);
}

void loop() {
  if (calRequest) {
    calibrate();
    calRequest = false;
  }

  Data d = snapshot();
  float t12, t21, t34, t43;   // par Y: a = S3 (sever), b = S4 (jug)
  if (!median(0, t12, t21) || !median(1, t34, t43)) {
    d.ok = false;
    publishData(d);
    Serial.println("Nema signala");
    return;
  }
  t12 -= offs[0][0];
  t21 -= offs[0][1];
  t34 -= offs[1][0];
  t43 -= offs[1][1];

  d.vx = L / 2.0f * (1.0f / t12 - 1.0f / t21);   // + ka istoku
  d.vy = L / 2.0f * (1.0f / t43 - 1.0f / t34);   // + ka severu
  d.speed = sqrtf(d.vx * d.vx + d.vy * d.vy);
  d.dir = fmodf(atan2f(-d.vx, -d.vy) * 180.0f / PI + 360.0f, 360.0f);
  d.t12 = t12 * 1e6f;
  d.t21 = t21 * 1e6f;
  d.t34 = t34 * 1e6f;
  d.t43 = t43 * 1e6f;
  d.c = L / 4.0f * (1.0f / t12 + 1.0f / t21 + 1.0f / t34 + 1.0f / t43);
  d.temp = (d.c - 331.3f) / 0.606f;
  d.ok = true;
  d.stamp = millis();
  d.seq++;
  addHistory(d);
  publishData(d);
}
```

### Web prikaz

Otvoriti `http://<IP adresa ESP32>` (adresa se ispisuje na serijskom monitoru). Stranica prikazuje:

- kompas sa strelicom koja pokazuje odakle vetar duva
- trenutnu brzinu i grafikon poslednjih 120 merenja
- tabelu sa svim vrednostima
- dugme za kalibraciju nule

Podaci u JSON obliku su na `/api`. Stranica nema lozinku, pa je koristiti samo u kućnoj mreži.

### Home Assistant

1. Instalirati Mosquitto broker i dodati MQTT integraciju.
2. Napraviti MQTT korisnika i upisati podatke u kod.
3. Uređaj **Anemometar** se pojavljuje sam, preko MQTT discovery.

Stanje se šalje na `anemometar/state` na svakih 5 s, a dostupnost na `anemometar/status`.

### Kalibracija

Pri prvom pokretanju pokriti senzore kutijom i pritisnuti dugme za kalibraciju. Upisati stvarnu temperaturu u `TEMP_C`. Procena temperature zavisi od te kalibracije i nije merni podatak.

## 6. Plan testiranja

1. Jedan par na stolu: osciloskopom proveriti da ECHO pada na oko 0,6 ms, a ne na 1,2 ms.
2. Mirna vazdušna sredina (kutija): zabeležiti rasipanje t12 − t21. Ovo određuje realnu rezoluciju.
3. Ventilator sa jedne strane: proveriti znak i da li vrednost raste sa brzinom.
4. Oba para: rotirati nosač i proveriti smer.
5. Uporediti sa referentnim anemometrom.

## 7. Očekivana ograničenja

- Ovo je grubi demonstrator, ne merni instrument.
- Na L = 20 cm vetar od 1 m/s daje razliku od oko 3,4 µs.
- Detekcija u modulu radi po pragu. Preskok jedne periode (25 µs) izgleda kao nekoliko m/s. Medijana pomaže, ali ne rešava uvek.
- Klonovi HC-SR04 se razlikuju, a neki možda neće raditi sa ovim trikom.
- Pretvarači i nosač remete strujanje vazduha.
- Jak vetar može da oslabi signal.
- Moduli nisu predviđeni za spoljne uslove (kiša, kondenzacija).

## 8. Moguća unapređenja

- Sopstveni prijemni stepen i merenje faze.
- Veće L (veća razlika vremena, ali slabiji signal).
- Temperatura iz samog merenja: c = L/2 · (1/t12 + 1/t21).
- Lozinka za web stranicu i OTA ažuriranje.
