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
| `H` | Visa hjälp | `H` |

I seriellt monitorläge används **200000 baud** mot målutrustningen. `Ctrl+Z` återgår till klockkonsolen och `Ctrl+R` skickar en resetsekvens på 10 cykler.

## Källkod

Huvudkoden finns i `src/`. `ClockLogic.*` hanterar timer och reset, `Commands.*` tolkar kommandon, `ConsoleUi.*` ritar konsolen och `SerialBridge.*` implementerar seriell monitorering.

Automatiska tester är inte implementerade ännu. Kör `pio run` efter ändringar och verifiera signaler samt seriella kommandon på fysisk hårdvara.
