// Ultrazvučni anemometar: ESP32 + 4× HC-SR04 na krstastom nosaču.
// Meri F = TRIG↓ → ECHO↓ za svaki prijemnik, 46 Hz po paru, medijana u prozoru od 1 s.
// Serijski port 115200: jedan JSON red u sekundi. Komande: "K 27.0" kalibracija nule na 27,0 °C, "?" pomaci.
#include <Arduino.h>
#include <Preferences.h>
#include <WiFiManager.h>     // tzapu/WiFiManager: portal za prvo povezivanje
#include <WebServer.h>
#include <PubSubClient.h>   // knolleary/PubSubClient: MQTT za Home Assistant
#include "page.h"
#include <algorithm>
#include <math.h>

const float L = 0.174f;           // m, mrežica–mrežica, oba para
const int PAUZA_MS = 10;          // posle svakog para, da utihnu odjeci u nosaču
const float P_US = 25.0f;         // perioda 40 kHz: vetar menja amplitudu, pa HC-SR04 okine perioda ranije/kasnije
const float PRESKOK_US = 8.0f;    // |(t12+t21) − (t34+t43)| posle korekcije iznad toga = neispravno; inače 0–3 µs
const int KAL_PROZORA = 11;       // kalibracija = medijana medijana 11 prozora (otporno na preskok u nekom prozoru)

// par 0: S1 zapad, S2 istok (TRIG 25); par 1: S3 sever, S4 jug (TRIG 26)
const int TRIG[2] = {25, 26};
const int ECHO[4] = {34, 35, 32, 33};   // S1, S2, S3, S4

Preferences prefs;
WebServer web(80);
WiFiClient net;
PubSubClient mqtt(net);
String mqHost, mqUser, mqPass;    // podešava se na web stranici, čuva u Preferences
int mqPort = 1883;
char last[256] = "{\"ok\":false,\"err\":\"start\"}";   // poslednji JSON red, za /data
float off[4] = {0, 0, 0, 0};      // µs, stalni pomak svakog prijemnika (kalibracija)

// Praćenje preskoka periode: po osi T = (tf+tb)/2 i D = (tb−tf)/2 iz prethodne ispravne sekunde.
// shortcut: radi dok se vetar po osi ne promeni za > ~8,7 m/s između dve sekunde i dok uređaj ne krene usred
// vetra jačeg od ~8,7 m/s po osi (tada uhvati pogrešnu periodu); za pouzdano rešenje treba fazna detekcija (drugi hardver).
float trT[2], trD[2];
bool trOk = false;
int trFail = 0;

// pomera t za ceo broj perioda tako da bude najbliže očekivanom
float unwrap(float t, float expect) { return t - P_US * roundf((t - expect) / P_US); }

const int MAXN = 64;
long buf[4][MAXN];
int n[4];

// okida par p; f[] = TRIG↓ → ECHO↓ za oba prijemnika para [µs], -1 ako nema
void measure(int p, long f[2]) {
  const int *e = &ECHO[2 * p];
  long r[2] = {-1, -1};
  f[0] = f[1] = -1;
  digitalWrite(TRIG[p], HIGH);
  delayMicroseconds(10);
  noInterrupts();
  digitalWrite(TRIG[p], LOW);
  uint32_t t0 = micros();
  while ((f[0] < 0 || f[1] < 0) && micros() - t0 < 30000) {
    long t = micros() - t0;
    for (int i = 0; i < 2; i++) {
      int v = digitalRead(e[i]);
      if (r[i] < 0 && v) r[i] = t;
      else if (r[i] >= 0 && f[i] < 0 && !v) f[i] = t;
    }
  }
  interrupts();
}

float median(long *a, int k) {
  std::sort(a, a + k);
  return a[k / 2];   // uvek stvarni uzorak: prosek dve periode bi sakrio preskok od provere
}

struct Wind { float vx, vy, speed, dir, c; };

// t12 = zapad→istok, t21 = istok→zapad, t34 = sever→jug, t43 = jug→sever [µs]
// vx + ka istoku, vy + ka severu; dir = odakle duva (0 = sever, 90 = istok)
Wind wind(float t12, float t21, float t34, float t43) {
  Wind w;
  w.vx = L / 2 * (1e6f / t12 - 1e6f / t21);
  w.vy = L / 2 * (1e6f / t43 - 1e6f / t34);
  w.c = L / 4 * (1e6f / t12 + 1e6f / t21 + 1e6f / t34 + 1e6f / t43);
  w.speed = hypotf(w.vx, w.vy);
  w.dir = fmodf(atan2f(-w.vx, -w.vy) * 180 / PI + 360, 360);
  return w;
}

