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

## Referenčni hod

Referenčni hod uporablja najnižjo nastavljivo hitrost (50 %). Začetni spust
do S43, dvig do S46 in povratek do varnega zgornjega kota so omejeni na
20 sekund vsak; po prekoračitvi program ustavi vreteno in izpiše napako.
Odziv je odvisen od izvajanja programske zanke, zato ta omejitev ne
nadomešča neodvisnih varnostnih zaščit.

## Mirovanje zaslona

Samo na strani pgModeOFF (stran 1) se po 15 sekundah mirovanja izklopi
osvetlitev zaslona Nextion. Pri tem morata biti oba vhoda S1 (ročno in
avtomatsko) neaktivna in izhodi izklopljeni. Ob signalu na katerem koli
vhodu S1, dotiku ali prehodu na drugo stran se obnovi shranjena svetlost
Nextion (`dims`). Ob dotiku ali spremembi strani se čas mirovanja šteje
znova. Na straneh z nastavitvami zaslon ostane prižgan.
Vhodi se berejo približno vsakih 100 ms.

Izklopi se samo osvetlitev, ne napajanje ali zaslon na dotik. ESP32 ostane
aktiven, ker sta vhoda S1 povezana prek zaporednega vhodnega registra in ne
neposredno na GPIO za prebujanje.

## Komunikacija z zaslonom

Po zahtevi za menjavo strani ESP počaka na ustrezni dogodek `PAGE:` iz
Nextiona, preden pošlje podatke za stran. Če potrditev ne prispe v treh
sekundah, napako izpiše na serijski monitor; krmiljenje stroja med čakanjem
še naprej deluje, ročni premiki, vezani na stran, pa so onemogočeni. Vsaka
stran v HMI mora ob prikazu poslati svoj `PAGE:` dogodek.
Ob ponovnem zagonu zaslona mora HMI poslati zagonsko zaporedje
`00 00 00 FF FF FF 88 FF FF FF`, nato pa dogodke `PAGE:` za prikazane strani.

## Programske zahteve

- PlatformIO
- Visual Studio Code

## Izpisi na serijski monitor

V `include/config.h` nastavite stikala `PRINT_DEBUG_*` na `1` za vklop
ali `0` za izklop posameznih izpisov. Po spremembi program ponovno
prevedite in naložite. Stikalo `PRINT_DEBUG_STATUS` upravlja periodični
povzetek, ki lahko vsebuje tudi stanja izhodov in temperaturnega alarma.
`PRINT_DEBUG_INPUTS` ob spremembi izpiše surovo 16-bitno stanje ter imena
vseh spremenjenih vhodov in njihove nove surove vrednosti (0 ali 1). Vhod
brez preslikave je označen s številko bita. Izpis ne vključuje S45, ki je
priključen neposredno na GPIO42.
Stikala ne vplivajo na delovanje stroja ali opozorila na zaslonu; drugi
diagnostični in varnostni izpisi ostanejo aktivni.

## Navodila za uporabo

1. Odprite projekt v VS Code s PlatformIO
2. Priključite ESP32-S3 na računalnik
3. Pritisnite `PlatformIO: Upload` za nalaganje kode
4. Odprite `PlatformIO: Serial Monitor` za ogled izpisa

## Avtor

[Vaše ime]

## Licenca

[Tip licence]
