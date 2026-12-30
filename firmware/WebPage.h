#pragma once
inline constexpr char WebPage[] = R"WEB(<!doctype html>
<html lang="cs">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>iPixel Gateway</title>
<link rel="stylesheet" href="/app.css">
<script src="/app.js" defer></script>
</head>
<body>
<header class="top">
  <div class="brand"><span class="mark" aria-hidden="true"></span><strong>iPixel Gateway</strong></div>
  <div class="top-actions"><span id="network-status" class="state">Odhlášeno</span><button id="logout" class="quiet" hidden>Odhlásit</button></div>
</header>
<main>
<section id="login" class="card login">
  <h1>Přihlášení k bráně</h1>
  <p>V sériovém monitoru ESP32 zadejte příkaz <code>key</code>. Zobrazený klíč slouží také jako heslo k síti iPixel-Gateway.</p>
  <form id="login-form"><label>Přístupový klíč<input id="key" type="password" minlength="32" maxlength="32" autocomplete="current-password" required></label><button class="primary">Přihlásit</button></form>
</section>
<div id="workspace" hidden>
<nav id="tabs" aria-label="Správa brány">
  <button data-view="overview" aria-current="page">Přehled</button><button data-view="screens">Obrazovky</button>
  <button data-view="playlist">Sekvence</button><button data-view="display">Displej</button>
  <button data-view="notifications">Notifikace</button><button data-view="settings">Nastavení</button><button data-view="diagnostics">Diagnostika</button>
</nav>
<section id="overview" class="view">
  <div class="heading"><h1>Přehled</h1><span id="display-status" class="state"></span></div>
  <section class="card matrix-card">
    <div class="heading"><div><h2>Náhled displeje</h2><p>96 × 16 pixelů</p></div>
      <label class="sr" for="preview-mode">Zdroj snímku</label>
      <select id="preview-mode"><option value="">Požadovaný snímek</option><option value="/confirmed">Potvrzený snímek</option></select>
    </div>
    <div class="matrix"><canvas id="matrix" width="480" height="80" aria-label="Náhled LED matice"></canvas></div>
    <p id="frame-status" class="muted"></p>
  </section>
  <dl id="overview-fields" class="tiles"></dl>
