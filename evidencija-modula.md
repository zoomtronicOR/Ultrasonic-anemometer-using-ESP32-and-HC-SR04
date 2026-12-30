# Testiranje pojedinačnih HC-SR04 modula

Faza: test pojedinačnih modula pre montaže anemometra (vidi [ultrazvucni-anemometar.md](ultrazvucni-anemometar.md), odeljak 6).
Period: 2026-12-22 – 2026-12-23. Nastavak: 2026-12-24 (merenja osciloskopom).

## 1. Postavka

- ESP32 na COM7, test program [test_jedan_modul/src/main.cpp](test_jedan_modul/src/main.cpp):
  TRIG 10 µs svakih ~200 ms, `pulseIn(ECHO, HIGH, 30000)`, ispis širine ECHO na 115200 baud.
- Povezivanje kao u uputstvu: TRIG → GPIO25, ECHO → GPIO34 preko razdelnika 1 kΩ / 2 kΩ, VCC 5 V.
- Modul usmeren upravno na zid, rastojanje mereno metrom od vrha aluminijumskog kućišta piezo elementa.
- Temperatura: prostorija 26,8 °C, na mestu senzora 27 °C → c = 331,3 + 0,606·27 = 347,7 m/s.
- Očekivano vreme leta: t = 2·d / c. Pomak = širina ECHO − t.
- Po modulu: ~48 merenja za 10 s, grupisano po 25 µs (jedna perioda od 40 kHz).
- Osciloskop Agilent DSO3062A, sonde 10X, CH1 = TRIG, CH2 = ECHO na pinu modula, okidanje CH1 rising, Normal.

Flešovanje (stari PIO 6.1.18 iz Python312 ne radi sa ovim projektom):

    cd test_jedan_modul
    ~/.platformio/penv/Scripts/pio.exe run -t upload

## 2. Serije modula

| Serija | Moduli | Starost |
|---|---|---|
| stara | 1, 2, 3, 4 | > 5 godina |
| nova | 5, 6, 7 | kupljeni 2026 |

## 3. Rezultati (serijski port)

| # | Serija | Datum | d [cm] | t očekivano [µs] | ECHO širina [µs] | Rasipanje | Pomak [µs] | Ocena |
|---|---|---|---|---|---|---|---|---|
| 1 | stara | 12-22 | 79,0 | 4545 | 4742 (4741–4744) | ±2 µs | +197 | najstabilniji |
| 2 | stara | 12-22 | 82,1 | 4722 | 4367–4719, pros. 4447 | ~350 µs, koraci od 25 µs | ≈ −275 | problematičan: preskače periode |
| 3 | stara | 12-23 | 82,0 | 4717 | 4691–4742, pros. 4711 | ±1 perioda | ≈ −6 | dobar |
| 4 | stara | 12-23 | 82,0 | 4717 | 4700–4743, pros. 4721; 1/49 ispad 4435 | ±1 perioda | ≈ +4 | dobar |
| 5 | nova | 12-23 | 82,0 | 4717 | 3423–3785, najviše ~3550 | ±2 periode + grupa ~3750 | ≈ −1150 | nerazjašnjeno |
| 6 | nova | 12-23 | 81,0 | 4660 | 3306–3670, grupe ~3330 i ~3620 | ±2 periode + skok ~290 µs | ≈ −1040 / −1330 | nerazjašnjeno |
| 7 | nova | 12-23 | 82,0 | 4717 | 3436–3800, najviše ~3450–3475 | ±1 perioda + rep do ~3675 | ≈ −1250 | nerazjašnjeno |

Nijedan modul nije dao „Nema odjeka“ u čistom merenju.

Napomene uz merenja:
- Modul 1: prvo očitavanje je bilo ~4100 µs (70 cm), verovatno pre konačnog postavljanja; posle postavljanja na 79 cm stabilno 4742 µs.
- Modul 5: prva dva merenja odbačena (odjek od predmeta / ruka ispred modula). Važi treće merenje, bez prepreka.

