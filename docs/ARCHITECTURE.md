# Architektura

Hlavní Arduino úloha obsluhuje Wi-Fi, SNTP, vykreslování a playlist. ESP-IDF obsluhuje HTTP v samostatné úloze. Krátká kritická sekce serializuje změny uživatelské konfigurace s časovým krokem aplikace. Příjem HTTP těla, odeslání odpovědi a streaming OTA probíhají mimo tuto sekci.

Samostatná FreeRTOS úloha vlastní NimBLE klienta a provádí discovery, inicializaci a transakce. Callback BLE kopíruje krátké notifikace do pevné fronty. Mutex chrání snímky a krátké kopie stavu. BLE zápisy a čekání na ACK probíhají mimo něj. Sken má časový limit a zobrazuje až 16 kandidátů.

| Moduly | Odpovědnost |
| --- | --- |
| `main`, `SystemManager`, `Logger` | spuštění, kontrolovaný restart, uptime a ring buffer událostí |
| `WiFiManager`, `TimeManager` | připojení STA, fallback captive AP, mDNS a SNTP |
| `ConfigManager`, `ConfigValidation` | verze konfigurace, perzistence a pravidla vstupů |
| `GraphicsEngine`, `FontManager` | RGB rámec, clipping, bitmapy a UTF-8 |
| `ScreenManager`, `ClockScreen`, `TextScreen`, `CompositeScreen`, `PlaylistManager` | společné rozhraní obrazovek, výběr podle ID, překreslování a sekvence |
| `BLEManager`, `IPixelDisplay`, `IPixelProtocol` | spojení a zotavení, převzetí panelu, ATT fragmenty, ACK a binární paket |
| `WeatherClient`, `WeatherData`, `WeatherScreen` | samostatné HTTP načítání WXMET, validace měření a vykreslení |
| `NotificationService`, `NotificationData` | validace JSON a jednoprková fronta pro webhook |
| `WebServerManager`, `WebRoutes` | HTTP, autentizace, REST, aktualizace a webové soubory |

Každá uložená obrazovka má ID, název, typ a konfiguraci. Obrazovky stejného typu používají jednu vykreslovací instanci. Společné rozhraní nabízí inicializaci, aktualizaci, vykreslení a interval. Při doplnění dalšího typu přidejte konfiguraci a validaci, implementaci rozhraní `Screen` a volbu v `ScreenManager`.

BLE má jeden požadovaný snímek a jeden snímek v přenosu. Pracovní snímek při inicializaci slouží také pro černý obraz. Každý požadavek s novými bity nahradí dřívější čekající obsah. Posun textu vychází z uplynulého času a uchovává zlomkovou část pixelu. Při animaci drží ScreenManager snímek před změnou a snímek nové obrazovky. Mezilehlé snímky přechodu používají stejný výstup jako obrazovky a pomalé BLE může mezisnímky přeskočit. Po výpadku pokračuje virtuální náhled. Nastavení přenosu se slučují podle poslední požadované hodnoty. Potvrzený snímek vzniká pouze po odpovídajícím ACK obrazu a zůstává navázaný na konkrétní BLE relaci.

Při přepnutí z nativního textu nebo na něj se přechodová animace přeskočí. `CompositeScreen` skládá čas, tři hodnoty wxmet.cz a text do jediného RGB snímku bez dalšího framebufferu. Horní údaje kreslí malým bitmapovým písmem. Pokud BLE právě přenáší snímek, nový se nevyrábí. Doba posledního přenosu určuje interval vykreslování. Posun textu postupuje po krocích až po potvrzení předchozího snímku. Na fyzickém displeji je potřeba ověřit dosažitelnou rychlost; protokol neposkytuje doložené vrstvy pro samostatnou animaci spodního řádku.

NVS obsahuje verzi konfigurace a JSON uložený jako jeden binární záznam. Wi-Fi konfigurace, přístupový token a příznak běhu sekvence mají vlastní záznamy. Příznak se zapisuje při spuštění a zastavení, nikoli při přepínání položek. Aktualizaci konfigurace zapisuje `ConfigManager` pouze při změně serializovaného stavu. Přechody mezi položkami playlistu a snímky hodin jsou provozní stav v RAM. Web je v aplikační flash a aktualizuje se společně s firmwarem.

Notifikace používají dočasnou textovou obrazovku v RAM. Fronta uchovává pouze poslední zprávu. Po uplynutí doby se obnoví původní obrazovka a pozastavená sekvence. Webhook používá existující autentizaci HTTP.

Počasí načítá samostatná FreeRTOS úloha přes HTTP při aktivní obrazovce. Při nedostatku paměti se pokus odloží. Platnost posledního úspěšného načtení je 60 minut. `WeatherFallback` poté zvolí nakonfigurované hodiny nebo dočasně vypne displej. Logická obrazovka zůstává aktivní a načítání pokračuje. Po úspěšném načtení se obnoví počasí.