void selfTest() {
  float t0 = L / 347.7f * 1e6f, d = 2 * L * 5 / (347.7f * 347.7f) * 1e6f / 2;  // vetar 5 m/s
  Wind w = wind(t0 - d, t0 + d, t0, t0);   // duva ka istoku = sa zapada
  bool ok = fabsf(w.vx - 5) < 0.05f && fabsf(w.vy) < 0.01f && fabsf(w.dir - 270) < 0.5f;
  w = wind(t0, t0, t0 + d, t0 - d);        // duva ka severu = sa juga
  ok = ok && fabsf(w.vy - 5) < 0.05f && fabsf(w.dir - 180) < 0.5f;
  ok = ok && unwrap(469.5f, 491.5f) == 494.5f && unwrap(527.5f, 509.0f) == 502.5f && unwrap(500.5f, 492.0f) == 500.5f;
  Serial.println(ok ? "selftest OK" : "selftest GRESKA");
}

int kalLeft = 0;                  // >0: kalibracija u toku
float kalTemp;
long kalBuf[4][KAL_PROZORA];

// vraća false ako temperatura nije razumna
bool startKal(float temp) {
  if (!(temp >= -30 && temp <= 60)) return false;
  kalTemp = temp;
  kalLeft = KAL_PROZORA;
  Serial.printf("{\"kal\":\"start\",\"temp\":%.1f,\"s\":%d}\n", kalTemp, KAL_PROZORA);
  return true;
}

void command() {
  String s = Serial.readStringUntil('\n');
  s.trim();
  if (s.startsWith("K")) {
    if (!startKal(s.substring(1).toFloat())) Serial.println("{\"err\":\"K <temperatura C>, npr. K 27.0\"}");
  } else if (s == "?") {
    Serial.printf("{\"off\":[%.1f,%.1f,%.1f,%.1f]}\n", off[0], off[1], off[2], off[3]);
  }
}

void endWindow() {
  float m[4];
  for (int i = 0; i < 4; i++) {
    if (n[i] < MAXN / 4) {   // premalo odjeka u prozoru
      snprintf(last, sizeof(last), "{\"ok\":false,\"err\":\"malo odjeka S%d\",\"n\":%d}", i + 1, n[i]);
      Serial.println(last);
      return;
    }
    m[i] = median(buf[i], n[i]);
  }

  if (kalLeft > 0) {
    kalLeft--;
    for (int i = 0; i < 4; i++) kalBuf[i][kalLeft] = lroundf(m[i] * 2);   // pola µs
    trOk = false;
    if (kalLeft == 0) {
      float t0 = L / (331.3f + 0.606f * kalTemp) * 1e6f;
      for (int i = 0; i < 4; i++) off[i] = median(kalBuf[i], KAL_PROZORA) / 2 - t0;
      prefs.putBytes("off", off, sizeof(off));
      Serial.printf("{\"kal\":\"gotovo\",\"off\":[%.1f,%.1f,%.1f,%.1f]}\n", off[0], off[1], off[2], off[3]);
    }
    snprintf(last, sizeof(last), "{\"ok\":false,\"kal\":%d}", kalLeft);
    return;
  }

  // S2 prima od S1 → t12; S1 od S2 → t21; S4 od S3 → t34; S3 od S4 → t43
  float t12 = m[1] - off[1], t21 = m[0] - off[0], t34 = m[3] - off[3], t43 = m[2] - off[2];
  float f[2] = {t12, t34}, b[2] = {t21, t43};
  if (!trOk) {   // početak: obe ose oko medijane sva četiri vremena, bez vetra
    long q[4] = {lroundf(t12), lroundf(t21), lroundf(t34), lroundf(t43)};
    trT[0] = trT[1] = median(q, 4);
    trD[0] = trD[1] = 0;
  }
  float T[2], D[2];
  for (int a = 0; a < 2; a++) {
    f[a] = unwrap(f[a], trT[a] - trD[a]);
    b[a] = unwrap(b[a], trT[a] + trD[a]);
    T[a] = (f[a] + b[a]) / 2;
    D[a] = (b[a] - f[a]) / 2;
  }
  t12 = f[0]; t21 = b[0]; t34 = f[1]; t43 = b[1];
  float slip = 2 * (T[0] - T[1]);
  Wind w = wind(t12, t21, t34, t43);
  bool ok = fabsf(slip) < PRESKOK_US;
  if (ok) {
    for (int a = 0; a < 2; a++) { trT[a] = T[a]; trD[a] = D[a]; }
    trOk = true;
    trFail = 0;
  } else if (++trFail >= 5) {
    trOk = false;   // praćenje se izgubilo: kreni ispočetka
  }
  snprintf(last, sizeof(last), "{\"ok\":%s,\"v\":%.2f,\"dir\":%.0f,\"vx\":%.2f,\"vy\":%.2f,\"c\":%.1f,"
                "\"t\":[%.1f,%.1f,%.1f,%.1f],\"slip\":%.1f,\"n\":%d}",
                ok ? "true" : "false", w.speed, w.dir, w.vx, w.vy, w.c,
                t12, t21, t34, t43, slip, n[0]);
  Serial.println(last);
  if (ok && mqtt.connected()) {
    char st[64];
    snprintf(st, sizeof(st), "{\"v\":%.2f,\"dir\":%.0f}", w.speed, w.dir);
    mqtt.publish("anemometar/state", st);
  }
}

