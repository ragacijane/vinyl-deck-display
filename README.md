# Hi-Fi pojačalo + gramofon · LVGL prototip (1024 × 600)

Pravi LVGL program (C, LVGL v9.2.2) koji se na Mac-u pokreće kroz SDL simulator,
u prozoru 1024 × 600. Ekran je vodoravni touchscreen od 5 inča. Sve kontrole rade mišem.

![Glavni ekran](docs/screenshots/01_vinyl.png)

## Pokretanje na macOS-u

Potrebno je jednom instalirati alate:

```bash
xcode-select --install          # kompajler (clang) i git; preskoči ako već postoje
brew install cmake sdl2         # Homebrew: https://brew.sh
```

Build i pokretanje:

```bash
cd hifi-amp-lvgl
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/hifi_sim
```

- Pri prvom `cmake` LVGL v9.2.2 se preuzima sa GitHub-a (potreban je internet samo tada).
  Za offline build: `git clone -b v9.2.2 --depth 1 https://github.com/lvgl/lvgl.git`, pa
  `cmake -S . -B build -DLVGL_DIR=/putanja/do/lvgl`.
- Ako CMake ne nađe SDL2: `cmake -S . -B build -DCMAKE_PREFIX_PATH=$(brew --prefix)`.
- `./build/hifi_sim --zoom 2` otvara dvostruko veći prozor.
- `./build/hifi_sim --screenshot docs/screenshots` pravi snimke svih ekrana (PPM) i izlazi.

Program ne koristi internet i ne učitava fajlove u radu: fontovi i slike su ugrađeni u program.

### Visual Studio Code

