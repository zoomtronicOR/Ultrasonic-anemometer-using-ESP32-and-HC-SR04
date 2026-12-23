# Snimci osciloskopa — test pojedinačnih modula (2026-12-24)

Agilent DSO3062A, 1 ms/div, 2 V/div. CH1 (žuto) = TRIG (GPIO25), CH2 (zeleno) = ECHO na pinu modula.
Okidanje CH1 rising. Kursor A na −50 µs, kursor B na ivici ECHO (vreme od okidanja).
Svi moduli na istoj postavci: 79 cm od zida, 27 °C (vreme leta 4544 µs).

| Modul | Serija | ECHO↑ (kursor B) | ECHO↓ (kursor B) | Program v2: R / F [µs] |
|---|---|---|---|---|
| 1 | stara | [0,47 ms](modul1_echo_rast.jpg) | [4,95 ms](modul1_echo_pad.jpg) | 453 / 4968 |
| 2 | stara | [0,51 ms](modul2_echo_rast.jpg) | [4,99 ms](modul2_echo_pad.jpg) | 457 / 4975 |
| 3 | stara | [0,51 ms](modul3_echo_rast.jpg) | [4,99 ms](modul3_echo_pad.jpg) | 451 / 5002 |
| 4 | stara | [0,51 ms](modul4_echo_rast.jpg) | [4,95 ms](modul4_echo_pad.jpg) | 449 / 4979 |
| 5 | nova | [2,27 ms](modul5_echo_rast.jpg) | [5,59 ms](modul5_echo_pad.jpg) | 2209 / ~5600 |
| 6 | nova | [2,23 ms](modul6_echo_rast.jpg) | [5,43 ms](modul6_echo_pad.jpg) | 2192 / 5436 |
| 7 | nova | [2,27 ms](modul7_echo_rast.jpg) | [5,39 ms](modul7_echo_pad.jpg) | 2210 / 5388 |

Kursor na 1 ms/div ima tačnost ±10–20 µs; program meri R i F od pada TRIG (TRIG traje 10 µs), pa su razlike u tom okviru.
