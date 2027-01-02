#ifndef CONFIG_H
#define CONFIG_H

// Izpisi na PC Serial: 1 = vklop, 0 = izklop (po spremembi ponovno prevedi program)
#define PRINT_DEBUG_NEX      0  // Ukazi, poslani na Nextion
#define PRINT_DEBUG_INPUTS   0  // [INPUTS DEBUG] in spremenjeni vhodi
#define PRINT_DEBUG_EVENTS   0  // [NEXTION] Unified event
#define PRINT_DEBUG_ALARM    0  // Dodatni izpis ob klicu emergencyStop()
#define PRINT_DEBUG_BBRUS    0  // [bBrus] in motor kamna
#define PRINT_DEBUG_BPNEV    0  // [bPnev] in stanje cilindra
#define PRINT_DEBUG_SPINDLE  1  // Premiki vretena
#define PRINT_DEBUG_STATUS   0  // Periodični izpis stanja
#define PRINT_DEBUG_SPINDLE_PROCESS 0  // PROCESS izpis vretena po fazah in intervalu

// ===== SPI PINS za SN65HVS882 =====
#define SPI_MISO    36  // GPIO36 - MISO (data out from SN65HVS882)
#define SPI_CLK     37  // GPIO37 - Clock
#define SPI_LD      38  // GPIO38 - Load (Latch/CS)
#define TEMP_ALARM  35  // GPIO35 - TOK (temperature alarm from SN65HVS882)

// ===== SPI NASTAVITVE =====
#define SPI_FREQUENCY   1000000  // 1 MHz
#define SPI_MODE        SPI_MODE0

// ===== MAPPING VHODOV =====
// Prvi SN65HVS882 (IN0-IN7)
#define IN_S43_SAFETY       0   // S43 - Varnostno končno stikalo vretena v spodnjem položaju (0°)
#define IN_S42_GOR          1   // S42 - Tipka vreteno gor
#define IN_S41_DOL          2   // S41 - Tipka vreteno dol
// IN3 je prost; S45 je priključen neposredno na GPIO42.
#define IN_RESET            4   // Reset tipka
#define IN_S1_ROCNO         5   // S1 - Ročno
#define IN_S1_AVTOMATSKO    6   // S1 - Avtomatsko
#define IN_START_CIKLA      7   // Tipka za zagon avtomatskega cikla

// S45 preko optosklopnika in zunanjega pull-up upora na 3,3 V
#define S45_COUNTER_PIN     42

// Drugi SN65HVS882 (IN8-IN15) - S2 preklopnik za cikle
#define IN_KNIFE_OUT        8   // Senzor končnega položaja noža VEN (OUT)
#define IN_KNIFE_IN         9   // Senzor končnega položaja noža NOTER (IN)
#define IN_S2_NEPREKINJEN   10  // S2 - Neprekinjeni cikli
#define IN_S2_4_CIKLE       11  // S2 - 4 cikle
#define IN_S2_3_CIKLI       12  // S2 - 3 cikli
#define IN_S2_2_CIKLA       13  // S2 - 2 cikla
#define IN_S2_1_CIKEL       14  // S2 - 1 cikel
#define IN_USER             15  // User vhod - Varnostno končno stikalo vretena v zgornjem položaju (30°)

// ===== ENUMERACIJE =====
enum S1Mode {
    MODE_OFF = 0,
    MODE_MANUAL = 1,
    MODE_AUTO = 2
};

enum S2Cycles {
    CYCLES_NONE = 0,
    CYCLES_1 = 1,
    CYCLES_2 = 2,
    CYCLES_3 = 3,
    CYCLES_4 = 4,
    CYCLES_5 = 5,
    CYCLES_6 = 6,
    CYCLES_7 = 7,
    CYCLES_CONTINUOUS = 99
};

// ===== DEBOUNCE NASTAVITVE =====
#define DEBOUNCE_DELAY_MS   50  // Anti-bounce za tipke

// ===== I2C PINS za AS5600 Magnetic Encoder =====
#define I2C_SDA         8       // GPIO8 - SDA
#define I2C_SCL         9       // GPIO9 - SCL
#define I2C_FREQUENCY   400000  // 400 kHz (fast mode)
#define AS5600_DIR      15      // GPIO15 - DIR pin (GND=CW, VDD=CCW)

// ===== AS5600 NASTAVITVE =====
#define AS5600_ADDRESS      0x36    // I2C adresa AS5600
// TILT FUNKCIONALNOST NI VEČ V UPORABI - minAngle se nastavi poljubno
// #define USE_AS5600_FOR_TILT true    // true = uporabi AS5600, false = uporabi S44 stikalo
// #define TILT_ANGLE_THRESHOLD 10.0   // Kot pri katerem se aktivira "tilt" signal (stopinje)
// #define ANGLE_HYSTERESIS     0.5    // Histereza za preprečitev tresenja (stopinje)

