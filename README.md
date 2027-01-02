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

## Mehki prehod vretena

PWM motorja vretena se spreminja s hitrostjo 0–100 % v eni sekundi;
manjše spremembe trajajo sorazmerno manj. Pri spremembi smeri PWM najprej
pade na nič, nato se spremeni smer in PWM ponovno narašča. Običajna
ustavitev z gumbom cikla ali referenčnega hoda je postopna. Ob doseženem
kotu, končnem stikalu, izpustu ročne tipke ali varnostni ustavitvi se PWM
izklopi takoj. Končna stikala in kalibrirane meje so aktivne tudi med
postopnim ustavljanjem; pri avtomatskem ciklu veljata tudi nastavljena kota.

Prehod izvaja programska zanka, zato je odvisen od njenega časa izvajanja.
Mehko ustavljanje pomeni nadaljnji premik in ni varnostna funkcija; pred
uporabo preverite delovanje in zavorno pot na stroju. Motor brusnega kamna
krmili kontaktor, ne PWM, zato ta prehod nanj ne vpliva.

## Referenčni hod

Referenčni hod se izvede dvakrat, pri 50 % in pri 100 % hitrosti. Posamezni
pomiki so časovno omejeni s `SPINDLE_MOVE_TIMEOUT`; po prekoračitvi program
ustavi vreteno in izpiše napako. Odziv je odvisen od izvajanja programske
zanke, zato ta omejitev ne nadomešča neodvisnih varnostnih zaščit.

Izmerjena časa in ocena se shranijo v NVS. Avtomatski cikel se ne zažene,
če ti časi niso veljavni; razlog je izpisan na strani pgModeAUTO.

Ob zagonu cikla se iz teh časov z linearno interpolacijo izračuna čas za
celoten razpon, nato pa sorazmerno kotu pomika (povečanemu za dvakratno
`SPINDLE_BACKLASH_ANGLE`) in z dodatkom 3 s omejitev za spust in dvig
(najpočasnejša nastavljena hitrost) ter za pomik v začetni kot (58 %).

Med pomiki v avtomatskem ciklu se cikel ustavi z napako tudi, če
`SPINDLE_PULSE_TIMEOUT_MS` (1 s) ni novega impulza S45.

Med celotnim avtomatskim ciklom, vključno s pozicioniranjem, mora biti kot
med `angleStop - 1°` in `angleStart + 1°` (meji sta dovoljeni). Ob
prekoračitvi se izhodi izklopijo in prikaže napaka
`Kot izven delovnega obmocja!`. Zato se cikel zunaj tega območja ne more
začeti niti pozicionirati v začetni kot. Preverjanje uporablja zadnji
odčitek senzorja, ki se osvežuje približno vsakih 300 ms; odziv je odvisen
tudi od izvajanja programske zanke in ne nadomešča neodvisnih varnostnih
zaščit.

Ob koncu vsakega cikla se ponovno prebere stikalo S2. Nova nastavitev
število ciklov poveča, zmanjša ali preklopi v neprekinjeni način oziroma iz
njega. Če je nastavljeno število že doseženo ali preseženo, se avtomatika
zaključi. Če stikalo takrat ne kaže nobenega položaja, velja prejšnja
nastavitev.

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
diagnostični in varnostni izpisi ostanejo aktivni. `PRINT_DEBUG_ALARM`
vklopi dodatni izpis ob klicu `emergencyStop()`, ne upravlja pa kategorij
ERROR in WARNING.

## Bluetooth diagnostika

Dogodki ERROR in WARNING ter INFO in PROCESS avtomatskega cikla se izpišejo
na Serial in pošljejo prek BLE. Telefonski filtri ne vplivajo na Serial ali
delovanje stroja. Drugi obstoječi diagnostični izpisi ostanejo samo na Serial.
Periodični testni sporočili sta odstranjeni. Ob neuspešni inicializaciji BLE
se napaka izpiše na Serial, delovanje programa pa se nadaljuje.

INFO v avtomatskem ciklu vsebuje start (število ciklov, začetni in končni
kot), konec vsakega cikla (trajanje cikla v sekundah) in konec avtomatike (zaključeno,
ustavljeno ali napaka, s številom izvedenih ciklov in skupnim časom
dokončanih ciklov). INFO vsebuje tudi cilinder (premiki NOTER/VEN in trajanje
prejšnjega premika). PROCESS vsebuje podatke o vretenu (začetek in povzetek
spusta in dviga ter pozicioniranje). Pogostejši izpis (smer, faza, PWM, kot,
impulzi S45 ob spremembi faze in vsako `PROCESS_LOG_INTERVAL_MS`) je privzeto
izklopljen; vklopi ga `PRINT_DEBUG_SPINDLE_PROCESS`. Kategoriji se filtrirata z
`INFO ON|OFF` in `PROCESS ON|OFF`.

INFO in PROCESS zdaj zajemata tudi referenčni hod.

V aplikaciji Serial Bluetooth Terminal izberite Bluetooth LE in napravo
`Brus Debug`. Uporabite profil Nordic UART (NUS) in pri pošiljanju ukazov
nastavite zaključek vrstice LF ali CRLF. Ukazi `ERROR OFF` in `ERROR ON`
izklopijo oziroma vklopijo pošiljanje napak, `WARNING OFF` in `WARNING ON`
pa opozoril. `ALL OFF` in `ALL ON` upravljata vse filtre. `STATUS` prikaže
filtre in števce, `HELP` pa seznam ukazov. Ob zagonu sta kategoriji
vklopljeni; filtri se ohranijo ob odklopu, ne pa ob ponovnem zagonu.

ERROR vključuje varnostne ustavitve, napake cikla, cilindra in referenčnega
hoda ter odsoten senzor ali magnet. WARNING vključuje zavrnitve zagona,
dosežene meje pri ročnem gibanju, napačne nastavitve in komunikacijske
težave Nextiona. Alarm se praviloma izpiše ob nastanku, ne stalno.

BLE je namenjen samo diagnostiki. V tej preizkusni različici povezava ni
avtenticirana ali šifrirana; ukazi ne upravljajo stroja. Sporočila pred
povezavo se ne shranijo, ob polnem medpomnilniku pa se lahko izgubijo.
Pred uporabo med delovanjem je treba izmeriti vpliv izpisov in povezave na
odzivnost in varnostne funkcije. Serial lahko pri izpisu blokira.

## Navodila za uporabo

1. Odprite projekt v VS Code s PlatformIO
2. Priključite ESP32-S3 na računalnik
3. Pritisnite `PlatformIO: Upload` za nalaganje kode
4. Odprite `PlatformIO: Serial Monitor` za ogled izpisa

## Avtor

[Vaše ime]

## Licenca

[Tip licence]