1. Instaliraj [VS Code](https://code.visualstudio.com) i alate iz koraka iznad (`xcode-select --install`, `brew install cmake sdl2`).
2. U VS Code-u: **File → Open Folder…** i izaberi folder projekta. Kada se pojavi ponuda
   „Install recommended extensions”, prihvati je. Instaliraće C/C++, CMake Tools i CodeLLDB.
3. **⌘⇧B** (Terminal → Run Build Task) builda projekat u `build/` (Debug).
4. **F5** builda i pokreće simulator u debageru (breakpoint-i rade u `src/`).
   Bez debagera: **⌘⇧P → Tasks: Run Task → Run simulator**.
5. Ako CMake Tools pita za „kit”, izaberi **Clang** (Apple clang iz Xcode alata).

Konfiguracija je u `.vscode/` (tasks, launch, preporučene ekstenzije).

### Kontrole u simulatoru

| Radnja | Miš / dodir | Tastatura / točkić (glumi fizičko dugme uređaja) |
|---|---|---|
| Jačina | povlačenje luka, dugmad − / + (drži za brže) | ↑ ↓ ← →, + −, točkić miša |
| Mute | dugme „Mute” | M |
| Izvor | klik na „PHONO Gramofon” gore levo | |
| Podešavanje tona | zupčanik gore desno ili sažetak „BAS · VISOKI · BALANS” | |

Svaka promena ispisuje u terminalu šta bi išlo ka elektronici, npr. `[HAL-SIM] volume -> 42`.

## Šta je na ekranima

- **Glavni ekran:** omot sa vinilom koji izviruje, naziv albuma i izvođač, analogna skala
  jačine (0–100) sa velikim brojem, − / +, Mute, izabrani izvor i sažetak tona.
  Pozadina ima topli sjaj u boji ploče. Prikazana je jedna demo ploča, jer gramofon ne šalje podatke.
- **Izvor:** „Phono · Gramofon” je stvarni ulaz. „Bluetooth” je odvojen pod
  „SAMO ZA DEMONSTRACIJU” i svuda nosi oznaku DEMO.
- **Teme** (zupčanik → „Tema"): Vinyl i Lampaš (jačina na tri Nixie cevi).
  Na ploči se izbor pamti, a promena teme kratko restartuje ploču (jačina i ostalo ostaju isti).
  Nova tema je jedan `src/ui/ui_face_*.c` i red u tabeli u `ui.c`.
  Grana `sest-tema` čuva verziju sa šest tema i ručnim izborom ploče.
- **Podešavanje tona:** bas, visoki tonovi (±10 dB) i balans (L 10 … D 10), dugme „Ravno”
  i kriva frekvencijskog odziva koja se menja dok pomeraš klizač.

Nema trake napretka pesme ni dugmadi za preskakanje, jer gramofon ne daje takve podatke.

## Na ploči (Waveshare ESP32-S3-Touch-LCD-5B)

Isti UI se builda za ploču iz foldera `esp32/` (PlatformIO, Arduino-ESP32 3.2.0, LVGL 9.2.2).
Pojačalo je i tamo **simulirano**, a promene se ispisuju na USB serijski port.

```bash
cd esp32
pio run                                  # build
pio run -t upload --upload-port COM9     # upis na ploču (menja postojeći program)
pio device monitor                       # ispis
```

Preko serijskog porta može i bez dodira: `0`-`1` bira temu, `b` meri brzinu crtanja, `p` podešavanja.

Zaštita (`esp32/src/guard.cpp`):

- **Temperatura čipa** se meri svakih 5 s. Od 80 °C crta se ređe, od 90 °C ekran se gasi i ploča
  spava 2 minuta. To je temperatura *unutar* čipa; modul N16R8 je predviđen za okolinu do 65 °C,
  pa u kućištu pojačala treba proveriti provetravanje.
- **Watchdog:** ako se crtanje zaglavi, ploča se sama restartuje. Posle tri uzastopna pada čeka 30 s.
- **Upis u flash** dok ekran radi bezbedan je samo iz zadatka na jezgru 1 (slika može da trepne).
- **Dva mesta za program** po 6 MB, za buduće ažuriranje preko WiFi-ja.

`[STAT]` na serijskom portu ispisuje temperaturu, slobodnu memoriju i opterećenje ekrana.

ESP32-S3 ima WiFi i samo Bluetooth **LE**. Muzika sa telefona (A2DP) traži klasični Bluetooth,
dakle poseban prijemnik ili običan ESP32.

Obična verzija 5 (800×480) nije podržana, samo **5B** (1024×600).

## Struktura

```
src/
  main.c              SDL prozor, miš, simulirane fizičke kontrole, --screenshot
  hal/amp_hal.h       JEDINI interfejs ka elektronici (jačina, mute, izvor, ton)
  hal/amp_hal_sim.c   simulacija: stanje u memoriji + ispis u terminal
  app/records.[ch]    podaci o prikazanoj demo ploči
  ui/                 LVGL ekrani (ne znaju ništa o hardveru, samo amp_hal.h)
assets/fonts, images  ugrađeni fontovi i slike (C nizovi)
config/lv_conf.h      LVGL konfiguracija (RGB565, kao tipični ESP32 paneli)
tools/                skripte koje su generisale fontove i slike
```

UI poziva `amp_hal_set_volume()` i ostale funkcije, a zatim prikazuje vrednost koju je „hardver” prihvatio.
Promene koje dolaze sa samog uređaja (enkoder, IR daljinski) stižu nazad kroz
`amp_hal_set_listener()` callback. Tastatura u simulatoru koristi baš taj put.
Za stvarni uređaj se piše `amp_hal_esp32.c` sa istim funkcijama, a `ui/` ostaje nepromenjen.

## Šta je simulirano

| Funkcija | Stanje u prototipu |
|---|---|
| Jačina, mute | vrednost u memoriji (`amp_hal_sim.c`); ne kontroliše se nikakav čip |
| Bas / visoki / balans | vrednost u memoriji; kriva na ekranu je *približan* prikaz (prelomi ~150 Hz i ~4 kHz su pretpostavka) |
| Izbor izvora | Phono je jedini planirani ulaz; **Bluetooth je samo demonstracija** promene izvora |
| Podaci o ploči i omoti | jedan izmišljen album i originalan omot generisan skriptom |
| Fizičke kontrole | tastatura i točkić miša glume enkoder i taster |
| Čuvanje podešavanja | ne postoji; posle restarta sve se vraća na početne vrednosti |

## Šta treba definisati kada izabereš hardver

1. **Ekran i ESP32:** tačan model 5" panela (RGB paralelni, SPI ili MIPI), touch kontroler
   (GT911, FT5x06…), ESP32-S3 sa PSRAM-om (preporuka za 1024×600, zbog dve slike u memoriji).
2. **Kontrola jačine:** digitalni potenciometar / volume čip (npr. PGA2311, MUSES72320) ili motorizovani potenciometar.
   Od toga zavise korak u dB, opseg i da li se prikazuje 0–100 ili dB.
3. **Ton i balans:** čip za ton (npr. TDA7439 ili TDA7318, preko I²C), DSP ili analogno kolo. To određuje korake (1 ili 2 dB), opseg i prelomne frekvencije.
   Ako ton ostane analogan i nije pod kontrolom mikrokontrolera, taj ekran postaje samo prikaz ili otpada.
4. **Mute:** relej ili mute pin na pojačalu, sa odloženim uključivanjem da ne pucketa.
   Takođe treba odlučiti da li pomeranje jačine automatski ukida mute (sada ne ukida).
5. **Fizičke kontrole:** da li postoji enkoder, taster ili IR daljinski. Oni idu kroz `amp_hal` callback.
6. **Phono pretpojačalo:** MM ili MC, da li je ugrađeno i da li ima opcije koje UI treba da prikaže.
7. **Katalog ploča:** gde se čuvaju ploče i omoti (flash, SD kartica, unos preko telefona, NFC nalepnica na omotu)
   i kako se dodaju nove. Omot 375×375 u RGB565 zauzima oko 275 KB.
8. **Čuvanje stanja:** NVS/flash za jačinu i ton (i pravilo da se pri paljenju ne kreće glasno).
9. **Drugi izvori:** Bluetooth je sada samo demonstracija. Ako ga želiš u stvarnosti, potreban je
   modul (ESP32 klasični BT ili poseban prijemnik) i nov red u `amp_source_t`.

## Licence resursa

- Fontovi **Inter** i **Playfair Display**: SIL Open Font License 1.1 (`tools/fonts_src/OFL-Inter-and-Playfair.txt`).
- Montserrat i ikonice: ugrađeni u LVGL (MIT / OFL).
- Omoti, vinil i sjaj: originalni, generisani sa `tools/gen_assets.py`. Izvođači i albumi su izmišljeni.
- LVGL: MIT licenca.

Regenerisanje resursa (nije potrebno za build):
`pip install pillow numpy fonttools && python3 tools/gen_assets.py`,
`npm i -g lv_font_conv && bash tools/gen_fonts.sh`.