</section>
<section id="screens" class="view" hidden>
  <div class="heading"><h1>Obrazovky</h1><button id="new-screen" class="primary">Přidat obrazovku</button></div>
  <div class="split">
    <div id="screen-list" class="card rows"></div>
    <form id="screen-form" class="card form">
      <h2 id="editor-title">Nová obrazovka</h2>
      <div class="form-grid">
        <label>Název<input name="name" maxlength="48" required></label>
        <label>Typ<select name="type"><option value="clock">Hodiny</option><option value="timer">Časovač</option><option value="stopwatch">Stopky</option><option value="text">Vlastní text</option><option value="weather">wxmet.cz</option><option value="composite">Kombinovaná</option></select></label>
        <label id="font-field">Písmo<select name="font"></select></label>
        <label id="foreground-field">Barva popředí<input name="color" type="color"></label>
        <label>Barva pozadí<input name="background" type="color"></label>
      </div>
      <div id="clock-options" class="form-grid" hidden>
        <label>Barva dvojteček<input name="colonColor" type="color"></label>
        <label>Stejná barva jako číslice<select name="colonSame" data-boolean><option value="true" selected>Ano</option><option value="false">Ne</option></select></label>
        <label class="wide">Blikající dvojtečky<select name="blink" data-boolean><option value="true">Ano</option><option value="false" selected>Ne</option></select></label>
      </div>
      <div id="timer-options" class="form-grid" hidden>
        <label class="wide">Režim časovače<select name="timerFixed" data-boolean><option value="false">Délka odpočtu</option><option value="true">Čas dne</option></select></label>
        <label id="timer-date" hidden>Datum cíle (prázdné = denně)<input id="timer-target-date" type="date" min="1970-01-01" max="2099-12-31"></label>
        <label id="timer-target" hidden>Cílový čas<input id="timer-target-time" type="time" step="1" value="12:00:00"></label>
        <label class="timer-duration">Délka (HH:mm:ss)<input id="timer-duration-time" type="text" inputmode="text" value="02:00:00" maxlength="8"></label>
        <label class="timer-duration">Celé minuty<input id="timer-duration-minutes" type="number" min="0" max="5999" value="120"></label>
      </div>
      <div id="text-options" class="form-grid" hidden>
        <label class="wide">Text<input name="text" maxlength="240"></label>
        <label id="text-scale-field">Velikost<select name="scale"><option value="0">Automaticky</option><option value="1">Malá</option><option value="2">Velká</option></select></label>
        <label>Rozlišovat malá písmena<select name="lowercase" data-boolean><option value="true" selected>Ano</option><option value="false">Ne</option></select></label>
        <label>Barevný efekt<select name="textEffect"><option value="none">Jedna barva</option><option value="gradient">Přechod barev</option><option value="rainbow">Duha</option></select></label>
        <label id="effect-color" hidden>Koncová barva<input name="effectColor" type="color"></label>
        <label>Zarovnání<select name="align"><option value="0">Vlevo</option><option value="1">Na střed</option><option value="2">Vpravo</option></select></label>
        <label id="text-speed-field">Rychlost (px/s, 0 = bez pohybu)<input name="speed" type="number" min="0" max="120" required></label>
        <label>Posouvat vždy<select name="scroll" data-boolean><option value="true">Ano</option><option value="false" selected>Ne</option></select></label>
        <label>Posouvat při přesahu<select name="autoScroll" data-boolean><option value="true" selected>Ano</option><option value="false">Ne</option></select></label>
        <label>Směr posunu<select name="reverseScroll"><option value="left">Doleva</option><option value="right">Doprava</option></select></label>
        <label>Pauza mezi průchody (ms)<input name="pauseMs" type="number" min="0" max="5000" value="0"></label>
        <label id="single-pass-field">Jeden průchod<select name="singlePass" data-boolean><option value="false" selected>Ne</option><option value="true">Ano</option></select></label>
        <label id="text-native-field" class="wide">Plynulý posun v displeji<select name="nativeScroll" data-boolean><option value="true">Ano</option><option value="false" selected>Ne</option></select></label>
        <p id="single-pass-notice" class="wide" hidden>Za textem následuje černá mezera. Při dlouhém zobrazení se text může zopakovat.</p>
        <p id="pause-notice" class="wide" hidden>Při nastavené pauze vykresluje posun brána.</p>
      </div>
      <div id="composite-options" class="form-grid" hidden>
        <label>Barva hodin<input name="clockColor" type="color" value="#ff9f43"></label>
        <label>Dělicí čára<select name="compositeLine"><option value="false">Ne</option><option value="true">Ano</option></select></label>
        <label>Barva čáry<input name="compositeLineColor" type="color" value="#4488aa"></label>
        <label>Rychlost posunu<select name="scrollLevel"><option value="0">0 · Bez pohybu</option><option value="1" selected>1 · Pomalu</option><option value="2">2 · Středně</option><option value="3">3 · Rychle</option><option value="4">4 · Velmi rychle</option><option value="5">5 · Nejrychleji</option></select></label>
      </div>
      <div id="weather-options" class="form-grid" hidden>
        <label class="wide weather-station-field">Stanice:<select id="weather-stations"><option value="">Načíst stanice</option></select></label>
        <div class="actions wide"><button id="weather-refresh" type="button">Obnovit stanice</button><span id="weather-message" role="status"></span></div>
        <input name="station" id="weather-station" type="hidden">
        <label>Barvy hodnot<select id="value-mode"><option value="shared">Společná</option><option value="each">Každá zvlášť</option></select></label>
        <label>Společná barva hodnot<input id="value-shared" type="color" value="#ffffff"></label>
        <label class="value-each" hidden>Teplota<input id="value-0" type="color" value="#ffffff"></label>
        <label class="value-each" hidden>Vlhkost<input id="value-1" type="color" value="#ffffff"></label>
        <label class="value-each" hidden>Tlak<input id="value-2" type="color" value="#ffffff"></label>
        <label class="weather-only">Barvy názvů<select id="label-mode"><option value="shared">Společná</option><option value="each">Každá zvlášť</option></select></label>
        <label class="weather-only">Společná barva názvů<input id="label-shared" type="color" value="#66ccff"></label>
        <label class="label-each weather-only" hidden>Název teploty<input id="label-0" type="color" value="#66ccff"></label>
        <label class="label-each weather-only" hidden>Název vlhkosti<input id="label-1" type="color" value="#66ccff"></label>
        <label class="label-each weather-only" hidden>Název tlaku<input id="label-2" type="color" value="#66ccff"></label>
        <label class="weather-only">Dělicí čáry<select id="weather-lines"><option value="true" selected>Ano</option><option value="false">Ne</option></select></label>
        <label class="weather-only">Barva dělicích čar<input id="line-color" type="color" value="#4488aa"></label>
        <p class="wide muted weather-only">Hodnoty jsou v °C, % a hPa. Data se obnovují každých 10 minut.</p>
      </div>
      <button class="primary">Uložit obrazovku</button>
    </form>
  </div>
