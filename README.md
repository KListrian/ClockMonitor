# Clock32u4

Firmware för **Pololu A-Star 32U4** som genererar en programmerbar klocksignal och resetpulser. En ANSI-baserad konsol via USB-seriell anslutning visar aktuell frekvens, timerstatus och väntande pulser.

## Funktioner

- Klocksignal på pin 9 (`OC1A`)
- Resetutgång på pin 8
- Frekvens från 1 Hz till 8 MHz
- Enstaka pulser, pulståg och resetcykler
- Seriell monitor för målutrustning via pinnar 0 (RX) och 1 (TX)

## Bygga och ladda upp

Projektet använder [PlatformIO](https://platformio.org/) och Arduino-ramverket.

```text
pio run                 # Bygg firmware
pio run -t upload       # Ladda upp till anslutet kort
pio device monitor     # Öppna USB-konsolen
```

USB-konsolen använder **115200 baud**. Välj rätt port med `pio device list` om kortet inte hittas automatiskt.

## Seriella kommandon

Skicka ett kommando följt av Enter:

| Kommando | Beskrivning | Exempel |
| --- | --- | --- |
| `G` | Starta klockan | `G` |
| `S` | Stoppa klockan | `S` |
| `F<n>` | Ställ frekvens i Hz | `F1000`, `2.5k`, `1m` |
| `B<n>` | Skicka ett pulståg | `B10` |
| `R<n>` | Håll reset låg i n cykler | `R4` |
| Enter | Skicka en puls när klockan står still |  |
| `M` | Öppna seriell monitor | `M` |
| `M C` | Öppna seriell monitor och konvertera `a-z` till `A-Z` mot målutrustningen | `M C` |
| `LF` | Växla firmware-motsvarighet till PuTTY “Implicit LF in every CR” | `LF` |
| `H` | Visa hjälp | `H` |

I seriellt monitorläge används **200000 baud** mot målutrustningen. `Ctrl+Z` återgår till klockkonsolen och `Ctrl+R` skickar en resetsekvens på 10 cykler.

## Så fungerar SerialBridge

`SerialBridge.cpp` kopplar USB-serieporten (`Serial`) till målutrustningens serieport
på pinnar 0 (RX) och 1 (TX), som använder `Serial1` med **200000 baud**. När
seriell monitor startas rensas USB-konsolen, en rubrik visas och en intern
ringbuffer på 63 tecken börjar ta emot data från USB.

I varje varv av huvudloopen händer följande:

1. Tecken från USB läggs i ringbufferten och skickas därefter vidare till
   målutrustningen, ett tecken i taget.
2. Tecken som kommer från målutrustningen skrivs direkt till USB-konsolen.
3. Innan nästa tecken skickas väntar bryggan tills `Serial1` är ledig och tills
   målutrustningen varit tyst i minst 200 mikrosekunder. Det ger målutrustningen
   möjlighet att använda den halvt duplexa förbindelsen.

Bryggan filtrerar bort det första ekot av varje skickat tecken. Om ett Enter
ekas som CR följt av CR tas även det extra CR-tecknet bort, så att konsolen inte
visar dubbla radbrytningar. Om ringbufferten är full ignoreras nya USB-tecken
tills det finns plats igen.

`Ctrl+Z` lämnar monitorläget och återgår till klockkonsolen. `Ctrl+R` skickar
omedelbart en resetsekvens på 10 cykler till 6502-målutrustningen.

Om monitorläget startas med `M C` konverteras alla små bokstäver från USB till
versaler innan de skickas till målutrustningen. Data från målutrustningen till
USB påverkas inte.

Kommandot `LF` växlar firmware-motsvarigheten till PuTTY-inställningen
“Implicit LF in every CR”. När läget är aktivt skickas ett extra LF (`\n`) efter
varje CR (`\r`) från målutrustningen till PuTTY. Om målutrustningen redan
skickar CR+LF filtreras det befintliga LF-tecknet bort för att undvika dubbla
radbrytningar. Aktuellt läge visas när serial monitor startas.

PuTTYs egen checkbox ändras inte av kommandot; inställningen är lokal i PuTTY.

## Källkod

Huvudkoden finns i `src/`. `ClockLogic.*` hanterar timer och reset, `Commands.*` tolkar kommandon, `ConsoleUi.*` ritar konsolen och `SerialBridge.*` implementerar seriell monitorering.

Automatiska tester är inte implementerade ännu. Kör `pio run` efter ändringar och verifiera signaler samt seriella kommandon på fysisk hårdvara.
