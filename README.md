# iPixel Gateway

Firmware pro ESP32, který z lokálního webu ovládá displej iPixel Color 96 × 16 přes BLE. Brána vykresluje hodiny a český text do RGB framebufferu, spravuje sekvenci obrazovek a odděleně sleduje požadovaný a potvrzený snímek.

## Sestavení a nahrání

Použijte PlatformIO Core 6.1.19. Projekt připíná platformu pioarduino 55.03.37, Arduino ESP32 Core 3.3.7, NimBLE-Arduino 2.3.7 a ArduinoJson 7.4.2. První sestavení stáhne nástroje a knihovny. Deska potřebuje nejméně 4 MiB flash pro dva OTA oddíly o velikosti 1 984 KiB. Webové soubory jsou součástí aplikačního obrazu.

```sh
python -m pip install platformio==6.1.19
pio run -e esp32
pio run -e esp32 -t upload
pio device monitor -b 115200
```

| PlatformIO prostředí | Deska |
| --- | --- |
| `esp32` | ESP32 Dev Module (`esp32dev`) |
| `esp32c3` | ESP32-C3-DevKitM-1 |
| `esp32c6` | ESP32-C6-DevKitC-1 |
| `esp32s3` | ESP32-S3-DevKitC-1 |

Pokud PlatformIO najde více portů, přidejte k nahrání `--upload-port COMx` a monitor otevřete s `--port COMx`. Na Windows může první instalace SDK vyžadovat podporu dlouhých cest nebo krátkou cestu k `PLATFORMIO_CORE_DIR`. Při změně tabulky oddílů proveďte nahrání přes USB.

### Arduino IDE

V Arduino IDE nainstalujte balík **esp32 by Espressif Systems** 3.3.7 a ve správci knihoven **NimBLE-Arduino** 2.3.7 a **ArduinoJson** 7.4.2. Otevřete `firmware/firmware.ino` a zvolte odpovídající vývojovou desku. Soubor `firmware/partitions.csv` musí zůstat ve složce sketch. V nabídce **Tools → Partition Scheme** zvolte **Custom**, aby se použily projektové OTA oddíly a odpovídající limit aplikace. Nastavte skutečnou velikost flash (alespoň 4 MB) a pro sériový monitor na deskách s nativním USB použijte příslušnou volbu USB CDC. Ověřená cesta sestavení je PlatformIO.

## První spuštění