// MQTT discovery: Home Assistant sam pravi uređaj "Anemometar" sa dva senzora
void discovery(const char *id, const char *name, const char *tpl, const char *unit, const char *extra) {
  char topic[64], cfg[400];
  snprintf(topic, sizeof(topic), "homeassistant/sensor/anemometar_%s/config", id);
  snprintf(cfg, sizeof(cfg),
           "{\"name\":\"%s\",\"uniq_id\":\"anemometar_%s\",\"stat_t\":\"anemometar/state\","
           "\"val_tpl\":\"{{value_json.%s}}\",\"unit_of_meas\":\"%s\",%s\"avty_t\":\"anemometar/status\","
           "\"dev\":{\"ids\":[\"anemometar\"],\"name\":\"Anemometar\",\"mdl\":\"ESP32 + 4x HC-SR04\"}}",
           name, id, tpl, unit, extra);
  mqtt.publish(topic, cfg, true);
}

void mqttLoop() {
  static uint32_t lastTry = 0;
  if (mqHost.isEmpty() || WiFi.status() != WL_CONNECTED) return;
  if (!mqtt.connected()) {
    if (lastTry && millis() - lastTry < 30000) return;   // pokušaj na 30 s: connect blokira merenje dok čeka
    lastTry = millis();
    mqtt.setServer(mqHost.c_str(), mqPort);
    if (!mqtt.connect("anemometar", mqUser.c_str(), mqPass.c_str(), "anemometar/status", 0, true, "offline")) return;
    discovery("brzina", "Brzina vetra", "v", "m/s", "\"dev_cla\":\"wind_speed\",\"stat_cla\":\"measurement\",");
    discovery("smer", "Smer vetra", "dir", "°", "");
    mqtt.publish("anemometar/status", "online", true);
  }
  mqtt.loop();
}

void setup() {
  Serial.begin(115200);
  for (int p = 0; p < 2; p++) { pinMode(TRIG[p], OUTPUT); digitalWrite(TRIG[p], LOW); }
  for (int e : ECHO) pinMode(e, INPUT);
  prefs.begin("anemometar");
  mqHost = prefs.getString("mh", "");
  mqPort = prefs.getInt("mp", 1883);
  mqUser = prefs.getString("mu", "");
  mqPass = prefs.getString("mw", "");
  mqtt.setBufferSize(512);   // discovery poruke su duže od podrazumevanih 256 B
  if (prefs.getBytes("off", off, sizeof(off)) != sizeof(off))
    Serial.println("{\"err\":\"nema kalibracije, posaljite K <temperatura>\"}");
  selfTest();

  // prvo pokretanje ili nedostupna mreža: AP "Anemometar-Setup" sa portalom na 192.168.4.1
  WiFiManager wm;
  wm.setConfigPortalTimeout(180);   // posle 3 min nastavlja da meri i bez Wi-Fi
  bool wifi = wm.autoConnect("Anemometar-Setup");
  Serial.printf("{\"wifi\":%s,\"ip\":\"%s\"}\n", wifi ? "true" : "false", WiFi.localIP().toString().c_str());

  web.on("/", [] { web.send_P(200, "text/html; charset=utf-8", PAGE); });
  web.on("/data", [] { web.send(200, "application/json", last); });
  web.on("/kal", [] {
    bool ok = startKal(web.arg("t").toFloat());
    web.send(ok ? 200 : 400, "application/json", ok ? "{\"kal\":\"start\"}" : "{\"err\":\"temperatura -30..60\"}");
  });
  web.on("/mqtt", HTTP_GET, [] {
    char j[160];
    snprintf(j, sizeof(j), "{\"h\":\"%s\",\"p\":%d,\"u\":\"%s\",\"conn\":%s}",
             mqHost.c_str(), mqPort, mqUser.c_str(), mqtt.connected() ? "true" : "false");
    web.send(200, "application/json", j);
  });
  web.on("/mqtt", HTTP_POST, [] {
    mqHost = web.arg("h"); mqHost.trim();
    mqPort = web.arg("p").toInt() > 0 ? web.arg("p").toInt() : 1883;
    mqUser = web.arg("u");
    if (web.arg("w").length()) mqPass = web.arg("w");   // prazno polje = lozinka ostaje ista
    prefs.putString("mh", mqHost); prefs.putInt("mp", mqPort);
    prefs.putString("mu", mqUser); prefs.putString("mw", mqPass);
    mqtt.disconnect();
    web.sendHeader("Location", "/");
    web.send(303);
  });
  web.begin();
}

void loop() {
  static uint32_t start = millis();
  long f[2];
  for (int p = 0; p < 2; p++) {
    measure(p, f);
    for (int i = 0; i < 2; i++) {
      int k = 2 * p + i;
      if (f[i] > 0 && n[k] < MAXN) buf[k][n[k]++] = f[i];
    }
    delay(PAUZA_MS);
  }
  if (millis() - start >= 1000) {
    endWindow();
    for (int &x : n) x = 0;
    start = millis();
  }
  if (Serial.available()) command();
  web.handleClient();
  mqttLoop();
}
