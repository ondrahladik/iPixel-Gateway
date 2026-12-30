# Testy

## Automatické testy

Hostitelské testy pokrývají vykreslování, protokol, konfiguraci a webové rozhraní.

- C++ test kontroluje CRC-32, hlavičku a velikost RGB snímku, pořadí barev, délku ATT fragmentů a formát notifikací.
- Testy nativního textu kontrolují hlavičku, bitmapy, české UTF-8, barvy a CRC. Animaci, směr, rychlost a návrat k RGB při odmítnutí ověřte také na fyzickém displeji.
- Test framebufferu kontroluje ořez, barvu pozadí, změnu obsahu, českou diakritiku a náhradu nepodporovaného znaku.
- Testy notifikací kontrolují nativní černou mezeru, volbu jednoho průchodu a obnovu nastavení.
- Jednorázový posun se testuje v obou směrech, při chybějícím potvrzení BLE a po odeslání černého snímku. Test nativního paketu kontroluje výplň, pořadí znaků, limit velikosti a CRC.
- Testy hodin kontrolují pixely pro `00:00:00`, `23:59:59`, `--:--:--`, bitmapovou jedničku a barvu i blikání dvojteček. Posun se testuje při rychlostech 0–120 px/s, nepravidelných intervalech a přetečení `millis()`.
- Test časového pásma kontroluje převod času před a po obou přechodech v roce 2026. Na Windows používá python-dateutil.
- Testy playlistu kontrolují obnovu uloženého stavu, přednost ručního zastavení před starším automatickým startem, zastavení, opakování, délku položek a přetečení `millis()`. Denní rozvrh se ověřuje při čekání na NTP, před první položkou a přes půlnoc. Denní i kombinované události používají časy od–do včetně přechodu přes půlnoc a celodenního intervalu. V kombinovaném režimu ověřte návrat k intervalové sekvenci a spuštění bez časových událostí. Ověřte návrat na původní obrazovku mimo události denního rozvrhu. Testují se také mezisnímky prolnutí, posunu a setření.
- Test notifikací kontroluje výchozí hodnoty, rozsahy JSON, zpětnou kompatibilitu zálohy a návrat na původní obrazovku. Webový test ověřuje nastavení a odeslání zprávy se simulovaným API.
- Validátory REST API se testují pro nastavení, POSIX TZ, typ obrazovky, neplatný rozsah, neexistující ID, dobu položek a MAC.
- Test webu používá Edge s šířkou 390 px a simulované API. Kontroluje přihlášení, náhledy, písmo, barvy dvojteček, český text, posun, sekvence, změnu pořadí, přechody, časové pásmo a log.

Pro ověření OTA, rádiové koexistence a dlouhodobého provozu použijte fyzické zařízení.

### Sestavení a využití paměti

Po sestavení příkazem `pio run -e esp32` zobrazí PlatformIO využití statické RAM a flash pro zvolenou desku. Pro další cíle nahraďte `esp32` názvem prostředí z `platformio.ini`.

Volnou paměť a její minimum za běhu poskytuje `GET /api/status`. Maximální velikost jednoho aplikačního OTA oddílu je 2 031 616 B podle `firmware/partitions.csv`.

## Opakování automatických kontrol

Po stažení ArduinoJson prostřednictvím `pio pkg install -e esp32` použijte lokální kompilátor kompatibilní s příkazem `c++`.

```sh
python tests/run_host.py --cxx c++
node --check .build/host/app.js
```

Na Windows použijte například clang++ z LLVM-MinGW. Pro časový test na Windows nainstalujte `python-dateutil==2.9.0.post0`. Alternativní cesta k hlavičkám ArduinoJson je parametr `--arduino-json`.

Test webu používá Playwright pro Node.js. Proměnnou `IPIXEL_BROWSER` lze nasměrovat na nainstalované Chromium nebo Edge. V opačném případě Playwright používá svůj Chromium.

```sh
node tests/web_smoke.cjs
```

Na zprovozněné bráně spusťte existující test skutečného HTTP API. Skript kontroluje autentizaci, skutečný formát náhledu a chybové odpovědi. Klíč čte bezpečným dotazem nebo z proměnné `IPIXEL_TOKEN`.

```sh
python tests/api_check.py http://ipixel-gateway.local
```

## Postup fyzického ověření

Před testem zaznamenejte typ ESP32, revizi MCU/BLE displeje, model, vyjednané MTU a verzi firmware brány.

