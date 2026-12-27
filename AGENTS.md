# Pokyny pro práci v projektu

## Programování

- Zachovávej modulární strukturu C++ ve `firmware/`. Sdílenou konfiguraci a validaci udržuj v příslušných modulech.
- V hlavní smyčce a obsluze BLE nepoužívej dlouhá blokující čekání. Omezuj velikost front, bufferů a opakování požadavků.
- Při změnách paměťově náročných částí sleduj spotřebu RAM a chování při výpadku sítě nebo BLE.
- Protokolové příkazy opírej o doložené zdroje v `docs/SOURCES.md`. Přístupové klíče a hesla neukládej do zdrojů ani logů.

## Testy

- Po změně firmwaru spusť `pio run -e esp32`. Další desky sestav podle dopadu změny pomocí prostředí v `platformio.ini`.
- Pro změny vykreslování, konfigurace nebo protokolu spusť `python tests/run_host.py --cxx c++` po instalaci závislostí popsaných v `docs/TESTING.md`.
- Pro změny webu spusť `node tests/web_smoke.cjs` s nainstalovaným Playwright. Pro změny API lze na dostupné bráně spustit `python tests/api_check.py <adresa>`.
- Oprav selhání související se změnou. V závěru uveď výsledky a testy, které nebylo možné spustit. Kompilace sama nepotvrzuje funkčnost na fyzickém displeji.

## Dokumentace

- Při změně chování aktualizuj příslušné části `README.md` a `docs/` ve stejném změnovém kroku.
- Piš česky pro uživatele projektu. Popisuj aktuální chování, postupy a omezení. Vynechávej osobní příklady, historii řešení chyb a pevné údaje o využití paměti z jednotlivých sestavení.
- Při změně API aktualizuj `docs/REST_API.md`, při změně BLE protokolu `docs/BLE_PROTOCOL.md`. Nové závislosti a jejich licence doplň do `docs/SOURCES.md`.

## Verzování

- Verzi firmwaru udržuj v `firmware/SystemManager.h` jako `MAJOR.MINOR.PATCH`.
- Opravy chyb zvyšují PATCH, nové funkce MINOR a nekompatibilní změny MAJOR. Při zvýšení vyšší části vynuluj nižší části.
- Verzi zvyš při dokončení změny chování firmwaru. Čistě dokumentační a testovací úpravy bez změny firmwaru verzi nezvyšují.
- Po změně verze sestav firmware a ověř, že web zobrazuje správnou verzi. Git tagy a vydání vytvářej na výslovný pokyn.