## 4. Merenja osciloskopom

| # | TRIG nivo / širina | ECHO na modulu | ECHO na GPIO34 | TRIG↓ → ECHO↑ | TRIG↑ → ECHO↓ |
|---|---|---|---|---|---|
| 1 | 3,36 V / 10 µs | 5,04 V | 3,36 V | 520 µs | 5,24 ms |
| 2 | 3,36 V | 4,96 V | nije mereno (isti razdelnik) | 464 µs | nije mereno |
| 7 | — | — | — | ~2,2–2,27 ms (od TRIG↑) | 5,39 ms (izmereno, kad je širina ~3200 µs) |
| 3–6 | — | — | — | — | — |

Modul 7, ponovljeno 2026-12-24 (dan 2) na 79 cm: širina ECHO ~4460 µs (povremeno ~4000), očekivano 4544 µs → pomak ≈ −84 µs.
Dan 1 (82 cm) bio je ≈ −1250 µs → jučerašnja skraćena merenja modula 5–7 verovatno su posledica postavke, ne modula. Module 5 i 6 ponoviti.
Nekoliko minuta kasnije, isti modul 7, ista postavka: širina 3164–3236 µs (stabilno), TRIG↑→ECHO↓ = 5,39 ms.
→ Modul 7 menja stanje: širina čas ~4460, čas ~3200 µs. Hipoteza: ECHO↓ (dolazak odjeka) je stabilan, a ECHO↑ šeta (~0,9 ↔ ~2,2 ms).
Ako je tačno: kod nove serije širina ECHO nije pouzdana mera; meriti od TRIG do ECHO↓. Proveriti persistence-om.

### Test program v2 (2026-12-24): meri obe ivice od pada TRIG
Ispis `R=` TRIG↓→ECHO↑, `F=` TRIG↓→ECHO↓, `W=` širina [µs], micros(), prekidi isključeni tokom merenja.

| # | d [cm] | t leta [µs] | R [µs] | F [µs] | W [µs] | F − t leta [µs] | Napomena |
|---|---|---|---|---|---|---|---|
| 7 | 79 | 4544 | 2210 (±2) | 5388 (5374–5428, 2 periode) | 3177 | ≈ 844 | ~10 000 merenja, stanje ~4460 se nije ponovilo |
| 5 | 79 | 4544 | 2209 (±1) | ~5590 (5573–5625; 3/56 na ~5775) | ~3392 | ≈ 1046 | 56 + 58 merenja; retki ispadi +6…+23 periode; osciloskop potvrdio ECHO↑ 2,27 ms, ECHO↓ 5,59 ms (od TRIG↑) |
| 6 | 79 | 4544 | 2192 (±1) | ~5436 (5421–5475, 2 periode) | ~3244 | ≈ 892 | 58 merenja, nema ispada; osciloskop: ECHO↑ 2,23 ms, ECHO↓ 5,43 ms (od TRIG↑) |
| 3 | 79 | 4544 | 451 (±2) | ~5002 (4989–5042, 2 periode) | ~4551 | ≈ 458 | stara serija; 59 merenja, nema ispada; W ≈ vreme leta (+7 µs); osciloskop: ECHO↑ ~0,51 ms |
| 4 | 79 | 4544 | 449 (±2) | ~4979 (4961–5013, 2 periode) | ~4530 | ≈ 435 | stara serija; 59 merenja, nema ispada; W ≈ vreme leta (−14 µs); osciloskop: ECHO↑ ~0,51 ms, ECHO↓ 4,95 ms |
| 1 | 79 | 4544 | 453 (±2) | ~4968 (4954–5002, 2 periode) | ~4515 | ≈ 424 | stara serija; 59 merenja, nema ispada; osciloskop: ECHO↑ 0,47 ms. Dan 1 W = 4742 (+197) → dan 1 postavka verovatno drugačija |
| 2 | 79 | 4544 | 457 (±2) | ~4975 (4964–5018, 2 periode) | ~4518 | ≈ 431 | stara serija; 59 merenja, nema ispada, NEMA preskakanja perioda; osciloskop: ECHO↑ ~0,51 ms. Dan 1 problemi → postavka |

