# REST API

Brána poskytuje JSON na portu 80. Všechny cesty pod `/api/` vyžadují hlavičku `Authorization: Bearer <klíč>`. Zápisy s tělem používají `Content-Type: application/json`. OTA přijímá přímo binární soubor s `application/octet-stream`.

Odpovědi obsahují objekt, operace bez dat vracejí `{"ok":true}`. U stavového kódu 202 je požadavek přijatý. Výsledek BLE zkontrolujte přes `GET /api/display`. Tělo JSON má limit 8 KiB. Chybový formát je jednotný.

```json
{"error":{"code":"brightness","message":"Jas musí být celé číslo od 0 do 100."}}
```

Stavové kódy zahrnují 200, 201 (nová obrazovka), 202 (přijetí požadavku), 400 (vadný JSON), 401 (chybné nebo chybějící ověření), 404 (cesta nebo zdroj), 405 (metoda), 408 (neúplný požadavek), 409 (konflikt se stavem), 413 (velikost), 415 (typ obsahu), 422 (neplatná hodnota) a 500/503 (zdroje nebo uložení).

## Přehled a displej

| Metoda a cesta | Tělo a výsledek |
| --- | --- |
| `GET /api/status` | `version`, `uptime` v sekundách, `freeHeap`, `minHeap` v B, `hostname`, `wifi` se stavem a IP, `time`, `ntpSynced`, `lastNtpSync` jako Unix čas, `active`, `activeName`, `pattern`, `scrolling`, `animating`, `playlistRunning` |
| `GET /api/display` | stav GATT a připravenosti, MAC, zvolený typ adresy, název, detekovaný model, FW, RSSI, MTU, rozměry, nastavení napájení a jasu, čítače a přenosové ID |
| `GET /api/display/framebuffer` | `id`, `width`, `height`, `source:"desired"`, `encoding:"rgb888-base64"`, `data`. Po dekódování 4608 B RGB po řádcích |
| `GET /api/display/framebuffer/confirmed` | stejný formát s `source:"confirmed"`. Vrací 404 do prvního potvrzeného snímku aktuální relace |
| `POST /api/display/brightness` | `{"value":35}`, celé číslo 0–100 |
| `POST /api/display/schedule` | `{"enabled":true,"from":1320,"to":420}`, časy v minutách od půlnoci. Při zapnutí musí být různé. |
| `POST /api/display/power` | `{"on":true}`, hodnota boolean |
| `POST /api/display/clear` | zastaví sekvenci a dočasně zobrazí černou |
| `POST /api/display/resume` | znovu aktivuje aktuální obrazovku |
| `POST /api/display/reinitialize` | obnoví spojení a provede takeover, vyžaduje zvolené a povolené BLE |
| `POST /api/display/pattern` | vzor pro první pixely a celý panel, vyžaduje `debug:true` |

`GET /api/display` vrací také `displaySchedule`, `displayOffFrom`, `displayOffTo` a `scheduledOff`. Plán vypíná displej od začátku včetně do konce bez koncové minuty. Používá místní synchronizovaný čas. Ruční stav `power` má při vypnutí přednost.

`connected` označuje GATT spojení a `ready` dokončenou inicializaci. `confirmedId` a `desiredId` mohou být rozdílné. ID 0 je převzetí černým snímkem, jeho platnost určuje `confirmed`. `sent` a `failed` jsou počty přijatých a neúspěšných snímků od startu brány, včetně opakování a inicializačních snímků. `inFlight` a `pendingFrames` zobrazují stav přenosu a dosud nepotvrzenou generaci. `transferMs` udává čas poslední obrazové transakce. Volitelná oprava dvou bodů se do doby ani potvrzení celého snímku nezapočítává.

## BLE

| Metoda a cesta | Tělo a výsledek |
| --- | --- |
| `POST /api/ble/scan` | spustí sken přibližně na 4,5 s |
| `GET /api/ble/devices` | `scanning`, `devices` s položkami `name`, `address`, `type`, `rssi` |
| `POST /api/ble/connect` | `{"address":"AA:BB:CC:DD:EE:FF","type":0}`. Použijte skutečnou adresu a typ z výsledků skenu |
| `POST /api/ble/disconnect` | vypne automatické připojování, zachová vybraný displej |