| Zkouška | Postup a kritérium |
| --- | --- |
| První spuštění | Připojte se k AP a uložte správné údaje Wi-Fi. Přihlaste se přes mDNS i přes DHCP adresu. Ověřte po restartu stejný klíč, síť a výchozí obrazovku. |
| První BLE spojení | Odpojte aplikaci iPixel Color, spusťte sken a vyberte panel. Zkontrolujte MAC, RSSI, typ `0x84`, 96 × 16, MTU a přechod `initializing` → `ready`. |
| Převzetí programu | Začněte s již uloženou a hrající animací panelu. Po spojení očekávejte krátký černý snímek a hodiny. Přepněte na statický text a sledujte, zda se původní program v příštích pěti minutách sám nevrátí. Následně ověřte, že původní slot je stále dostupný v aplikaci. |
| Všech 1536 bodů | Zapněte diagnostiku a pošlete vzor. Zkontrolujte obě krajní řady, oddělovací čáry, rohy a RGB bodů (0,0), (1,0) a (2,0). Při vadě porovnejte volitelnou opravu prvních dvou pixelů a zaznamenejte, zda zabrala. |
| Hodiny za provozu | Po NTP sledujte sekundy nejméně minutu. Porovnejte fyzický displej s požadovaným a potvrzeným náhledem. Zaznamenejte případný přeskok a přenosové časy. |
| Posun textu | Zapněte posun a porovnejte 0, 10 a 120 px/s. Změřte posun podle času a sledujte dobu BLE přenosu v diagnostice. Při delším přenosu mohou mezisnímky chybět. |
| Kombinovaná obrazovka | Vyberte stanici a zobrazte hodiny, počasí a spodní text. Zkontrolujte `HH:mm` vlevo, současnou teplotu, vlhkost a tlak s jednotkami uprostřed jednotlivých částí a volitelnou čáru s nastavenou barvou, české znaky, stav `--` při nedostupných datech a změnu rychlosti posunu při různých dobách BLE přenosu. Porovnejte rychlost v náhledu a na panelu. |
| Přepnutí nativního textu | Do sekvence vložte nativně posouvaný text, hodiny a kombinovanou obrazovku. Nastavte prolnutí. Při přechodu z nativního textu a na něj očekávejte čisté okamžité přepnutí bez trhaných mezisnímků. Přechod mezi dvěma RGB obrazovkami má zvolenou animaci zachovat. |
| Obnova sekvence | Spusťte intervalovou a denní sekvenci, restartujte bránu a ověřte pokračování od první položky nebo výběr podle času. Zastavte sekvenci, restartujte a ověřte, že zůstala vypnutá. |
| Plán vypnutí displeje | Nastavte vypnutí přes půlnoc a ověřte fyzické zhasnutí, zapnutí a pokračování intervalové sekvence. Ověřte ruční vypnutí i start bez synchronizovaného času. |
| Denní rozvrh a přechody | Vytvořte dvě položky několik minut od sebe a spusťte rozvrh. Ověřte přepnutí podle místního času, animaci, zachování aktivní položky a volitelný start po restartu. |
| Výpadek internetu | Zastavte přístup k NTP se zachovanou Wi-Fi. Po dřívější úspěšné synchronizaci mají hodiny běžet dál. Po studeném startu bez NTP očekávejte `--:--:--`. |
| Výpadek Wi-Fi | Vypněte AP/router nejméně na dvě minuty. Displej má pokračovat přes BLE a brána má nabídnout konfigurační AP. Po obnovení sítě ověřte dostupnost webu i nulový přírůstek BLE reconnectů způsobený výpadkem Wi-Fi. |
| Výpadek BLE | Přesuňte nebo vypněte panel. Web, vykreslování a NTP mají pokračovat. Po návratu panelu očekávejte nový takeover a aktuální snímek. |
| Restart displeje | Odpojte napájení panelu a znovu je připojte. Ověřte obnovení BLE, jasu a aktuálního obrazu. |
| Restart brány | Restartujte ESP32 z webu. Ověřte konfiguraci, vybraný panel, výchozí obrazovku, playlist a NTP. |
| Zátěž HTTP a RF | Souběžně obnovujte oba náhledy a spouštějte sken při běžících hodinách. Sledujte prodlevy, volnou RAM, přenosové chyby a maximálně jeden čekající snímek. |
| Autentizace a OTA | Spusťte `tests/api_check.py`. Přes OTA nahrajte vlastní správný `firmware.bin` pro danou desku a ověřte obnovení konfigurace. Neúplný přenos musí ponechat zaváděný oddíl beze změny. |
| Webhook | Odešlete JSON přes POST. Ověřte dobu, barvy, obnovení sekvence a odmítnutí neplatného JSON. Sledujte volnou RAM. |
| Nativní průchody notifikace | Na panelu s podporou nativního posunu odešlete notifikaci s `nativeScroll:true`, `scroll:true` a `passes:2`. Ověřte plynulý pohyb bez mezisnímků z brány a návrat na předchozí obrazovku po přibližně dvou průchodech. Porovnejte skutečný okamžik návratu s odhadem brány při různých rychlostech; displej nehlásí jednotlivé dokončené průchody. |
| Běh 24 h | Střídejte hodiny a posouvající se text. Zachyťte uptime, minimum heapu, počet výpadků, počet znovupřipojení a dobu přenosu. Zkouška projde, pokud se ESP32 samovolně nerestartuje, heap nevykazuje setrvalý pokles a displej se po vloženém výpadku vrátí ke správnému obsahu. |

Při nesouladu zapněte detailní log a zopakujte inicializaci a testovací vzor. Uložte hex notifikaci identifikace, oznámení verze, odpovědi na napájení, jas a `02 00`, současně vyjednané MTU a značku času. Pokud brána hlásí ACK, ale uložený program se po několika minutách vrací, porovnejte BLE záznam živého kreslení nebo odeslání obrázku z oficiální aplikace na témže panelu. Ověřte hlavičku a slot před jakoukoli změnou režimu. Při pořizování záznamu nepoužívejte mazání ani zápis do programových slotů.
