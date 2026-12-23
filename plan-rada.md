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
- Šum ±25 µs po merenju → usrednjavanje + medijana.
- U anemometar idu moduli 1–4 (ista serija); 5–7 rezerva.

## Sledeće

- [ ] Test para: dva modula okrenuta jedan prema drugom (S1 šalje, S2 prima)
  - izmeriti F u paru, rasipanje, uticaj rastojanja
  - proveriti da li modul koji samo prima (bez sopstvenog TRIG) ispravno detektuje tuđi paket
- [ ] Izbor rasporeda: koji modul ide na koju poziciju (S1–S4)
- [ ] Finalni firmware: merenje po smerovima, kalibracija nule, filtriranje, proračun brzine i smera
- [ ] Montaža na nosač
- [ ] Kalibracija nule u zatvorenoj kutiji (bez vetra)
- [ ] Test na vetru / poređenje sa referentnim anemometrom