## Obrazovky a sekvence

### wxmet.cz

`GET /api/weather` vrací `station`, `busy`, `fresh`, `ageMs`, `httpCode` a hodnoty `temperature` (°C), `humidity` (%) a `pressure` (hPa). Chybějící nebo prošlé hodnoty jsou `null`. Kód `-1` značí selhání síťového požadavku a `-2` nedostatek paměti. Brána načítá data pro aktivní meteorologickou nebo kombinovanou obrazovku. `fresh` označuje stáří úspěšného načtení do 60 minut, ne stáří měření na stanici. Čistě meteorologická obrazovka po vypršení platnosti zobrazí hodiny nebo dočasně vypne displej, pokud hodiny nejsou nakonfigurované. Kombinovaná obrazovka zachová čas a text a chybějící měření označí `--`.

Odpověď obsahuje také `source` (`none`, `esp32`), `networkError`, `heapBefore`, `largestBlock`, `requiredHeap` a `stackFree`. Velikosti jsou v bajtech. Měření načítá ESP32 samostatně.

`httpCode` popisuje poslední pokus ESP32. Hodnota `-1` značí síťovou chybu nebo timeout, `-2` nedostatek RAM, `-4` neplatnou odpověď. Kladné hodnoty jsou HTTP statusy.

Pro `POST /api/screens` a `PUT /api/screens/{id}` použijte například

```json
{"type":"weather","name":"WXMET","color":16777215,"background":0,"station":"0565","valueColors":[16777215,16777215,16777215],"labelColors":[6737151,6737151,6737151],"lineColor":4495530}
```