### Sažetak dana 2 (sva merenja na istom mestu, 79 cm, 27 °C)

| # | Serija | R [µs] | F [µs] | F − t leta [µs] | Ispadi |
|---|---|---|---|---|---|
| 1 | stara | 453 | 4968 | 424 | — |
| 2 | stara | 457 | 4975 | 431 | — |
| 3 | stara | 451 | 5002 | 458 | — |
| 4 | stara | 449 | 4979 | 435 | — |
| 5 | nova | 2209 | ~5600 | ~1050 | retki, +6…+23 periode |
| 6 | nova | 2192 | 5436 | 892 | — |
| 7 | nova | 2210 | 5388 | 844 | — |

Snimci osciloskopa za svih 7 modula: [osciloskop/slike/](osciloskop/slike/README.md).

Rasipanje F kod svih: ±1 perioda (25 µs). Merenja dana 1 (različita postavka) nisu merodavna za poređenje.

Stara serija: ECHO↑ ~0,45 ms, širina ≈ vreme leta. Nova serija: ECHO↑ ~2,2 ms, širina ≠ vreme leta.
F (TRIG↓→ECHO↓) je upotrebljiv za obe serije → finalni kod meri F; razliku po modulu/smeru uklanja kalibracija nule.

Zaključak (privremen): kod modula 7 R je stabilan, F nosi informaciju o vremenu leta, širina W ≠ vreme leta.
Za novu seriju u finalnom kodu meriti od TRIG do ECHO↓.

- Razdelnik ispravan: 5,04 V → 3,36 V (2/3), unutar granice ESP32. Ivice ECHO na GPIO34 neizobličene.
- Na TRIG ivici prebačaj do ~5 V (dugačka masa sonde), nije bitan.
- Multimetar ne može da izmeri ECHO (impuls ~2 % vremena) → samo osciloskopom.

## 5. Zaključci do sada

(Revidirano 2026-12-24 posle merenja svih 7 modula na istom mestu programom v2.)

1. Svih 7 modula je ispravno: stabilan odjek, nema ispada „Nema odjeka“, rasipanje F ±1 perioda (25 µs).
   Problemi dana 1 (modul 2 „preskače periode“, skraćen ECHO kod 5–7) bili su posledica postavke, ne modula.
2. Stara serija (1–4): ECHO↑ ~450 µs posle TRIG↓, širina ECHO ≈ vreme leta. Međusobno vrlo slični (F u rasponu 34 µs).
3. Nova serija (5–7): ECHO↑ ~2200 µs posle TRIG↓ (fiksno, ±1 µs), širina ECHO NIJE vreme leta.
   F − t leta: 844–1050 µs, razlika među modulima do ~200 µs. Modul 5 ima retke ispade.
4. Za finalni firmware: meriti F = TRIG↓ → ECHO↓ (radi za obe serije). Stalni pomak po smeru ukloniti kalibracijom nule
   uz stvarnu temperaturu (1 °C ≈ 8 µs na 79 cm). Šum ±25 µs po merenju → usrednjavanje + medijana.
5. Predlog: sva 4 senzora iz stare serije (1, 2, 3, 4) — ista elektronika, isto kašnjenje, slično starenje.
   Nova serija (6, 7, pa 5) kao rezerva.

## Status (2026-12-24, kraj dana)

Test pojedinačnih modula ZAVRŠEN: svih 7 izmereno na istom mestu (79 cm, 27 °C) programom v2 i potvrđeno osciloskopom.
Na ESP32 (COM7) ostaje program v2 (`test_jedan_modul/`, ispis R/F/W).
Sledeće (kasnije, po dogovoru): test para — dva modula okrenuta jedan prema drugom, S1 šalje, S2 prima.

