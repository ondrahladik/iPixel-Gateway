# BLE protokol iPixel Color

Jde o interoperabilní implementaci založenou na veřejných pozorováních. Oficiální web popisuje funkce aplikace. Podrobnosti na drátu pocházejí z kódu a záznamů odkazovaných v [přehledu zdrojů](SOURCES.md). Brána podporuje zařízení s identifikačním kódem `84` v hexadecimálním zápisu.

## GATT a identifikace

| Prvek | UUID ve 16bitovém tvaru | Použití |
| --- | --- | --- |
| Služba | `00FA` | iPixel |
| Charakteristika | `FA02` | zápis, přednostně ATT Write Request |
| Charakteristika | `FA03` | notifikace, zapnutí přes CCCD |
| Příklady názvů | `LED_BLE_…` | filtr skenu společně s inzerovanou službou |

UUID se rozšiřují standardní Bluetooth bází `00000000-0000-1000-8000-00805f9b34fb`. Různé periferie mohou mít jiné GATT handly. Do NVS se ukládá MAC a její NimBLE typ.

Příkazy začínají dvěma bajty celkové délky v little endian, následovanými dvěma bajty ID. Tabulka je ve skutečném pořadí bajtů při zápisu.

| Účel | Paket nebo začátek | Odpověď |
| --- | --- | --- |
| Identifikace a čas displeje | `08 00 01 80 HH MM SS 00` | `01 80`, typ na offsetu 4, obvykle 11–12 B |
| Zjištění verzí | `04 00 05 80` | `05 80`, MCU a BLE verze v prvních čtyřech bajtech po hlavičce |
| Napájení | `05 00 07 01 00/01` | 5 B, stav 1 |
| Jas | `05 00 04 80 nn` | 5 B, stav 1, `nn` od 0 do 100 |
| Live RGB nebo PNG | `LL LL 02 00 …` | 5 B, stav 3 na konci, stav 0 při odmítnutí |
| Fun/DIY | `05 00 04 01 00/01` | 5 B, dle pypixelcolor |
| Jeden pixel | `0A 00 05 01 00 R G B X Y` | bez aplikačního ACK |
| Nativní hodiny | `0B 00 06 01 …` | 5 B, stav 1 |

`01 80` se posílá po aktivaci notifikací. V příkladu `0B 00 01 80 84 03 30 00 00 01 00` znamená `84` typ 96 × 16. Jiné typy například `80` (64 × 64), `81` (32 × 32) a `83` (64 × 16) mají odlišné rozměry. Offset 10 se eviduje jako surový příznak hesla. Význam všech jeho hodnot není doložen pro každou verzi. Diagnostika uchovává typ, verzi a MTU. U nesprávného typu se spojení ukončí a další pokus vyžaduje nový výběr nebo inicializaci.

## RGB snímek 96 × 16

| Offset | Délka | Hodnota |
| ---: | ---: | --- |
| 0 | 2 | délka zprávy 4623, tedy `0F 12` |
| 2 | 2 | `02 00` |
| 4 | 1 | `00`, jeden aplikační blok |
| 5 | 4 | délka pixelů 4608, little endian |
| 9 | 4 | CRC-32/ISO-HDLC jen z pixelových dat, little endian |
| 13 | 1 | `00` pro raw |
| 14 | 1 | `00`, živý slot podle `get_slot()` v kódu ESPHome |
| 15 | 4608 | RGB888, řádky odshora, v každém řádku sloupce odleva |

Souřadnice `(x,y)` mají offset `3*(y*96+x)` v datech. CRC odpovídá `zlib.crc32`. Testovací hodnota pro 4608 nulových bajtů je `0x950C287D`. CRC je kontrola integrity přenosu.

Aplikační blok je oddělený od ATT fragmentace. Brána nabízí MTU 503. Pokud panel tuto hodnotu přijme, zpráva se rozdělí na 10 zápisů po nejvýše 500 B. Při MTU 247 je zápisů 19 po nejvýše 244 B. Žádné další iPixel hlavičky se do fragmentů nevkládají. Klient používá vyjednané MTU minus 3, maximálně 512 B. Pokud GATT nabízí pouze Write Without Response, mezi zápisy ponechá krátkou pauzu. ESPHome používá bloky do 500 B, pypixelcolor rozlišuje ATT zápisy a aplikační okna do zhruba 12 KiB. Tato verze má právě jeden aplikační blok, proto nemusí interpretovat pokračovací příznak `02` ani stav 1 u mezilehlých obrazových oken.

Na lince je jeden nepotvrzený příkaz. Pro info se porovnává opcode a minimální délka. Pro krátká ACK se kontroluje délka, stav a opcode, pokud jej periférie uvádí. Nulové echo tolerujeme kvůli jednoduché stavové interpretaci v pypixelcolor. Jeho skutečné používání na konkrétní šarži je vhodné ověřit v diagnostice. Po stavu 0 následuje nejvýše jeden opakovaný přenos. Po vypršení času nebo chybě zápisu se obnoví BLE relace, aby opožděné ACK nebo nedokončené fragmenty nepatřily k následující zprávě. Čekání na aplikační ACK je 900 ms po zápisech. SDK může při vadném GATT čekat na vlastní událost déle, mimo HTTP a vykreslovací úlohu.