</section>
<section id="playlist" class="view" hidden>
  <div class="heading"><h1>Sekvence</h1><span id="playlist-status" class="state"></span></div>
  <div class="card form">
    <div class="form-grid">
      <label>Režim sekvence<select id="playlist-mode"><option value="interval">Podle délky zobrazení</option><option value="daily">Denní rozvrh podle času</option><option value="combined">Kombinovaný</option></select></label>
      <label>Přechod obrazovek<select id="playlist-transition"><option value="none">Bez animace</option><option value="fade">Prolnutí</option><option value="slide">Posun doleva</option><option value="wipe">Setření zleva</option></select></label>
      <label id="transition-length" hidden>Délka přechodu (ms)<input id="playlist-transition-ms" type="number" min="200" max="2000" value="600"></label>
    </div>
    <p id="daily-help" hidden>Každý den se v zadaný čas zobrazí vybraná obrazovka. Zůstane aktivní do dalšího času, i přes půlnoc.</p>
    <label id="combined-editor" hidden>Upravit seznam<select id="combined-list"><option value="interval">Opakovaná sekvence</option><option value="daily">Časové události</option></select></label>
    <div id="playlist-rows" class="rows"></div>
    <div class="actions"><select id="playlist-add" aria-label="Obrazovka k přidání"></select><button id="add-entry">Přidat do sekvence</button></div>
    <label id="playlist-repeat">Opakovat sekvenci<select id="repeat" data-boolean><option value="true">Ano</option><option value="false" selected>Ne</option></select></label>
    <p>Brána si pamatuje spuštění sekvence a po restartu ji obnoví, dokud ji nezastavíte.</p>
    <div class="actions"><button id="save-playlist" class="primary">Uložit</button><button data-action="/api/playlist/start">Spustit</button><button data-action="/api/playlist/stop">Zastavit</button></div>
  </div>
</section>
<section id="display" class="view" hidden>
  <div class="heading"><h1>Displej</h1><button id="scan" class="primary">Vyhledat BLE zařízení</button></div>
  <div class="split">
    <section class="card"><h2>Dostupné displeje</h2><p id="scan-status" class="muted"></p><div id="devices" class="rows"></div></section>
    <section class="card form">
      <h2>Ovládání displeje</h2><dl id="display-fields" class="details"></dl>
      <form id="brightness-form" class="actions"><label>Jas (%)<input id="brightness" type="number" min="0" max="100" required></label><button>Uložit jas</button></form>
      <form id="display-schedule-form" class="form">
        <h3>Plán vypnutí displeje</h3>
        <div class="form-grid">
          <label class="wide">Automatické vypnutí<select name="enabled"><option value="false">Ne</option><option value="true">Ano</option></select></label>
          <label>Vypnout od<input name="from" type="time" step="60" required></label>
          <label>Zapnout v<input name="to" type="time" step="60" required></label>
        </div>
        <p id="display-schedule-status" class="muted"></p>
        <button>Uložit plán</button>
      </form>
      <div class="actions"><button id="power">Zapnout</button><button id="connect-saved">Připojit vybraný</button><button data-action="/api/ble/disconnect">Odpojit</button></div>
      <div class="actions"><button data-action="/api/display/clear">Vymazat obraz</button><button data-action="/api/display/resume">Obnovit obrazovku</button><button data-action="/api/display/reinitialize">Inicializovat BLE</button></div>
    </section>
  </div>