1. Připojte ESP32 přes USB. V sériovém monitoru na 115200 baud odešlete `key` s ukončením řádku. Odpovědí na tento příkaz je náhodný 32znakový klíč. Uložte jej soukromě.
2. Připojte telefon nebo počítač k WPA2 síti **iPixel-Gateway** s tímto klíčem. Otevřete portál nebo zadejte [http://192.168.4.1/setup](http://192.168.4.1/setup). Klíč zadejte také do webového přihlášení.
3. Zadejte SSID a heslo 2,4GHz sítě. Brána uloží údaje po úspěšném připojení. Otevřete [http://ipixel-gateway.local/](http://ipixel-gateway.local/) nebo IP z DHCP seznamu routeru. Přihlaste se stejným klíčem.
4. Odpojte mobilní aplikaci od displeje. Na kartě **Displej** vyhledejte zařízení a vyberte správnou MAC adresu. Brána ukládá adresu i její typ a automaticky obnovuje spojení.
5. Sledujte stav **Připraven** a oba náhledy. Při prvním startu se před NTP vykreslí `--:--:--`. Výchozí pásmo je `CET-1CEST,M3.5.0/2,M10.5.0/3`.

Při výpadku Wi-Fi pokračují hodiny a BLE. Po přibližně dvou minutách bez Wi-Fi se zpřístupní AP pro změnu nastavení. Po obnovení sítě AP zanikne. Při výpadku internetu po první synchronizaci běží čas ze systémových hodin ESP32. Pro zcela oddělenou síť lze zadat lokální NTP server.

## Provoz

Obrazovka **wxmet.cz** zobrazuje teplotu, vlhkost a tlak ve třech sloupcích. V editoru vyberte stanici, pozadí, barvy hodnot a názvů (společně nebo jednotlivě) a barvu dělicích čar. Seznam stanic načítá prohlížeč z wxmet.cz při úpravě nastavení. Pokud HTTP selže, zkusí HTTPS. Brána načítá měření samostatně přes HTTP při aktivní obrazovce každých 10 minut. Po chybě prodlužuje interval opakování až na 10 minut. Chybějící hodnoty zobrazí jako `--`. Po 60 minutách bez platných dat brána zobrazí první nakonfigurované hodiny. Pokud žádné hodiny nemá, dočasně vypne displej. Po dobu náhradního zobrazení se sekvence pozastaví. Po obnovení dat se počasí automaticky vrátí a sekvence pokračuje. Ruční nastavení napájení zůstává zachováno. Stav požadavku je dostupný přes `GET /api/weather`. Připojení vyžaduje internet, dostatek volné RAM pro HTTP. Zdroj dat je [WXMET](https://wxmet.cz/api/), licence CC BY-NC 4.0.

V editoru se tato obrazovka jmenuje **wxmet.cz** a nabízí stanice OUTDOOR i INDOOR. Na displeji používá názvy TEPL, VLHK a TLAK s jedním prázdným řádkem před hodnotou. Desetinná tečka má užší rozestup. Záporné teploty, které by po zaokrouhlení na desetinu měly dvě číslice před tečkou, se zobrazují jako celá čísla. Například −20,5 se zobrazí jako −21. Dělicí čáry lze vypnout. Aktualizace měření funguje bez otevřeného webu. Brána používá nešifrované HTTP bez ověřování serveru. Data může někdo po cestě změnit. Přesměrování na HTTPS se nenásleduje.

- Typ **Časovač** zobrazuje odpočet ve stylu hodin. Zvolte cílový čas s volitelným datem nebo délku HH:mm:ss až 99:59:59. Celé minuty lze zadat také samostatně. Odpočet podle délky spustíte, pozastavíte a vynulujete v seznamu obrazovek. Bez data se cílový čas opakuje denně. S datem se odpočítává do konkrétního místního data a času, po cíli zůstává nula. Delší odpočet se zobrazí jako 99:59:59, dokud se nevejde do rozsahu. Bez synchronizovaného času zobrazuje pomlčky.
- **Stopky** měří uplynulý čas a mají ovládání Start, Pauza a Reset v seznamu obrazovek. Oba typy používají vzhled hodin včetně písma a barev. Ruční stav běží i při přepnutí obrazovky nebo vypnutí displeje, po restartu brány se vynuluje.
- Hodiny jsou výchozí obrazovka. K dispozici je až osm obrazovek. V kartě **Sekvence** lze nastavit intervalové přehrávání, denní rozvrh nebo kombinovaný režim. Každý seznam má až 16 položek.
- V kombinovaném režimu vyberte v poli **Upravit seznam** opakovanou sekvenci a časové události. Časové události nastavte pevnými časy od a do s přesností na minuty. Mohou pokračovat přes půlnoc, shodné časy znamenají celý den. Během události se intervalová sekvence pozastaví a poté pokračuje se zbývající dobou. Mimo události se zobrazuje aktuální položka intervalové sekvence. Původní obrazovka se obnoví až při zastavení sekvence. Při překryvu má přednost nejpozději začínající platná událost. Bez opakování zůstane po konci sekvence poslední obrazovka a časové události běží dál.
- V denním rozvrhu nastavte pro obrazovky časy od a do. Mimo tyto časy se zobrazí obrazovka aktivní před spuštěním rozvrhu. Události mohou přejít přes půlnoc. Bez platného času rozvrh čeká na NTP.
- Mezi položkami jsou na výběr okamžité přepnutí, prolnutí, posun doleva a setření zleva. Přepnutí z nativně posouvaného textu nebo na něj proběhne okamžitě, protože jeho polohu nelze synchronizovat s RGB mezisnímky. U ostatních animací lze nastavit délku od 200 do 2000 ms. Po uložení klikněte na **Spustit**. Brána si stav spuštění uloží a po restartu sekvenci obnoví. **Zastavit** nebo ruční výběr obrazovky uloží zastavený stav. Intervalová sekvence začne po restartu od první položky, denní rozvrh vybere položku podle času po synchronizaci NTP. Ruční výběr zastaví běžící sekvenci a uloží výchozí obrazovku. Tlačítko **Zastavit** vrátí obrazovku aktivní před spuštěním sekvence. Totéž platí při dokončení neopakované intervalové sekvence.
- V editoru hodin lze vybrat sedmisegmentové nebo bitmapové písmo a samostatnou barvu dvojteček. Bitmapové písmo má jedničku s patkou.
- Text má klasické a tučné bitmapové písmo. Rychlost posunu je 0–120 px/s, kde 0 zastaví pohyb. Poloha se počítá podle uplynulého času a opakuje se s mezerou. BLE odesílá nejnovější snímek, takže při pomalém přenosu mohou některé mezilehlé pozice přeskočit. Plynulost fyzického displeje závisí na rychlosti BLE. Dobu posledního přenosu najdete v diagnostice.
- U vlastního textu lze zapnout **Jeden průchod**. Text vstoupí z vybraného okraje, projede celý displej a po odjezdu zůstane černá plocha. Při další aktivaci začne znovu. S volbou **Plynulý posun v displeji** brána přidá za text až 256 prázdných znaků. Displej po textu zobrazí černou mezeru a sekvence jej při přepnutí nahradí další obrazovkou. Po vyčerpání mezery se nativní text může zopakovat. Při odmítnutí paketu nebo nastavené pauze posouvá text brána po potvrzených RGB snímcích. Při rychlosti 0 se text zobrazí staticky.
- Pro běžící text lze zapnout **Plynulý posun v displeji**. Tento režim používá černé pozadí a výběr barvy pozadí se uzamkne. Po vypnutí režimu lze barvu znovu nastavit. Při odmítnutí nativního příkazu se použije RGB posun.
- Typ **Kombinovaná** používá horních 7 pixelů pro čas `HH:mm` vlevo a současně teplotu, vlhkost a tlak s jednotkami ve třech částech posunutých o 3 pixely doprava, tlak končí u pravého okraje. Spodních 9 pixelů obsahuje text. Volitelnou vodorovnou dělicí čáru lze obarvit. Lze vybrat stanici, barvu hodin, jednotlivých hodnot, textu i pozadí a nastavit posun textu. Text v této obrazovce skládá brána do společného RGB snímku. Rychlost posunu má úrovně 0 až 5. Nula zastaví pohyb, úrovně 1 až 5 posouvají text o 1, 2, 4, 8 a 12 pixelů na potvrzený snímek. Při pomalém BLE se posun zpomalí. Nativní posun pouze spodního řádku není u použitého protokolu ověřen; dokonale plynulý posun proto závisí na rychlosti spojení.
- Pořadí položek sekvence lze změnit přetažením úchytu ⠿ myší nebo prstem, případně šipkami. V denním rozvrhu přesun přiřadí obrazovky k existujícím časům. Změny potvrďte tlačítkem **Uložit**.
- Bitmapová abeceda podporuje českou diakritiku a běžné znaky. V textové obrazovce zapněte **Rozlišovat malá písmena** pro zachování velikosti písmen. Volba funguje i při nativním posunu. Chybějící znaky nahrazuje `?`.
- V seznamu obrazovek lze tlačítkem **Kopírovat** vytvořit a otevřít kopii. Text podporuje jednu barvu, přechod mezi dvěma barvami a duhu. Barvy se mění po znacích. Posun lze směrovat doleva nebo doprava a nastavit pauzu mezi průchody do 5000 ms. Při pauze vykresluje posun brána přes BLE.
- Karta **Notifikace** přijímá zprávy přes autentizovaný webhook. Nastavte výchozí dobu, písmo, velikost, barvy a efekty i způsob posunu stejně jako u textové obrazovky. Volba **Jeden průchod** přidá při nativním posunu černou mezeru za text. Při ukončení podle doby zůstane mezera až do návratu k původní obrazovce, pokud se mezitím text nezopakuje. Jednotlivé volby lze přepsat v JSON zprávě. Zobrazení lze ukončit po nastavené době nebo po zvoleném počtu průchodů posouvajícího se textu. Při plynulém posunu v displeji brána odhaduje počet průchodů podle nastavené rychlosti. Skutečné ukončení se může časově lišit. Pokud se text neposouvá, použije se nastavená doba. Nová zpráva nahradí právě zobrazenou a po vypršení doby se obnoví původní obrazovka nebo sekvence. Ručně vypnutý displej zůstává vypnutý.
- Webhook přijímá POST na `/api/notifications` s Bearer klíčem. Například `{"message":"Dvere otevreny","duration":15,"color":16711680}`. Vynechané volby převezmou nastavení karty. Příklady a rozsahy jsou v [REST API](docs/REST_API.md).
- V nastavení lze exportovat a obnovit konfiguraci JSON. Záloha obsahuje obrazovky, sekvence, nastavení brány a výběr BLE displeje. Údaje Wi-Fi a přístupový klíč se do exportu neukládají. Obnova nahradí současnou konfiguraci.
- Vymazání nahradí aktivní obsah černým snímkem. Obsah obnoví **Obnovit obrazovku**, výběr obrazovky nebo spuštění sekvence. Jas a napájení jsou persistentní nastavení. Vypnutý displej přestane dostávat snímky až do zapnutí. V kartě **Displej** lze nastavit denní plán vypnutí od–do v místním čase, i přes půlnoc. Během vypnutí se intervalová sekvence pozastaví a po zapnutí pokračuje se zbývající dobou. Časové události se po zapnutí vyhodnotí podle aktuálního času. Ruční vypnutí zůstává v platnosti i po konci plánu. Bez synchronizovaného času se plán nepoužije.
- Firmware aktualizujte v **Nastavení** souborem `.pio/build/<prostředí>/firmware.bin` ze stejného prostředí. Bootloader a tabulka oddílů se mění přes USB.
- API i OTA vyžadují Bearer klíč. HTTP používejte na důvěryhodné lokální síti. Brána nepoužívá TLS a klíč je při HTTP přenosu čitelný pro účastníky, kteří mohou odposlouchávat provoz. Tovární nastavení vygeneruje po restartu nový klíč.

## Rozsah kompatibility

Firmware vyžaduje GATT iPixel a typ `0x84`. Používá dočasný slot a potvrzení příjmu. Výrobci mohou znovu aktivovat vlastní program mimo kontrolu BLE klienta, například po restartu displeje. Brána při novém spojení znovu odešle živý obsah. Modely s aplikačním heslem nebo jiným rozložením matice vyžadují samostatné ověření.

Na některých verzích 96 × 16 hlásí ESPHome chybu prvních dvou pixelů. Diagnostika nabízí vzor a volitelný pokus o opravu dvěma cílenými zápisy. Jde o zápisy bez aplikačního potvrzení. Potvrzený snímek vyjadřuje poslední přijatý obrazový paket a neměří skutečný obraz na LED. Rychlost plynulého posouvání závisí na MTU a dostupném rádiovém čase.

- [Architektura](docs/ARCHITECTURE.md)
- [BLE protokol a kompatibilita](docs/BLE_PROTOCOL.md)
- [REST API](docs/REST_API.md)
- [Zdroje a licence](docs/SOURCES.md)
- [Výsledky testů a postup na fyzickém displeji](docs/TESTING.md)