// ===== UART PINS za Nextion Display =====
#define NEXTION_TX      17      // GPIO17 - TX (ESP32 -> Nextion RX)
#define NEXTION_RX      18      // GPIO18 - RX (ESP32 <- Nextion TX)
#define NEXTION_BAUD    9600  // Baudrate za Nextion
#define NEXTION_UPDATE_INTERVAL 200  // Interval posodabljanja zaslona (ms)
#define DISPLAY_IDLE_TIMEOUT_MS 30000UL  // Izklop osvetlitve po 30 sekundah mirovanja

// ===== GPIO IZHODI =====
// Releji (preko 2N7002 tranzistorjev)
#define OUT_MOTOR_KAMEN     10  // GPIO10 - Kontaktor trifaznega motorja brusnega kamna
#define OUT_VENTIL_NOZ_IN   21  // GPIO21 - Pnevmatski ventil 3/5 - premik noža NOTER
#define OUT_VENTIL_NOZ_OUT  47  // GPIO47 - Pnevmatski ventil 3/5 - premik noža VEN

// Motor vretena - MD13S (Cytron) krmilnik
#define OUT_SPINDLE_DIR     11  // GPIO11 - Smer motorja vretena
#define OUT_SPINDLE_PWM     12  // GPIO12 - PWM za hitrost motorja vretena
#define OUT_SPEED_CONTROL   2   // GPIO2 - SpeedControl izhod (PWM 8-16 Hz, 50% duty)

// ===== PWM NASTAVITVE =====
#define PWM_FREQUENCY       20000   // 20 kHz za gladko delovanje motorja
#define PWM_RESOLUTION      8       // 8-bit (0-255)
#define PWM_CHANNEL_SPINDLE 0       // LEDC kanal za vreteno
#define SPINDLE_PWM_RAMP_MS 300UL  // Cas spremembe PWM od 0 do 255 v milisekundah (mS)

// ===== MOTOR NASTAVITVE =====
#define SPINDLE_SPEED_MIN   0       // Minimalna hitrost (0-255)
#define SPINDLE_SPEED_MAX   255     // Maksimalna hitrost (0-255)
#define SPINDLE_SPEED_SLOW  100     // Počasna hitrost
#define SPINDLE_SPEED_MEDIUM 180    // Srednja hitrost
#define SPINDLE_SPEED_FAST  255     // Hitra hitrost

// SpeedControl signal (GPIO2)
#define SPEED_CONTROL_SPEED_MIN_INPUT 125  // 50% hitrosti vretena
#define SPEED_CONTROL_FREQ_MIN      8       // Hz pri spindleSpeed = 125
#define SPEED_CONTROL_FREQ_MAX      16      // Hz pri spindleSpeed = 255

// Smeri motorja vretena
enum SpindleDirection {
    SPINDLE_DOWN = 0,   // Vreteno se spušča
    SPINDLE_UP = 1      // Vreteno se dviga
};

// ===== AVTOMATSKI CIKEL - STANJA =====
enum CycleState {
    CYCLE_IDLE = 0,         // Neaktivno
    CYCLE_CHECK_KNIFE,      // Preveri ali je nož montiran
    CYCLE_MOVE_TO_START,    // Pomik v začetni kot
    CYCLE_STARTING,         // Začetek cikla - vklop izhodov
    CYCLE_DOWN,             // Vreteno se spušča do stop kota
    CYCLE_UP,               // Vreteno se dviga nazaj do start kota
    CYCLE_COMPLETE,         // Cikel končan
    CYCLE_ERROR             // Napaka
};

// ===== AVTOMATSKI CIKEL - PARAMETRI =====
#define AUTO_SPINDLE_SPEED      180     // Hitrost vretena v avtomatskem načinu (DEPRECATED - use speedZacetni/Sredina/Koncni)
#define STARTUP_DELAY_MS        2000    // Zakasnitev za vklop motorja kamna (2 sekunde)
#define KNIFE_MOUNT_TOLERANCE   1.0     // Toleranca za preverjanje montaže noža (stopinje)
#define MOVE_TO_START_TOLERANCE 0.2     // Toleranca za doseg začetnega kota (stopinje)
#define SPINDLE_PULSE_TIMEOUT_MS 1000   // Brez impulza S45 toliko časa = motor vretena stoji
#define SPINDLE_BACKLASH_ANGLE  1.5     // Zračnost mehanike ob obratu smeri (stopinje)
#define SPINDLE_MOVE_TIMEOUT    40000   // Varnostni timeout za gibanje vretena (40 sekund)
#define PROCESS_LOG_INTERVAL_MS 1000    // Interval PROCESS izpisa vretena med gibanjem

// ===== POWER MONITORING =====
#define POWER_SENSE_PIN         1       // GPIO1 (ADC1_0) - Meritev napajalne napetosti iz usmernika
#define POWER_VOLTAGE_THRESHOLD 1.5     // Minimalna napetost za detekcijo napajanja (V) - 2.5V nominal, threshold 1.5V
#define ADC_REFERENCE_VOLTAGE   3.3     // Referenčna napetost ADC (V)
#define ADC_MAX_VALUE           4095    // Maksimalna vrednost 12-bit ADC
#define POWER_CHECK_INTERVAL    500     // Interval preverjanja napajanja (ms)

#endif // CONFIG_H
