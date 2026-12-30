# Plan rada

## Urađeno

- [x] Projekat, šema i nosač (uputstvo, crtež nosača)
- [x] Test program za jedan modul (v1: `pulseIn`, v2: merenje obe ivice ECHO od TRIG)
- [x] Test pojedinačnih modula, svih 7, na istoj postavci (79 cm, 27 °C), potvrđeno osciloskopom — 2026-12-24
  - svi moduli ispravni, rasipanje ±1 perioda od 40 kHz (25 µs)
  - stara serija (1–4): ECHO↑ ~450 µs posle TRIG, širina ECHO ≈ vreme leta
  - nova serija (5–7): ECHO↑ ~2200 µs posle TRIG, širina ECHO ≠ vreme leta
  - detalji: [evidencija-modula.md](evidencija-modula.md)

## Odluke

- Firmware meri F = TRIG↓ → ECHO↓ (radi za obe serije), ne širinu ECHO.
- Stalni pomak po smeru uklanja se kalibracijom nule uz stvarnu temperaturu.
- Merenje 46 Hz po paru, medijana u prozoru od 1 s; provera preskoka periode preko zbira t12+t21 = t34+t43.
- U anemometar idu moduli 1–4 (ista serija); 5–7 rezerva.

## Sledeće

- [x] Montaža na nosač: S1 zapad = 1, S2 istok = 2, S3 sever = 3, S4 jug = 4; L = 174 mm — 2026-12-30
- [x] Test oba para na nosaču: svi smerovi rade; šum ~3,8 m/s po merenju, ~1–1,6 m/s posle 10 merenja — 2026-12-30
- [x] Brzo merenje (45,8 Hz po paru) + medijana 1 s: šum ±0,1–0,25 m/s u mirnom vazduhu — 2026-12-30
- [x] Firmware v1: merenje 46 Hz, medijana 1 s, kalibracija nule, provera preskoka, brzina i smer, WiFiManager, web stranica — 2026-12-30
- [x] MQTT za Home Assistant (discovery: brzina, smer), podešavanje brokera na web stranici — 2026-12-30 (nije testirano sa brokerom)
- [ ] Kalibracija nule u zatvorenoj kutiji (bez vetra), sa stvarnom temperaturom
- [x] Test na vetru (ventilator 6 m/s): smer tačan, brzina 40–60 % stvarne; uzrok: pomak detekcije sa amplitudom kod HC-SR04 — 2026-12-30
- [x] Odluka: ostaje HC-SR04 (smer + gruba brzina) — 2026-12-30. Predlog TDC hardvera za kasnije: [hardver-predlog/index.html](hardver-predlog/index.html)
