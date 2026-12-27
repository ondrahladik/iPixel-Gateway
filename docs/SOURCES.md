# Zdroje a licence

[WXMET REST API](https://wxmet.cz/api/) poskytuje meteorologická data pod licencí [CC BY-NC 4.0](https://creativecommons.org/licenses/by-nc/4.0/). Integrace používá seznam stanic a poslední měření vybrané stanice.


Při implementaci byly použity informace o interoperabilitě protokolu. Zdrojové soubory, fonty a obrázky referenčních projektů nejsou součástí firmwaru. Rasterizace české abecedy a sedmisegmentových hodin je součástí projektu.

| Zdroj a revize | Přínos | Licence zjištěná v repozitáři |
| --- | --- | --- |
| [iPixel Color](https://ipixelcolor.net/) | funkce oficiální aplikace | veřejná produktová stránka |
| [lucagoc/pypixelcolor](https://github.com/lucagoc/pypixelcolor/tree/6c4d4c8) | GATT, typy zařízení, napájení, Fun Mode, timeouty, notifikace a obrazová data | [MIT](https://github.com/lucagoc/pypixelcolor/blob/6c4d4c8/LICENSE.md) |
| [DonKracho/ESPHome-component-iPixel-ble](https://github.com/DonKracho/ESPHome-component-iPixel-ble/tree/1c29784) | RGB 96×16, live slot, chyba prvních dvou pixelů, sloty a příkazy | [CC BY-NC-SA 4.0](https://github.com/DonKracho/ESPHome-component-iPixel-ble/blob/1c29784/LICENSE-CC-BY-NC-SA-4.0.md) |
| [ToBiDi0410/iPixel-ESP32](https://github.com/ToBiDi0410/iPixel-ESP32/tree/17db9eb) | ESP32 Arduino a HTTP prototyp, přenos textu a PNG | kořenová licence nenalezena |
| [cagcoach/ha-ipixel-color](https://github.com/cagcoach/ha-ipixel-color/tree/08e65da) | průřez implementacemi a druhé mapování typu `84` | [GPL-3.0](https://github.com/cagcoach/ha-ipixel-color/blob/08e65da/LICENSE) |
| [cagedev/ipixel-cli](https://github.com/cagedev/ipixel-cli/tree/2300a44) | starší CLI, PNG, GIF, sloty a vlastní font | kořenová licence nenalezena |
| [AudreyDOh/iPixel-CLI](https://github.com/AudreyDOh/iPixel-CLI/tree/87a7677) | CLI deklarující zkoušku na 96×16, různé varianty napájení a textu | kořenová licence nenalezena, adresář s fonty má samostatnou licenci |
| [akandr/ble-led-panel](https://github.com/akandr/ble-led-panel/tree/afc16fe) | samostatná měření 64×16, rozdíl mezi snímky a bodovým DIY přenosem | [GPL-3.0](https://github.com/akandr/ble-led-panel/blob/afc16fe/LICENSE) |
| [Diskuse #57](https://github.com/lucagoc/pypixelcolor/discussions/57) a [fork ArtiiP](https://github.com/ArtiiP/iPixel-CLI/blob/431b2245a61990fab16c6d7e6721616e94c25e6d/commands.py) | příznak pokračování textu a formáty znaků | citováno jako dokumentace formátu |
| [Issues pypixelcolor](https://github.com/lucagoc/pypixelcolor/issues) a [Issues ESPHome komponenty](https://github.com/DonKracho/ESPHome-component-iPixel-ble/issues) | porovnání hlášení k chování panelů a spojení | veřejná hlášení, bez převzatého kódu |

## Závislosti sestavení a běhu

| Závislost | Verze | Licence nebo podmínky |
| --- | --- | --- |
| [PlatformIO Core](https://github.com/platformio/platformio-core) | 6.1.19 | Apache-2.0 |
| [pioarduino Espressif32](https://github.com/pioarduino/platform-espressif32/releases/tag/55.03.37) | 55.03.37 | Apache-2.0 pro platformu |
| [Arduino ESP32](https://github.com/espressif/arduino-esp32/tree/3.3.7) | 3.3.7 | LGPL-2.1 a licence jednotlivých součástí |
| [ESP-IDF](https://github.com/espressif/esp-idf) | řada 5.5.2 dle balíku pioarduino 55.03.37 | Apache-2.0 pro zdrojové jádro, samostatné licence u binárních částí a knihoven |
| [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino/tree/2.3.7) | 2.3.7 | Apache-2.0, s oznámeními jednotlivých součástí |
| [ArduinoJson](https://github.com/bblanchon/ArduinoJson/tree/v7.4.2) | 7.4.2 | MIT |
| [python-dateutil](https://github.com/dateutil/dateutil) | 2.9.0.post0, volitelný hostitelský test na Windows | Apache-2.0 nebo BSD-3-Clause |

Preferences, DNSServer, WiFi a ESPmDNS pocházejí z Arduino ESP32 Core. HTTP server, OTA, SNTP a FreeRTOS dodává ESP-IDF. Souběžná obsluha RF využívá nastavení `CONFIG_ESP_COEX_SW_COEXIST_ENABLE` dodané v SDK všech čtyř cílových desek. [Dokumentace coexistence Espressif](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-guides/coexist.html)
