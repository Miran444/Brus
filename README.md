# Brus - ESP32-S3 Projekt

Projekt za mikrokontroler ESP32-S3.

## Opis projekta

[Dodajte opis vašega projekta]

## Strojne zahteve

- ESP32-S3 DevKit
- USB kabel
- S45: izhod optosklopnika na GPIO42 z zunanjim pull-up uporom na 3,3 V;
  signal na GPIO42 ne sme preseči 3,3 V. Vhod IN3 na SN65HVS882 se za S45
  ne uporablja več.

Števec S45 šteje naraščajoče robove s prekinitvijo GPIO42, ne glede na to,
v katerem stanju se senzor ustavi. Signal mora imeti en čist naraščajoči rob
na impulz; motnje ali odboji kontaktov lahko povzročijo napačno štetje.
Pred uporabo stroja preverite štetje z znanim številom impulzov.

## Programske zahteve

- PlatformIO
- Visual Studio Code

## Navodila za uporabo

1. Odprite projekt v VS Code s PlatformIO
2. Priključite ESP32-S3 na računalnik
3. Pritisnite `PlatformIO: Upload` za nalaganje kode
4. Odprite `PlatformIO: Serial Monitor` za ogled izpisa

## Avtor

[Vaše ime]

## Licenca

[Tip licence]