</section>
<section id="notifications" class="view" hidden>
  <h1>Notifikace</h1>
  <div class="split">
    <form id="notification-config" class="card form">
      <h2>Výchozí vzhled</h2>
      <label>Ukončení notifikace<select name="endMode"><option value="duration">Podle doby</option><option value="passes">Podle počtu průchodů</option></select></label>
      <label id="notification-duration">Doba zobrazení (s)<input name="duration" type="number" min="1" max="3600" required></label>
      <label id="notification-passes">Počet průchodů<input name="passes" type="number" min="1" max="100" required></label>
      <p id="notification-passes-help" hidden>Při nativním posunu se konec průchodu odhaduje. Pro černou mezeru zapněte Jeden průchod. Pokud se text neposouvá, použije se doba zobrazení.</p>
      <div class="form-grid">
        <label>Barva textu<input name="color" type="color"></label>
        <label>Barva pozadí<input name="background" type="color"></label>
        <label>Písmo<select name="font"><option value="classic">Klasické</option><option value="bold">Tučné</option></select></label>
        <label>Zarovnání<select name="align"><option value="0">Vlevo</option><option value="1">Na střed</option><option value="2">Vpravo</option></select></label>
        <label>Velikost<select name="scale"><option value="0">Automaticky</option><option value="1">Malá</option><option value="2">Velká</option></select></label>
        <label>Rozlišovat malá písmena<select name="lowercase"><option value="true">Ano</option><option value="false">Ne</option></select></label>
        <label>Barevný efekt<select name="textEffect"><option value="none">Jedna barva</option><option value="gradient">Přechod barev</option><option value="rainbow">Duha</option></select></label>
        <label id="notification-effect-color">Koncová barva<input name="effectColor" type="color"></label>
        <label>Posouvat vždy<select name="scroll"><option value="false">Ne</option><option value="true">Ano</option></select></label>
        <label>Posouvat při přesahu<select name="autoScroll"><option value="true">Ano</option><option value="false">Ne</option></select></label>
        <label>Směr posunu<select name="reverseScroll"><option value="false">Doleva</option><option value="true">Doprava</option></select></label>
        <label>Pauza mezi průchody (ms)<input name="pauseMs" type="number" min="0" max="5000" required></label>
        <label>Plynulý posun v displeji<select name="nativeScroll"><option value="false">Ne</option><option value="true">Ano</option></select></label>
        <label>Jeden průchod<select name="singlePass"><option value="false">Ne</option><option value="true">Ano</option></select></label>
        <label>Rychlost (px/s)<input name="speed" type="number" min="0" max="120" required></label>
      </div>
      <button class="primary">Uložit nastavení</button>
    </form>
    <div class="stack">
      <section class="card form">
        <h2>Webhook</h2>
        <label>Příjem webhooku<select form="notification-config" name="webhookEnabled"><option value="true">Zapnuto</option><option value="false">Vypnuto</option></select></label>
        <p>Odesílejte JSON metodou POST na <code>/api/notifications</code> s hlavičkou Authorization obsahující Bearer klíč brány.</p>
        <p>Volitelné hodnoty přepíší výchozí nastavení.</p>
      </section>
      <form id="notification-test" class="card form">
        <h2>Odeslat zprávu</h2>
        <label>Zpráva<input id="notification-message" maxlength="240"></label>
        <button id="notification-json" type="button">Vytvořit JSON z nastavení</button>
        <label>JSON<textarea id="notification-payload" rows="9" required>{"message":"Test"}</textarea></label>
        <button class="primary">Odeslat na displej</button>
      </form>
    </div>
  </div>
</section>
<section id="settings" class="view" hidden>
  <h1>Nastavení</h1>
  <div class="split">
    <form id="settings-form" class="card form">
      <h2>Brána a čas</h2>
      <label>Název zařízení<input name="hostname" maxlength="32" required></label>
      <label>Server NTP<input name="ntp" maxlength="96" required></label>
      <label>Časové pásmo POSIX<input name="tz" maxlength="96" required></label>
      <div class="form-grid">
        <label>Výchozí jas (%)<input name="brightness" type="number" min="0" max="100" required></label>
        <label>Výchozí obrazovka<select name="active" required></select></label>
      </div>
      <label>Zaznamenávat příkazy a odpovědi BLE<select name="debug" data-boolean><option value="true">Ano</option><option value="false" selected>Ne</option></select></label>
      <label>Opravovat první dva pixely po přenosu<select name="repairPixels" data-boolean><option value="true">Ano</option><option value="false" selected>Ne</option></select></label>
      <button class="primary">Uložit nastavení</button>
    </form>
    <div class="stack">
      <form id="wifi-form" class="card form">
        <h2>Wi-Fi</h2><p id="wifi-setup" class="muted"></p>
        <label>Název sítě (SSID)<input name="ssid" maxlength="32" required></label>
        <label>Heslo Wi-Fi<input name="password" type="password" maxlength="64" autocomplete="new-password"></label>
        <button class="primary">Ověřit a uložit Wi-Fi</button>
      </form>
      <form id="ota-form" class="card form"><h2>Aktualizace firmwaru</h2><label>Obraz .bin<input id="ota-file" type="file" accept=".bin" required></label><button>Nahrát aktualizaci</button></form>
      <section class="card form">
        <h2>Záloha konfigurace</h2>
        <p>Obsahuje obrazovky, sekvence a nastavení brány. Přístupový klíč a údaje Wi-Fi se nezálohují.</p>
        <button id="backup-export">Exportovat JSON</button>
        <form id="backup-form" class="form"><label>Soubor JSON<input id="backup-file" type="file" accept=".json,application/json" required></label><button>Obnovit ze zálohy</button></form>
      </section>
      <section class="card"><h2>Systém</h2><div class="actions"><button id="restart">Restartovat bránu</button><button id="reset" class="danger">Tovární nastavení</button></div></section>
    </div>
  </div>
</section>
<section id="diagnostics" class="view" hidden>
  <h1>Diagnostika</h1>
  <dl id="diagnostic-fields" class="tiles"></dl>
  <section class="card form"><div class="heading"><h2>Log událostí</h2><button id="refresh-logs">Obnovit log</button></div>
    <div class="actions"><button data-action="/api/display/pattern">Testovací vzor</button><button data-action="/api/display/resume">Ukončit vzor</button></div>
    <pre id="logs"></pre>
  </section>
</section>
</div>
<p id="message" role="status" hidden></p>
</main>
</body>
</html>)WEB";