## Převzetí obrazu

Po spojení následuje discovery, aktivace `FA03`, identifikace a diagnostické čtení verze. Je-li panel zapnutý v konfiguraci brány, následuje napájení, černý RGB snímek do live slotu, jas a aktuální snímek. Live slot podle zdrojů přebírá výstup a ukončuje cyklus programů. Obsah se znovu odešle po obnově spojení a po běžném zapnutí. Při ručním vypnutí se použije pouze příkaz napájení a výstup zůstává vypnutý. Záruka proti návratu originálního programu závisí na chování konkrétního panelu. Statický obraz se znovu odesílá po změně obsahu nebo obnově relace.

ESPHome v dokumentaci obrazu uvádí také `65` hex jako první slot po 100 programových slotech. Samotná implementace ESPHome používá pro živý RGB snímek slot 0. Tato volba přímo ovlivňuje práci s pamětí displeje. Fun Mode je určen pro kreslení jednotlivých bodů a má vlastní opcode. V dokumentaci ESPHome je Fun Mode chybně zaměněn s napájením. Implementace ESPHome, pypixelcolor a starší CLI se na správném příkazu napájení `07 01` shodují. Brána ho používá a výchozí takeover staví na živém RGB slotu.

ESPHome hlásí u 96 × 16 po načtení raw snímku vadné první dva pixely. Zdroj neurčuje, které FW verze jsou dotčeny ani příčinu. Diagnostický vzor dává na první tři body červenou, zelenou a modrou. Volitelná oprava následně zapisuje body (0,0) a (1,0) přes známý `05 01`. Účinnost tohoto následného zápisu na konkrétní verzi zůstává k ověření. Je vypnutý ve výchozí konfiguraci a celoplošný obraz nikdy nezapisujeme po pixelech.

## Nativní text, obrázky a uložené programy

Volitelný nativní posun používá textový příkaz `00 01`, animaci 1 a slot 0. Z vlastního fontu vytváří pevné bitmapy 8 × 16 nebo 16 × 16. CRC pokrývá celý textový payload. Příkaz se odešle při změně textu nebo po obnově spojení. Brána čeká na stav 3. Při odmítnutí přejde na RGB. Po chybě potvrzení obnoví spojení a použije RGB do změny konfigurace či ruční inicializace. Při jednorázovém posunu textu a notifikace brána přidává až 256 prázdných bitmapových znaků. Paket sestavuje a odesílá po blocích, takže nepotřebuje souvislou alokaci celého paketu v RAM. Mezery zadané přímo do textu se zachovávají jako prázdné bitmapy. Paket se vejde do 12 KiB a nejvýše 500 znaků. Po vyčerpání mezery se může animace opakovat. Animaci a rychlost řídí panel na stupnici 1–100. Některé panely ignorují barvu pozadí nativního textu, proto se při nativním posunu používá černá. Případný zápis do paměti slotu 0 zůstává k ověření na panelu.

- Nativní text `00 01` má za délkou a CRC metadata pro slot, počet znaků, animaci, barvy a zarovnání. Každý znak může nést rozměrový příznak, RGB a masku bitů včetně režimů 8×16 a 16×16. Diskuse #57 doplňuje proměnnou šířku, JPEG a pokračovací okna. Tyto varianty mají rozdílnou podporu. Gateway renderuje vlastní české bitmapy lokálně a odesílá hotové RGB.
- PNG sdílí opcode `02 00` a obrazovou hlavičku s raw daty. Nativní animace GIF používá `03 00` a obvykle typ dat 2 na offsetu 13. Brána pro hodiny ani text nepoužívá komprimované formáty.
- `08 80` nastavuje seznam programových slotů, `07 80` podle pypixelcolor vybere uložený slot. Číslování a počet slotů závisí na modelu. `02 01` odstraňuje vybrané sloty a `03 80` je v ESPHome doložený jako hromadné smazání uložených dat. Některé starší zdroje ho popisují pouze jako návrat do výchozího režimu. Gateway proto žádný z mazacích příkazů nevystavuje.
- Starší projekty se liší v délce informační odpovědi, zacházení s příznakem hesla, hranicích slotů a výběru fontového formátu. Brána po připojení neupravuje orientaci ani heslo displeje. Varianta, která neodpovídá, zůstane diagnostikovatelná ze záznamů a neaktivuje trvalé úložiště.

[Analýza příkazů ESPHome](https://github.com/DonKracho/ESPHome-component-iPixel-ble/blob/1c29784/docs/IPIXEL_COMMANDS_DEMYSTIFIED.md) · [Implementace živého slotu](https://github.com/DonKracho/ESPHome-component-iPixel-ble/blob/1c29784/components/ipixel_ble/ipixel_ble.cpp) · [pypixelcolor](https://github.com/lucagoc/pypixelcolor/tree/6c4d4c8) · [Diskuse #57](https://github.com/lucagoc/pypixelcolor/discussions/57)