Pole barev mají pořadí teplota, vlhkost, tlak. Prefix je hexadecimální řetězec, aby se zachovaly úvodní nuly. Volitelné pole `showLines` typu boolean ovládá dělicí čáry, výchozí hodnota je `true`. Editor nabízí stanice s `place=OUTDOOR` a `place=INDOOR` z [veřejného API WXMET](https://wxmet.cz/api/).

Kombinovaná obrazovka používá `type:composite`. Vyžaduje `station`, tři `valueColors`, `clockColor` a textová pole stejně jako typ `text`. Volitelná pole `showLines` a `lineColor` ovládají vodorovnou čáru mezi řádky. `color` určuje barvu spodního textu a `background` celé pozadí. `font` je `classic` nebo `bold`, `scale` se nastaví na 1 a `nativeScroll` na `false` bez ohledu na požadavek. Horní řádek zobrazuje `HH:mm` vlevo a současně teplotu v °C, vlhkost v % a tlak v hPa vpravo. Hodnoty jsou posunuté o 3 pixely doprava a tlak končí u pravého okraje. Horní údaje používají malé bitmapové písmo. Při nesynchronizovaném čase zobrazuje `--:--`. `scrollLevel` vybírá úroveň 0 až 5. Úroveň 0 zastaví pohyb, ostatní posouvají text o 1, 2, 4, 8 a 12 pixelů na potvrzený snímek. Starší zálohy bez `scrollLevel` se převedou z `speed`. Při pomalém BLE se posun zpomalí. Přepnutí mezi nativním textem a kombinovanou obrazovkou je bez mezisnímků.

`GET /api/status` při aktivní kombinované obrazovce vrací `compositeSpeed`, odhad rychlosti posunu v px/s podle posledního přenosu a `compositeLevel` se zvolenou úrovní. Diagnostika zároveň ukazuje dobu posledního BLE přenosu. Tyto údaje popisují plánování v bráně, ne naměřenou rychlost pohybu fyzických LED.

```json
{"type":"composite","name":"Přehled","station":"0565","text":"Zprávy dne","color":16777215,"background":0,"clockColor":16752451,"valueColors":[16711680,43775,65280],"font":"classic","scale":1,"align":0,"speed":20,"scroll":true,"autoScroll":true}
```

Textová obrazovka podporuje volitelné pole `nativeScroll` typu boolean. Hodnota `true` zapne posun řízený displejem, pokud je posun textu aktivní. Brána při zapnutí nastaví pozadí na černou. Výchozí hodnota je `false`. `GET /api/display` vrací `nativeText`, které označuje úspěšně potvrzený nativní text. V tomto režimu není k dispozici potvrzený RGB snímek. `GET /api/status` obsahuje také `largestHeapBlock`, velikost největšího volného bloku v bajtech.

| Metoda a cesta | Tělo a výsledek |
| --- | --- |
| `GET /api/screens` | `screens` a aktuální `active` |
| `POST /api/screens` | vytvoří obrazovku, odpověď 201 s ID, nejvýše 12 obrazovek |
| `PUT /api/screens/{id}` | nahradí konfiguraci existující obrazovky |
| `DELETE /api/screens/{id}` | odstraní obrazovku a její položky playlistu, vyžaduje alespoň jednu zbývající obrazovku |
| `POST /api/screens/{id}/activate` | zastaví sekvenci, přepne a uloží výchozí obrazovku |
| `GET /api/playlist` | nastavení obou seznamů, `running` a při známé aktivní položce `index` od nuly |
| `PUT /api/playlist` | uloží konfiguraci obou režimů a běžící sekvenci znovu spustí, pokud má platný seznam |
| `POST /api/playlist/start` | spustí zvolený režim. Interval začíná první položkou a denní režim vybere obrazovku pro místní čas |
| `POST /api/playlist/stop` | zastaví sekvenci a obnoví obrazovku aktivní před jejím spuštěním |

Tělo pro hodiny. `color`, `background` a volitelná `colonColor` jsou celá čísla RGB od 0 do 16777215. Hodnota `null` nebo vynechaná `colonColor` přebírá barvu číslic. `font` přijímá `bitmap` a `segment`. Vynechaný `font` zachovává kompatibilitu se sedmisegmentovými hodinami ze staršího API.

```json
{"name":"Hodiny","type":"clock","color":16752451,"background":0,"blink":true,"font":"bitmap","colonColor":65280}
```

Tělo pro text. Název má 1–48 bajtů UTF-8. Text má nejvýše 240 bajtů UTF-8. `scale` 0 vybírá automatickou velikost, 1 malou a 2 velkou. `align` 0/1/2 značí vlevo/střed/vpravo. `font` je `classic` nebo `bold`. Volitelné `lowercase:true` rozlišuje malá písmena. `speed` je rychlost 0–120 px/s. Nula zastaví pohyb. Poloha se počítá podle času. `autoScroll` povoluje posouvání po přesáhnutí šířky. `scroll` povoluje posouvání i pro krátký text.

```json
{"name":"Text","type":"text","text":"Ukázkový text","color":16777215,"background":0,"font":"bold","scale":0,"align":1,"speed":16,"scroll":false,"autoScroll":true,"nativeScroll":false}
```

Volitelné pole `singlePass:true` u vlastního textu zapne jednorázový průchod. Při `nativeScroll:true` a nulové pauze brána přidá za text až 256 prázdných znaků, omezených velikostí paketu 12 KiB a 500 znaky. Displej zobrazí černou mezeru. Po jejím vyčerpání se může text zopakovat. Sekvence přepíná obrazovky podle nastavené doby. Při odmítnutí nativního paketu nebo nenulové pauze brána posouvá text po potvrzených RGB snímcích a po posledním kroku odešle černý snímek. Při nulové rychlosti se text zobrazí staticky.

Text podporuje `textEffect` s hodnotami `none`, `gradient`, `rainbow`. U přechodu určuje `effectColor` koncovou RGB barvu. `reverseScroll:true` posouvá doprava. `pauseMs` určuje pauzu mezi průchody v rozsahu 0–5000 ms. Při nenulové pauze se používá vykreslování v bráně.

Autentizované `GET /api/system/backup` vrací konfiguraci se schématem 1. `PUT /api/system/backup` ověří a uloží celý objekt zálohy. Záloha obsahuje výběr BLE displeje a nastavení notifikací, ale neobsahuje přístupový klíč, údaje Wi-Fi ani hesla. Úspěšná obnova zastaví běžící sekvenci a aktivuje výchozí obrazovku.

Příklad konfigurace s denním rozvrhem. Oba seznamy mohou mít každý až 16 položek. `id` musí existovat a lze jej použít opakovaně. V režimu `interval` je `seconds` doba 1–3600 s. V režimu `daily` je `minute` počet minut od půlnoci v rozsahu 0–1439. Časy rozvrhu musí být jedinečné, brána je na vstupu seřadí. Mimo časové události se zobrazí obrazovka aktivní před spuštěním rozvrhu. Dokud čas není synchronizovaný, API vrátí `running:true` a vynechá `index`.

```json
{
  "mode": "daily",
  "repeat": true,
  "entries": [{"id":1,"seconds":20},{"id":2,"seconds":10}],
  "schedule": [{"id":1,"minute":420,"endMinute":480},{"id":2,"minute":990,"endMinute":1080}],
  "scheduleAutostart": true,
  "transition": "fade",
  "transitionMs": 600
}
```

Hodnoty `transition` jsou `none`, `fade`, `slide` a `wipe`. `transitionMs` má rozsah 200–2000 ms. Doba položky zahrnuje přechod. Pole `repeat` se používá v intervalovém a kombinovaném režimu. Denní rozvrh se opakuje každý den. Stav spuštění se ukládá samostatně do NVS při změně běhu a po restartu se obnoví pro všechny režimy. Interval začíná první položkou, denní rozvrh čeká na platný místní čas. Zastavení nebo ruční výběr stav vypne. `scheduleAutostart` slouží pouze k převzetí staršího nastavení, pokud dosud není uložen stav běhu. Stav běhu není součástí exportu konfigurace. Starší požadavky s pouhými `entries` a `repeat` zůstávají platné.

V režimech `daily` a `combined` obsahuje položka `schedule` začátek `minute` a konec `endMinute` (0–1439 minut od půlnoci). Časy mají vždy minutovou přesnost. Starší `endSecond` se při načtení zaokrouhlí nahoru na minutu. Konec před začátkem znamená přechod přes půlnoc, shodné časy znamenají celý den. Starší pole `seconds` (1–86400) se nadále přijímá a délka se zaokrouhlí nahoru na celou minutu. V režimu `daily` se mimo události zobrazí obrazovka aktivní před spuštěním rozvrhu. V režimu `combined` událost pozastaví intervalovou sekvenci a po skončení se obnoví zbývající doba. Mimo události se zobrazuje položka intervalové sekvence; časový seznam může být prázdný. Starší denní rozvrh bez konců se převede na intervaly do dalšího začátku. Při překryvu vyhrává nejpozději začínající platná událost. Bez synchronizovaného času běží intervalová sekvence. Po skončení neopakované sekvence zůstává poslední položka. API při události vrací `scheduleIndex`.

## Časovač a stopky

Obrazovka typu timer používá timerFixed (boolean), timerMinute (0–1439 minut od půlnoci), timerSecond (0–59), timerDate (volitelné místní datum YYYY-MM-DD, 1970–2099, prázdné znamená denně) a timerSeconds (délka 1–359999 sekund). Starší timerMinutes (1–5999) se přijímá při chybějícím timerSeconds. Odpočet k datu se po cíli zastaví na nule a nad rozsahem zobrazuje 99:59:59. Typ stopwatch další nastavení nepotřebuje. Oba typy podporují font (bitmap nebo segment), color, background, colonColor a blink jako hodiny.

GET /api/timers/{id} vrací running, elapsedMs, remainingMs a fixed. POST /api/timers/{id} přijímá {"action":"start"}, pause nebo reset. Pevný čas dne se řídí místním časem a ruční ovládání vrací 409. Stav měření se po restartu neobnovuje.

## Notifikace

| Metoda a cesta | Tělo a výsledek |
| --- | --- |
| `GET /api/notifications/config` | Výchozí nastavení zpráv a stav webhooku. |
| `PUT /api/notifications/config` | Celé nastavení notifikací. |
| `POST /api/notifications` | Zpráva JSON, při přijetí vrací 202. Vyžaduje Bearer klíč. Vypnutý webhook vrací 409, neplatná zpráva 422. |

Ukončení určuje `endMode` s hodnotou `duration` nebo `passes`. Pole `passes` má rozsah 1–100. Samotné `passes` ve zprávě zvolí ukončení po průchodech. Samotné `duration` zvolí ukončení podle doby. Při `nativeScroll:true` zůstává posun plynulý v displeji. Displej neposílá potvrzení dokončeného průchodu, proto brána počet průchodů odhaduje podle své rychlosti a délky textu. Počítání začíná až po potvrzení nativního textu. Pokud potvrzení do 10 sekund od připravenosti displeje nepřijde, použije se RGB posun. Skutečné ukončení se může časově lišit. Pokud se zpráva neposouvá nebo má nulovou rychlost, použije se `duration`.

Příklad zprávy pro webhook. Povinný je pouze `message` (1–240 bajtů UTF-8). Volitelné `duration` je v sekundách (1–3600), `color` a `background` jsou RGB čísla 0–16777215, `font` je `classic` nebo `bold`, `speed` je 0–120 px/s, `align` je 0/1/2 pro vlevo/střed/vpravo a `scroll` je boolean. Vynechané položky používají výchozí nastavení brány. Volitelné `scale` přijímá 0–2, `lowercase`, `autoScroll`, `nativeScroll`, `singlePass` a `reverseScroll` jsou booleany. `singlePass:true` přidá při nativním posunu až 256 prázdných znaků. Po vyčerpání mezery se text může zopakovat. Při ukončení podle průchodů vyžaduje tato volba `passes:1`. Nativní posun s ukončením po jednom průchodu používá mezeru i bez této volby. `pauseMs` je pauza 0–5000 ms, `textEffect` přijímá `none`, `gradient` nebo `rainbow` a `effectColor` je koncová RGB barva přechodu. Při `nativeScroll:true` se použije černé pozadí. Při nenulové pauze vykresluje posun brána. Podpora nativního posunu závisí na displeji.

```json
{"message":"Dvere otevreny","duration":15,"color":16711680,"background":0,"font":"bold","speed":20,"align":1,"scroll":true}
```

```sh
curl -H "Authorization: Bearer $IPIXEL_TOKEN" -H "Content-Type: application/json" -d '{"message":"Dvere otevreny","duration":15}' http://ipixel-gateway.local/api/notifications
```

Nastavení obsahuje `webhookEnabled` a výchozí `duration`, `endMode`, `passes`, `color`, `background`, `font`, `speed`, `align`, `scroll`, `scale`, `lowercase`, `autoScroll`, `nativeScroll`, `reverseScroll`, `pauseMs`, `textEffect` a `effectColor`. U nových zpráv má přednost poslední přijatá. Během zobrazení je sekvence pozastavena. Ruční aktivace obrazovky nebo vymazání displeje notifikaci ukončí.

## Nastavení, logy a firmware

| Metoda a cesta | Tělo a výsledek |
| --- | --- |
| `GET /api/settings` | všechny níže uvedené položky nastavení |
| `PUT /api/settings` | celé nastavení včetně požadovaného ID výchozí obrazovky |
| `POST /api/settings/wifi` | `{"ssid":"<ssid>","password":"<heslo>"}`, prázdné heslo pro otevřenou Wi-Fi. Výsledek v `wifi.setup` |
| `GET /api/logs` | až 48 událostí s `ms` od startu a `message`. Zapnutá diagnostika zapisuje hlavičky příkazů a krátké odpovědi |
| `POST /api/system/restart` | naplánuje restart |
| `POST /api/system/factory-reset` | vyžaduje `{"confirm":"RESET ESP32"}`. Resetuje konfiguraci brány včetně přihlašovacího klíče a restartuje |
| `POST /api/system/ota` | binární `firmware.bin` pro danou desku. Pokud SDK ověří obraz, brána z něj po restartu nabootuje |

```json
{"hostname":"ipixel-gateway","ntp":"pool.ntp.org","tz":"CET-1CEST,M3.5.0/2,M10.5.0/3","brightness":35,"active":1,"debug":false,"repairPixels":false}
```

Příklady z shellu. Proměnná `IPIXEL_TOKEN` obsahuje klíč vyžádaný přes USB.

```sh
curl -H "Authorization: Bearer $IPIXEL_TOKEN" http://ipixel-gateway.local/api/status
curl -H "Authorization: Bearer $IPIXEL_TOKEN" -H "Content-Type: application/json" \
  -d '{"value":45}' http://ipixel-gateway.local/api/display/brightness
curl -H "Authorization: Bearer $IPIXEL_TOKEN" -H "Content-Type: application/octet-stream" \
  --data-binary @.pio/build/esp32/firmware.bin http://ipixel-gateway.local/api/system/ota
```