## 6. Plan za nastavak (2026-12-24) — tačke 1–3 urađene, zamenjene programom v2

1. Modul 3 ili 4 ponovo na isto mesto → mora dati ~4700 µs (provera da se postavka nije promenila).
2. Modul 5, 6 ili 7, osciloskop 1 ms/div: TRIG→ECHO↑ i TRIG→ECHO↓.
   - ECHO↑ kasno (~1,7 ms), ECHO↓ ~5,2 ms → modul ispravan, samo veće interno kašnjenje.
   - ECHO↑ ~0,5 ms, ECHO↓ rano i šeta → modul reaguje pre odjeka, nepogodan.
3. TRIG→ECHO↑ za sve module (200 µs/div, kursori).
4. Paket od 40 kHz na T pinu predajnika (CH1 na T pin, CH2 ECHO, okidanje CH2↑, 100 µs/div, T marker na sredini) — za modul 1, modul 2 i jedan novi: gde je stvarna emisija u odnosu na ECHO↑.
5. Persistence (Display → Persistence) na ECHO↓ za izabrane module: koliko ivica šeta.
6. Konačan izbor 4 modula i parova S1–S2 / S3–S4, pa test para (plan testiranja, tačka 1).

## 7. Test parova na nosaču (2026-12-30)

Montaža: S1 zapad = modul 1, S2 istok = modul 2, S3 sever = modul 3, S4 jug = modul 4.
L (mrežica–mrežica) = 174 mm za oba para → vreme leta ~500 µs na 27 °C.
Program [test_parovi/](test_parovi/): naizmenično okida par 1–2 (GPIO25) i par 3–4 (GPIO26), ispisuje F = TRIG↓→ECHO↓ za svaki modul (µs). ~5 Hz.

| Prijemnik | Smer | F srednje [µs] | Raspon [µs] |
|---|---|---|---|
| S1 (zapad) | I→Z | 961 | 943–989 |
| S2 (istok) | Z→I | 951 | 936–965 |
| S3 (sever) | J→S | 920 | 915–944 |
| S4 (jug) | S→J | 979 | 973–1003 |

Svi smerovi rade, nema ispada. Razlike među modulima (do ~60 µs) uklanja kalibracija nule.

Šum u mirnom vazduhu (30 s, 149 merenja), razlika suprotnih smerova; osetljivost 2L/c² ≈ 2,9 µs po m/s:

| Osa | Srednja razlika [µs] | std 1 merenja | std proseka 10 merenja |
|---|---|---|---|
| X (S2−S1) | −10,0 | 11,1 µs (3,8 m/s) | 3,1 µs (1,1 m/s) |
| Y (S4−S3) | +58,8 | 10,9 µs (3,8 m/s) | 4,5 µs (1,6 m/s) |

Zaključak: glavni izvor šuma je preskakanje periode od 40 kHz (25 µs ≈ 8,7 m/s). Usrednjavanje pomaže manje od √N
(stanja preskakanja traju duže) → finalni firmware: veća brzina merenja (više uzoraka u sekundi) + medijana + prosek.
Realna očekivana tačnost sa HC-SR04: reda ±1 m/s posle usrednjavanja ~1–2 s.

### Brza varijanta (2026-12-30): pauza 10 ms posle svakog para → 45,8 Hz po paru

Analiza: [test_parovi/sum.py](test_parovi/sum.py) (`python sum.py 120`). Mirni vazduh, 120 s, 5498 merenja, 0 ispada.

| Osa | 1 merenje | Prosek 1 s | Medijana 1 s | Raspon medijana (120 s) |
|---|---|---|---|---|
| X (S2−S1) | ±3,71 m/s | ±0,71 m/s | **±0,24 m/s** | 1,39 m/s |
| Y (S4−S3) | ±4,32 m/s | ±0,62 m/s | **±0,09 m/s** | 1,04 m/s |

