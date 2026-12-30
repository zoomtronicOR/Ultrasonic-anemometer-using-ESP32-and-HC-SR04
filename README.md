# Ultrazvučni anemometar sa ESP32 i HC-SR04

Merenje brzine i smera vetra pomoću četiri HC-SR04 modula na krstastom nosaču i ESP32.
Brzina vetra se računa iz razlike vremena leta zvuka u suprotnim smerovima.

![Nosač](anemometar_4x_hcsr04_krstasti_nosac.png)

## Sadržaj

| Fajl / folder | Opis |
|---|---|
| [ultrazvucni-anemometar.md](ultrazvucni-anemometar.md) | princip rada, šema povezivanja, plan testiranja |
| [anemometar-montaza-i-testiranje.html](anemometar-montaza-i-testiranje.html) | uputstvo za montažu i testiranje |
| [evidencija-modula.md](evidencija-modula.md) | merenja svih HC-SR04 modula i zaključci |
| [plan-rada.md](plan-rada.md) | stanje projekta i sledeći koraci |
| [test_jedan_modul/](test_jedan_modul/) | PlatformIO test program za jedan modul |
| [test_parovi/](test_parovi/) | PlatformIO test program za oba para na nosaču |
| [anemometar/](anemometar/) | firmware anemometra (merenje, kalibracija, Wi-Fi, web stranica) |
| [osciloskop/](osciloskop/) | pokušaj USB veze sa osciloskopom Agilent DSO3062A |
| [hardver-predlog/](hardver-predlog/index.html) | predlog novog mernog dela (TDC1000 + TDC7200): blok šema, veze, delovi |

## Hardver

- ESP32 DevKit
- 4× HC-SR04 (testirano 7 modula, numerisani 1–7)
- TRIG S1+S2 → GPIO25, TRIG S3+S4 → GPIO26
- ECHO S1..S4 → GPIO34, 35, 32, 33, svaki preko razdelnika 1 kΩ / 2 kΩ (5 V → 3,3 V)
- napajanje modula 5 V

## Test program

```
cd test_jedan_modul
pio run -t upload
```

Serijski port 115200 baud. Ispis po merenju: `R=` TRIG↓→ECHO↑, `F=` TRIG↓→ECHO↓, `W=` širina ECHO (µs).

## Stanje

Vidi [plan-rada.md](plan-rada.md).

## Firmware

```
cd anemometar
pio run -t upload
```

- Prvo pokretanje: Wi-Fi mreža **Anemometar-Setup**, portal na 192.168.4.1 za izbor mreže (WiFiManager).
- Web stranica: `http://<IP uređaja>` — kompas, brzina, grafikon 5 min, brojevi, kalibracija nule. JSON: `/data`.
- MQTT: broker, port, korisnik i lozinka se upisuju na web stranici (čuvaju se u ESP32). Home Assistant sam pronalazi uređaj **Anemometar** (brzina i smer vetra). Teme: `anemometar/state`, `anemometar/status`.
- Napomena: brzina je gruba (HC-SR04 ograničenje, vidi evidenciju); smer je pouzdan.
- Serijski port 115200: jedan JSON red u sekundi; komanda `K 20.5` = kalibracija nule na 20,5 °C, `?` = pomaci.
- Kalibracija nule: senzori pokriveni (bez vetra), upisati stvarnu temperaturu; traje 11 s, čuva se u memoriji ESP32.