Zaključak: brže merenje + medijana u prozoru od 1 s smanjuje šum ~15× u odnosu na 5 Hz / prosek.
Medijana nije preskočila ceo period (raspon ≪ 8,7 m/s), ali u mirnom vazduhu; na vetru se odnos nivoa može menjati.
Za firmware: 46 Hz po paru, medijana 1 s. Zaštita od preskoka: zbir t12+t21 mora biti jednak zbiru t34+t43 (oba = 2L/c);
odstupanje ~25 µs znači preskok periode u jednom smeru.

## 8. Firmware v1 na nosaču (2026-12-30)

[anemometar/](anemometar/): 46 Hz po paru, medijana 1 s (uvek stvarni uzorak), kalibracija nule = medijana 11 jednosekundnih medijana,
provera preskoka |(t12+t21) − (t34+t43)| < 8 µs, Wi-Fi preko WiFiManager-a, web stranica.

Probna kalibracija (27 °C, mirni vazduh): pomaci S1..S4 = 465,5 / 460,5 / 418,5 / 476,5 µs.
Posle kalibracije, 64 s mirnog vazduha:

| | srednje | std | min | max |
|---|---|---|---|---|
| vx | −0,09 m/s | 0,21 | −0,70 | 0,00 |
| vy | −0,02 m/s | 0,19 | −0,35 | +0,69 |
| brzina | 0,16 m/s | 0,25 | 0,00 | 0,70 |

12/64 prozora (19 %) odbačeno zbog preskoka periode (slip −21…−26 µs) — provera ih ispravno hvata.

### Test sa vetrom (2026-12-30): ventilator ~6 m/s (ručni anemometar), pravac S–J

Zapis `/data` 150 s. Bez vetra t34 = t43 ≈ 500,5 µs. Sa vetrom (sa severa):

| | bez vetra | očekivano za 6 m/s (±L·v/c² = ±8,6 µs) | izmereno (većina) | povremeno |
|---|---|---|---|---|
| t34 (S→J) | 500,5 | ~492 | **469,5** | 491,5 / 494,5 |
| t43 (J→S) | 500,5 | ~509 | **525,5–527,5** | — |

Prikazano ~20 m/s umesto 6. Uzrok: vetar menja amplitudu signala na prijemniku, pa HC-SR04 okida na susednoj periodi
(t34: 491,5 → 469,5 = jedna perioda). Preskoci u suprotnim smerovima su suprotnog znaka, pa se u zbiru t34+t43 poništavaju —
postojeća provera preskoka ih NE vidi. Dodatno: S2 (t12) preskače i bez vetra (477,5 umesto 500,5).
Zaključak: merenje vetra zahteva razrešavanje periode (unwrap); ovako je firmware v1 neupotrebljiv na vetru.

### Test sa vetrom posle softverske korekcije preskoka (2026-12-30), 2× 30 s, sa severa, ~6 m/s

| | vetar 1 | vetar 2 |
|---|---|---|
| prikazana brzina | 3,5–3,9 m/s | 2,1–2,5 m/s |
| smer | 0° (sever) ✔ | 0° (sever) ✔ |
| t34 (niz vetar), očekivano −8,6 µs | −8 µs ✔ | −6 µs |
| t43 (uz vetar), očekivano +8,6 µs | +2 µs ✘ | 0…+2 µs ✘ |
| odbačeno (provera) | ~50 % | ~35 % |

Korekcija je uklonila skokove od cele periode (nema više 20 m/s), mirovanje 0–0,5 m/s, smer tačan.
Brzina je i dalje 40–60 % stvarne i razlikuje se između dva ista vetra. t43 se pomera mnogo manje od očekivanog:
HC-SR04 okida na pragu amplitude, pa se trenutak detekcije pomera i kontinualno sa jačinom signala (ne samo za cele periode).
Taj pomak zavisi od turbulencije i ne može se ukloniti softverom ni jednim faktorom skaliranja.
Zaključak: sa HC-SR04 pouzdan je smer, brzina samo grubo. Za tačnu brzinu treba fazna/vremenska detekcija (drugi hardver).
