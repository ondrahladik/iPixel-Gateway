#pragma once
inline constexpr char WebScript[] = R"JS(
'use strict';
const $ = id => document.getElementById(id);
const nodes = (selector, root = document) => [...root.querySelectorAll(selector)];
const model = { key: sessionStorage.getItem('ipixel-key') || '', view: 'overview',
  screens: [], display: {}, status: {}, entries: [], schedule: [], edit: 0, lastFrames: {}, busy: false, logged: false };
let noticeTimer;
function notice(message, error = false) {
  const box = $('message');
  clearTimeout(noticeTimer);
  box.textContent = message;
  box.dataset.error = String(error);
  box.hidden = false;
  noticeTimer = setTimeout(() => { box.hidden = true; }, 6500);
}
async function api(path, method = 'GET', data) {
  const headers = { Authorization: 'Bearer ' + model.key };
  let body;
  if (data instanceof File) {
    headers['Content-Type'] = 'application/octet-stream';
    body = data;
  } else if (data !== undefined) {
    headers['Content-Type'] = 'application/json';
    body = JSON.stringify(data);
  }
  const response = await fetch(path, { method, headers, body, cache: 'no-store', signal: AbortSignal.timeout(data instanceof File ? 185000 : 10000) });
  const result = await response.json();
  if (!response.ok) {
    const err = new Error(result.error?.message || 'Chyba HTTP ' + response.status);
    err.code = response.status;
    throw err;
  }
  return result;
}
function el(tag, text, cls = '') {
  const element = document.createElement(tag);
  if (cls) element.className = cls;
  if (text !== undefined) element.textContent = text;
  return element;
}
function button(label, fn, cls) {
  const element = el('button', label, cls);
  element.type = 'button';
  element.addEventListener('click', () => perform(fn, element));
  return element;
}
const actionIcons = {
  edit: 'M12 5H5a2 2 0 0 0-2 2v12a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2v-7 M15 4l5 5 M9 15l-1 4 4-1L22 8a2 2 0 0 0-5-5z',
  copy: 'M8 7H5a2 2 0 0 0-2 2v11a2 2 0 0 0 2 2h11a2 2 0 0 0 2-2v-3 M10 2h8l4 4v9a2 2 0 0 1-2 2H10a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2z M18 2v5h4',
  delete: 'M3 6h18 M9 6V3h6v3 M6 6l1 14h10l1-14 M10 10v7 M14 10v7'
};
function iconButton(label, icon, fn, cls = '') {
  const control = button('', fn, 'icon-button ' + cls);
  control.setAttribute('aria-label', label);
  control.title = label;
  const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  svg.setAttribute('viewBox', '0 0 24 24');
  svg.setAttribute('aria-hidden', 'true');
  svg.setAttribute('focusable', 'false');
  const path = document.createElementNS(svg.namespaceURI, 'path');
  path.setAttribute('d', actionIcons[icon]);
  svg.append(path);
  control.append(svg);
  return control;
}
function fields(container, values) {
  $(container).replaceChildren(...values.map(([label, value]) => {
    const cell = el('div');
    cell.append(el('dt', label), el('dd', value ?? '—'));
    return cell;
  }));
}
function option(id, label) {
  const result = el('option', label);
  result.value = id;
  return result;
}
function options(select, list) {
  const old = select.value;
  select.replaceChildren(...list.map(s => option(s.id, s.name)));
  if ([...select.options].some(o => o.value === old)) select.value = old;
}
function setLogin(loggedIn) {
  model.logged = loggedIn;
  $('login').hidden = loggedIn;
  $('logout').hidden = !loggedIn;
  $('workspace').hidden = !loggedIn;
  if (!loggedIn) $('network-status').textContent = 'Odhlášeno';
}
function logout() {
  model.key = '';
  sessionStorage.removeItem('ipixel-key');
  setLogin(false);
}
async function perform(fn, control) {
  if (control) control.disabled = true;
  try { await fn(); }
  catch (error) {
    if (error.code === 401) logout();
    notice(error.message || 'Požadavek selhal.', true);
  } finally { if (control) control.disabled = false; }
}
const states = {
  starting: 'Spouštění', idle: 'Odpojeno', connecting: 'Připojování', initializing: 'Inicializace',
  ready: 'Připraven', connect_failed: 'Spojení selhalo', lost_link: 'Spojení přerušeno',
  unsupported_model: 'Nepodporovaný model', missing_service: 'Chybí služba iPixel',
  missing_characteristic: 'Chybí GATT charakteristika', subscribe_failed: 'Chyba notifikací',
  ack_timeout: 'Vypršel čas potvrzení', rejected: 'Displej odmítl příkaz',
  gatt_error: 'Chyba GATT', no_client: 'BLE klient nedostupný'
};
const setupStates = {
  idle: 'Zadejte údaje 2,4GHz sítě.', testing: 'Probíhá ověření sítě.',
  saved: 'Síť uložena.', failed: 'Připojení selhalo. Zůstala předchozí konfigurace.',
  storage_error: 'Síť se nepodařilo uložit.'
};
function displayState(d) { return states[d.state] || d.state || 'Nedostupný'; }
function rssi(value) { return value === undefined || value === 0 ? '—' : value + ' dBm'; }
function showStatus() {
  const { status: s, display: d } = model;
  $('network-status').textContent = s.wifi.connected ? 'Wi-Fi online' : s.wifi.portal ? 'Konfigurační AP' : 'Wi-Fi offline';
  $('display-status').textContent = displayState(d);
  $('wifi-setup').textContent = setupStates[s.wifi.setup] || '';
  const uptime = Math.floor(s.uptime / 3600) + ' h ' + Math.floor(s.uptime % 3600 / 60) + ' min';
  fields('overview-fields', [
    ['Čas', s.time], ['NTP', s.ntpSynced ? 'Synchronizován' : 'Čeká na synchronizaci'],
    ['Aktivní obrazovka', s.pattern ? 'Diagnostický vzor' : s.activeName], ['IP adresa', s.wifi.ip || '—'],
    ['Wi-Fi RSSI', rssi(s.wifi.rssi)], ['Displej', d.name || '—'],
    ['BLE RSSI', rssi(d.rssi)], ['Rozlišení', d.width ? d.width + ' × ' + d.height : 'Čeká na identifikaci'],
    ['Doba provozu', uptime], ['Volná RAM', Math.round(s.freeHeap / 1024) + ' KiB'],
    ['Firmware brány', s.version]
  ]);
  fields('display-fields', [['Stav BLE', displayState(d)], ['GATT', d.connected ? 'Připojeno' : 'Odpojeno'],
    ['Vybraný displej', d.name || '—'], ['MAC', d.address || '—'],
    ['Rozlišení', d.width ? d.width + ' × ' + d.height : '—'], ['Signál', rssi(d.rssi)]]);
  $('power').textContent = d.power ? 'Vypnout' : 'Zapnout';
  const schedule = $('display-schedule-form');
  if (!schedule.dataset.changed) {
    schedule.elements.enabled.value = String(!!d.displaySchedule);
    const format = m => String(Math.floor(m / 60)).padStart(2, '0') + ':' + String(m % 60).padStart(2, '0');
    schedule.elements.from.value = format(d.displayOffFrom ?? 1320);
    schedule.elements.to.value = format(d.displayOffTo ?? 420);
  }
  $('display-schedule-status').textContent = d.scheduledOff ? 'Displej je vypnutý podle plánu.' :
    d.displaySchedule ? 'Časový plán je aktivní.' : 'Časový plán je vypnutý.';
  $('connect-saved').disabled = !d.address;
  const brightness = $('brightness');
  if (document.activeElement !== brightness && !brightness.dataset.changed) brightness.value = d.brightness ?? 0;
  fields('diagnostic-fields', [
    ['Potvrzené přenosy', d.sent], ['Chyby přenosů', d.failed], ['Opětovná připojení', d.reconnects],
    ['Fronta snímků', (d.inFlight ? '1 přenášený' : '0 přenášených') + ' / ' + d.pendingFrames + ' čeká'],
    ['Doba přenosu', d.transferMs + ' ms'],
    ...(s.compositeLevel == null ? [] : [['Posun kombinace', s.compositeLevel]]),
    ['ATT MTU', d.mtu || '—'],
    ['Model', d.model ? '0x' + d.model.toString(16) : '—'], ['Firmware displeje', d.firmware || '—'],
    ['Minimum volné RAM', Math.round(s.minHeap / 1024) + ' KiB'],
    ['Největší volný blok', s.largestHeapBlock == null ? '—' : Math.round(s.largestHeapBlock / 1024) + ' KiB']
  ]);
}
const matrix = $('matrix').getContext('2d');
function paint(rgb) {
  matrix.fillStyle = '#090d0e';
  matrix.fillRect(0, 0, 480, 80);
  for (let i = 0; i < 1536; i++) {
    const p = i * 3;
    const r = rgb?.charCodeAt(p) || 0;
    const g = rgb?.charCodeAt(p + 1) || 0;
    const b = rgb?.charCodeAt(p + 2) || 0;
    matrix.fillStyle = r || g || b ? 'rgb(' + r + ',' + g + ',' + b + ')' : '#192022';
    matrix.fillRect((i % 96) * 5, Math.floor(i / 96) * 5, 4, 4);
  }
}
paint();
async function preview() {
  const mode = $('preview-mode').value;
  const d = model.display;
  const id = mode ? d.confirmedId : d.desiredId;
  if (mode && !d.confirmed) {
    model.lastFrames = {};
    paint();
    $('frame-status').textContent = d.nativeText ? 'Nativní animace displeje nemá potvrzený RGB snímek.'
      : 'Displej zatím nepotvrdil žádný snímek.';
    return;
  }
  const cached = model.lastFrames[mode];
  const frame = cached?.id === id ? cached : await api('/api/display/framebuffer' + mode);
  if ($('preview-mode').value !== mode) return;
  if (cached !== frame || model.shown !== mode) paint(atob(frame.data));
  model.shown = mode;
  model.lastFrames[mode] = frame;
  $('frame-status').textContent = d.nativeText ? 'Nativní animace displeje · náhled je orientační'
    : mode ? 'Potvrzený snímek #' + frame.id
    : 'Požadovaný #' + frame.id + (d.confirmed ? ' · potvrzený #' + d.confirmedId : ' · čeká na potvrzení');
}
async function poll(fast = false) {
  if (model.busy || !model.logged) return;
  model.busy = true;
  try {
    if (fast) {
      model.display = await api('/api/display');
      if (model.view === 'overview') await preview().catch(err => { if (err.code !== 404) throw err; });
      return;
    }
    model.status = await api('/api/status');
    model.display = await api('/api/display');
    showStatus();
    if (model.view === 'overview') await preview().catch(err => { if (err.code !== 404) throw err; });
    if (model.view === 'display' && (model.display.scanning || model.scanWaiting)) await devices();
    if (model.view === 'playlist') {
      const current = await api('/api/playlist');
      $('playlist-status').textContent = !current.running ? 'Zastavena' :
        current.scheduleIndex != null ? 'Časová událost ' + (current.scheduleIndex + 1) :
        current.index == null ? 'Čeká na synchronizaci času' : 'Běží · položka ' + (current.index + 1);
    }
    if (model.view === 'screens' && model.screenActive !== model.status.active) screenList();
  } catch (error) {
    if (error.code === 401) logout();
    else $('network-status').textContent = 'Brána nedostupná';
  } finally { model.busy = false; }
}
setInterval(poll, 1200);
setInterval(() => {
  if (!model.display.nativeText && (model.status.scrolling || model.status.animating) &&
      model.view === 'overview' && !document.hidden) poll(true);
}, 500);

const screenForm = $('screen-form');
const colorHex = value => '#' + Number(value).toString(16).padStart(6, '0');
const yes = input => input.value === 'true';
const setYes = (input, value) => { input.value = value ? 'true' : 'false'; };
let stationCache = [], stationCacheTime = 0, stationLoading = false;
function stationOptions() {
  const select = $('weather-stations');
  const current = $('weather-station').value;
  select.replaceChildren(option('', 'Vyberte stanici'),
    ...stationCache.map(s => option(s.uuid_prefix, [s.city, s.district, s.place === 'INDOOR' ? 'uvnitř' : 'venku'].filter(Boolean).join(' · '))));
  if (current && !stationCache.some(s => s.uuid_prefix === current)) select.append(option(current, 'Uložená stanice'));
  select.value = current;
}
async function loadStations(force = false) {
  if (stationLoading) return;
  if (!force && stationCacheTime && Date.now() - stationCacheTime < 300000) { stationOptions(); return; }
  stationLoading = true;
  $('weather-message').textContent = 'Načítám stanice…';
  try {
    let list, failure = 'Síťový požadavek prohlížeče selhal.';
    for (const scheme of ['http', 'https']) {
      const controller = new AbortController();
      const timeout = setTimeout(() => controller.abort(), 8000);
      try {
        const response = await fetch(scheme + '://wxmet.cz/api/v1/stations', {
          signal: controller.signal, credentials: 'omit'
        });
        if (!response.ok) { failure = 'Server vrátil HTTP ' + response.status + '.'; continue; }
        const data = await response.json();
        if (!Array.isArray(data)) { failure = 'Server vrátil neplatný seznam.'; continue; }
        list = data;
        break;
      } catch (error) {
        failure = error.name === 'AbortError' ? 'Vypršel čas požadavku.' : 'Prohlížeč nemohl načíst seznam.';
      } finally { clearTimeout(timeout); }
    }
    if (!list) throw new Error(failure);
    stationCache = list.filter(s => s && ['OUTDOOR', 'INDOOR'].includes(s.place) && typeof s.uuid_prefix === 'string' &&
      /^[0-9a-f]{1,32}$/i.test(s.uuid_prefix) && typeof s.city === 'string');
    stationCacheTime = Date.now();
    stationOptions();
    $('weather-message').textContent = 'Dostupných stanic: ' + stationCache.length;
  } catch (error) {
    $('weather-message').textContent = 'Seznam stanic není dostupný. ' + error.message + ' Uložená stanice zůstává zachována.';
  } finally { stationLoading = false; }
}
function weatherColors(mode, colors) {
  const shared = $(mode + '-mode').value === 'shared';
  $(mode + '-shared').parentElement.hidden = !shared;
  nodes('.' + mode + '-each').forEach(label => { label.hidden = shared; });
  if (colors) {
    $(mode + '-mode').value = colors.every(c => c === colors[0]) ? 'shared' : 'each';
    $(mode + '-shared').value = colorHex(colors[0]);
    colors.forEach((c, i) => { $(mode + '-' + i).value = colorHex(c); });
    weatherColors(mode);
  }
}
function syncWeatherOnly() {
  if (screenForm.elements.type.value === 'composite') {
    nodes('.weather-only').forEach(label => { label.hidden = true; });
  } else {
    nodes('.weather-only').forEach(label => { label.hidden = false; });
    weatherColors('label');
  }
}
function readWeatherColors(mode) {
  return [0, 1, 2].map(i => parseInt(($(mode + '-' + ($(mode + '-mode').value === 'shared' ? 'shared' : i))).value.slice(1), 16));
}
for (const mode of ['value', 'label']) $(mode + '-mode').addEventListener('change', () => { weatherColors(mode); syncWeatherOnly(); });
$('weather-refresh').addEventListener('click', () => loadStations(true));
$('weather-lines').addEventListener('change', () => { $('line-color').disabled = !yes($('weather-lines')); });
$('weather-stations').addEventListener('change', () => { $('weather-station').value = $('weather-stations').value; });
function syncColon() {
  const form = screenForm.elements;
  form.colonColor.disabled = yes(form.colonSame);
  if (yes(form.colonSame)) form.colonColor.value = form.color.value;
}
function syncTimerMode() {
  const fixed = yes(screenForm.elements.timerFixed);
  $('timer-target').hidden = $('timer-date').hidden = !fixed;
  $('timer-target-date').disabled = !fixed || screenForm.elements.type.value !== 'timer';
  nodes('.timer-duration').forEach(label => { label.hidden = fixed; });
  $('timer-target-time').disabled = !fixed || screenForm.elements.type.value !== 'timer';
  timerDuration.disabled = timerMinutes.disabled = fixed || screenForm.elements.type.value !== 'timer';
}
screenForm.elements.timerFixed.onchange = syncTimerMode;
const timerDuration = $('timer-duration-time'), timerMinutes = $('timer-duration-minutes');
const durationText = seconds => [Math.floor(seconds / 3600), Math.floor(seconds / 60) % 60, seconds % 60]
  .map(n => String(n).padStart(2, '0')).join(':');
function durationSeconds(text) {
  const match = /^(\d{1,2}):([0-5]\d):([0-5]\d)$/.exec(text);
  return match ? Number(match[1]) * 3600 + Number(match[2]) * 60 + Number(match[3]) : 0;
}
timerMinutes.oninput = () => {
  const n = Number(timerMinutes.value);
  if (Number.isInteger(n) && n >= 0 && n <= 5999) timerDuration.value = durationText(n * 60);
};
timerDuration.oninput = () => {
  const n = durationSeconds(timerDuration.value);
  if (n) timerMinutes.value = Math.floor(n / 60);
};
function kind(font) {
  const form = screenForm.elements;
  const clock = ['clock', 'timer', 'stopwatch'].includes(form.type.value);
  const weather = form.type.value === 'weather';
  const composite = form.type.value === 'composite';
  $('clock-options').hidden = !clock;
  $('timer-options').hidden = form.type.value !== 'timer';
  syncTimerMode();
  $('text-options').hidden = clock || weather;
  $('weather-options').hidden = !weather && !composite;
  $('composite-options').hidden = !composite;
  form.compositeLineColor.disabled = !yes(form.compositeLine);
  $('text-scale-field').hidden = composite;
  $('text-speed-field').hidden = composite;
  $('text-native-field').hidden = composite;
  $('single-pass-field').hidden = composite;
  $('font-field').hidden = weather;
  $('foreground-field').hidden = weather;
  $('weather-station').disabled = !weather && !composite;
  if (weather || composite) loadStations();
  form.font.replaceChildren(...(clock
    ? [option('bitmap', 'Bitmapové'), option('segment', 'Sedmisegmentové')]
    : [option('classic', 'Klasické'), option('bold', 'Tučné')]));
  if ([...form.font.options].some(o => o.value === font)) form.font.value = font;
  syncWeatherOnly();
}
let backgroundLocked = false;
let previousBackground = '#000000';
function syncBackground() {
  const form = screenForm.elements;
  const lock = form.type.value === 'text' && yes(form.nativeScroll);
  if (lock && !backgroundLocked) {
    previousBackground = form.background.value;
    form.background.value = '#000000';
  } else if (!lock && backgroundLocked) form.background.value = previousBackground;
  form.background.disabled = lock;
  backgroundLocked = lock;
}
function syncEffects() {
  const form = screenForm.elements;
  $('effect-color').hidden = form.textEffect.value !== 'gradient';
  $('pause-notice').hidden = !yes(form.nativeScroll) || Number(form.pauseMs.value) === 0;
  $('single-pass-notice').hidden = form.type.value !== 'text' || !yes(form.singlePass) || !yes(form.nativeScroll) || Number(form.pauseMs.value) !== 0;
}
function loadEditor(screen = {id: 0, name: '', type: 'text', color: 0xff9f43, background: 0, clockColor: 0xff9f43, text: '', scale: 0,
  align: 1, speed: 16, blink: false, scroll: false, autoScroll: true, nativeScroll: false, lowercase: true,
  textEffect: 'none', effectColor: 0x00aaff, reverseScroll: false, pauseMs: 0}) {
  model.edit = screen.id;
  backgroundLocked = false;
  setYes(screenForm.elements.nativeScroll, false);
  $('editor-title').textContent = screen.id ? 'Upravit obrazovku' : 'Nová obrazovka';
  for (const [key, value] of Object.entries(screen)) {
    const input = screenForm.elements.namedItem(key);
    if (!input || key === 'font' || key === 'colonColor') continue;
    if (key === 'reverseScroll') input.value = value ? 'right' : 'left';
    else if (input.hasAttribute('data-boolean')) setYes(input, value);
    else input.value = input.type === 'color' ? colorHex(value) : value;
  }
  screenForm.elements.scrollLevel.value = screen.scrollLevel ??
    (screen.speed === 0 ? 0 : screen.speed <= 16 ? 1 : screen.speed <= 40 ? 2 : 3);
  $('timer-target-time').value = durationText((screen.timerMinute ?? 720) * 60 + (screen.timerSecond ?? 0));
  $('timer-target-date').value = screen.timerDate || '';
  const seconds = screen.timerSeconds ?? (screen.timerMinutes ?? 120) * 60;
  timerMinutes.value = Math.floor(seconds / 60);
  timerDuration.value = durationText(seconds);
  setYes(screenForm.elements.timerFixed, !!screen.timerFixed);
  kind(screen.font ?? (['clock', 'timer', 'stopwatch'].includes(screen.type) ? 'segment' : 'classic'));
  $('weather-station').value = screen.station || '';
  weatherColors('value', screen.valueColors || [0xffffff, 0xffffff, 0xffffff]);
  weatherColors('label', screen.labelColors || [0x66ccff, 0x66ccff, 0x66ccff]);
  $('line-color').value = colorHex(screen.lineColor ?? 0x4488aa);
  setYes(screenForm.elements.compositeLine, screen.type === 'composite' && !!screen.showLines);
  screenForm.elements.compositeLineColor.value = colorHex(screen.lineColor ?? 0x4488aa);
  screenForm.elements.compositeLineColor.disabled = !yes(screenForm.elements.compositeLine);
  setYes($('weather-lines'), screen.showLines ?? true);
  $('line-color').disabled = !yes($('weather-lines'));
  stationOptions();
  setYes(screenForm.elements.colonSame, screen.colonColor == null);
  screenForm.elements.colonColor.value = colorHex(screen.colonColor ?? screen.color);
  syncColon();
  syncBackground();
  syncEffects();
  syncWeatherOnly();
}
loadEditor();
screenForm.elements.type.addEventListener('change', () => {
  kind();
  if (screenForm.elements.type.value === 'composite') {
    screenForm.elements.scale.value = '1';
    setYes(screenForm.elements.nativeScroll, false);
  }
  syncBackground();
});
screenForm.elements.singlePass.addEventListener('change', () => {
  if (screenForm.elements.type.value === 'text' && yes(screenForm.elements.singlePass))
    setYes(screenForm.elements.nativeScroll, true);
  syncBackground();
  syncEffects();
});
screenForm.elements.nativeScroll.addEventListener('change', () => { syncBackground(); syncEffects(); });
screenForm.elements.compositeLine.addEventListener('change', () => {
  screenForm.elements.compositeLineColor.disabled = !yes(screenForm.elements.compositeLine);
});
screenForm.elements.textEffect.addEventListener('change', syncEffects);
screenForm.elements.pauseMs.addEventListener('input', syncEffects);
screenForm.elements.colonSame.addEventListener('change', syncColon);
screenForm.elements.color.addEventListener('input', syncColon);
$('new-screen').addEventListener('click', () => { loadEditor(); screenForm.elements.name.focus(); });
function screenList() {
  model.screenActive = model.status.active;
  $('screen-list').replaceChildren(...model.screens.map(s => {
    const row = el('div', undefined, 'row');
    const info = el('div');
    info.append(el('strong', s.name), el('p', (s.type === 'clock' ? 'Hodiny' : s.type === 'timer' ? 'Časovač' : s.type === 'stopwatch' ? 'Stopky' : s.type === 'weather' ? 'wxmet.cz' : s.type === 'composite' ? 'Kombinovaná' : 'Text') + (s.id === model.screenActive ? ' · aktivní' : '')));
    const controls = el('div', undefined, 'screen-controls');
    const actions = el('div', undefined, 'actions screen-main-actions');
    controls.append(actions);
    actions.append(button('Aktivovat', async () => { await api('/api/screens/' + s.id + '/activate', 'POST'); await poll(); }),
      iconButton('Upravit', 'edit', () => loadEditor(s)),
      iconButton('Kopírovat', 'copy', async () => {
        const suffix = ' kopie';
        let name = s.name;
        const encoder = new TextEncoder();
        while (encoder.encode(name + suffix).length > 48) name = Array.from(name).slice(0, -1).join('');
        const {id, ...copy} = s;
        copy.name = name + suffix;
        const result = await api('/api/screens', 'POST', copy);
        await loadScreens();
        loadEditor(model.screens.find(item => item.id === result.id));
        notice('Kopie obrazovky vytvořena.');
      }),
      iconButton('Odstranit', 'delete', async () => {
        if (!confirm('Odstranit obrazovku „' + s.name + '“?')) return;
        await api('/api/screens/' + s.id, 'DELETE');
        if (model.edit === s.id) loadEditor();
        await loadScreens();
      }, 'danger'));
    if (s.type === 'stopwatch' || (s.type === 'timer' && !s.timerFixed)) {
      const timeActions = el('div', undefined, 'time-actions');
      for (const [label, action] of [['Start', 'start'], ['Pauza', 'pause'], ['Reset', 'reset']]) {
        const control = button(label, async () => {
          await api('/api/timers/' + s.id, 'POST', {action});
          notice(label + ' · ' + s.name);
        });
        control.setAttribute('aria-label', label + ' · ' + s.name);
        timeActions.append(control);
      }
      controls.append(timeActions);
    }
    row.append(info, controls);
    return row;
  }));
  options($('playlist-add'), model.screens);
  options($('settings-form').elements.active, model.screens);
}
async function loadScreens() {
  const data = await api('/api/screens');
  model.screens = data.screens;
  model.status.active = data.active;
  screenList();
}
screenForm.addEventListener('submit', event => {
  event.preventDefault();
  perform(async () => {
    const form = screenForm.elements;
    const data = {
      name: form.name.value, type: form.type.value, text: form.text.value, font: form.font.value,
      colonColor: yes(form.colonSame) ? null : parseInt(form.colonColor.value.slice(1), 16),
      color: parseInt(form.color.value.slice(1), 16),
      background: form.type.value === 'text' && yes(form.nativeScroll) ? 0 : parseInt(form.background.value.slice(1), 16),
      scale: form.type.value === 'composite' ? 1 : +form.scale.value, align: +form.align.value,
      speed: form.type.value === 'composite' ? [0, 4, 8, 16, 32, 48][+form.scrollLevel.value] : +form.speed.value,
      blink: yes(form.blink), autoScroll: yes(form.autoScroll), scroll: yes(form.scroll),
      nativeScroll: form.type.value === 'text' && yes(form.nativeScroll), lowercase: yes(form.lowercase),
      textEffect: form.textEffect.value, effectColor: parseInt(form.effectColor.value.slice(1), 16),
      singlePass: form.type.value === 'text' && yes(form.singlePass),
      reverseScroll: form.reverseScroll.value === 'right', pauseMs: Number(form.pauseMs.value)
    };
    if (data.type === 'timer') {
      const seconds = durationSeconds(timerDuration.value);
      data.timerFixed = yes(form.timerFixed);
      if (!data.timerFixed && (seconds < 1 || seconds > 359999))
        throw new Error('Délka musí být 00:00:01 až 99:59:59.');
      if (data.timerFixed && !$('timer-target-time').value.match(/^([01]\d|2[0-3]):[0-5]\d(:[0-5]\d)?$/))
        throw new Error('Zadejte cílový čas HH:mm:ss.');
      // Browsers may omit seconds when the value ends in :00.
      const parts = $('timer-target-time').value.split(':').map(Number);
      const targetSeconds = parts[0] * 3600 + parts[1] * 60 + (parts[2] || 0);
      data.timerMinute = data.timerFixed ? Math.floor(targetSeconds / 60) : 720;
      data.timerSecond = data.timerFixed ? targetSeconds % 60 : 0;
      data.timerDate = data.timerFixed ? $('timer-target-date').value : '';
      data.timerSeconds = data.timerFixed ? 7200 : seconds;
    }
    if (data.type === 'weather' || data.type === 'composite') {
      data.station = $('weather-station').value.trim();
      if (!/^[0-9a-f]{1,32}$/i.test(data.station)) throw new Error('Vyberte stanici wxmet.cz.');
      data.valueColors = readWeatherColors('value');
      if (data.type === 'weather') {
        data.labelColors = readWeatherColors('label');
        data.lineColor = parseInt($('line-color').value.slice(1), 16);
        data.showLines = yes($('weather-lines'));
      } else {
        data.scrollLevel = +form.scrollLevel.value;
        data.clockColor = parseInt(form.clockColor.value.slice(1), 16);
        data.showLines = yes(form.compositeLine);
        data.lineColor = parseInt(form.compositeLineColor.value.slice(1), 16);
      }
    }
    if (new TextEncoder().encode(data.text).length > 240 || new TextEncoder().encode(data.name).length > 48)
      throw new Error('Zkraťte text nebo název.');
    const saved = await api('/api/screens' + (model.edit ? '/' + model.edit : ''), model.edit ? 'PUT' : 'POST', data);
    const id = saved.id || model.edit;
    await loadScreens();
    loadEditor(model.screens.find(s => s.id === id));
    notice('Obrazovka uložena.');
  }, event.submitter);
});

function dailyList() {
  const mode = $('playlist-mode').value;
  return mode === 'daily' || (mode === 'combined' && $('combined-list').value === 'daily');
}
function playlistRows() {
  const combined = $('playlist-mode').value === 'combined';
  const daily = dailyList();
  const items = daily ? model.schedule : model.entries;
  $('combined-editor').hidden = !combined;
  $('daily-help').hidden = !daily;
  $('daily-help').textContent = combined ? 'Časová událost pozastaví opakovanou sekvenci od času Od do času Do. Poté sekvence pokračuje. Událost může přejít přes půlnoc. Stejné časy znamenají celý den.' :
    'Obrazovka se zobrazí každý den od času Od do času Do. Mimo události se zobrazí obrazovka aktivní před spuštěním rozvrhu. Stejné časy znamenají celý den.';
  $('playlist-repeat').hidden = $('playlist-mode').value === 'daily';
  if (!items.length) {
    $('playlist-rows').replaceChildren(el('p', 'Sekvence je prázdná.'));
    return;
  }
  // In the daily schedule, moving a screen keeps the existing time slots.
  const reorder = (from, to) => {
    if (from === to || to < 0 || to >= items.length) return;
    const times = daily ? items.map(item => ({minute: item.minute, seconds: item.seconds, endMinute: item.endMinute})) : [];
    items.splice(to, 0, items.splice(from, 1)[0]);
    if (daily) items.forEach((item, index) => { Object.assign(item, times[index]); });
    playlistRows();
  };
  $('playlist-rows').replaceChildren(...items.map((entry, i) => {
    const row = el('div', undefined, 'row playlist-row');
    row.dataset.index = i;
    const actions = el('div', undefined, 'actions');
    const handle = el('button', '⠿', 'drag-handle');
    handle.type = 'button';
    handle.setAttribute('aria-label', 'Přetáhnout položku ' + (i + 1));
    let target = i, pointer = null;
    const clearDrag = () => {
      document.querySelectorAll('.playlist-row').forEach(el => el.classList.remove('dragging', 'drop-target'));
      pointer = null;
    };
    handle.onpointerdown = event => {
      if (event.button !== 0 || pointer !== null) return;
      event.preventDefault();
      pointer = event.pointerId;
      target = i;
      handle.setPointerCapture(pointer);
      row.classList.add('dragging');
    };
    handle.onpointermove = event => {
      if (event.pointerId !== pointer) return;
      const over = document.elementFromPoint(event.clientX, event.clientY)?.closest('.playlist-row');
      if (!over || !$('playlist-rows').contains(over)) return;
      target = Number(over.dataset.index);
      document.querySelectorAll('.playlist-row').forEach(el => el.classList.toggle('drop-target', el === over && over !== row));
    };
    handle.onpointerup = event => {
      if (event.pointerId !== pointer) return;
      clearDrag();
      reorder(i, target);
    };
    handle.onpointercancel = clearDrag;
    handle.onlostpointercapture = clearDrag;
    const input = el('input');
    if (daily) {
      input.type = 'time';
      input.step = 60;
      if (Number.isInteger(entry.minute)) {
        const part = n => String(n).padStart(2, '0');
        input.value = part(Math.floor(entry.minute / 60)) + ':' + part(entry.minute % 60);
      }
      input.setAttribute('aria-label', 'Čas začátku');
      input.oninput = () => {
        const [hour, minute] = input.value.split(':').map(Number);
        entry.minute = input.value ? hour * 60 + minute : null;
      };
      actions.append(input);
      {
        const part = n => String(n).padStart(2, '0');
        const format = m => part(Math.floor(m / 60)) + ':' + part(m % 60);
        if (!Number.isInteger(entry.endMinute) && Number.isInteger(entry.minute)) {
          entry.endMinute = (entry.minute + Math.ceil((entry.seconds ?? 600) / 60)) % 1440;
          delete entry.seconds;
        }
        const startLabel = el('label', 'Od');
        startLabel.append(input);
        actions.append(startLabel);
        const endLabel = el('label', 'Do');
        const end = el('input');
        end.type = 'time';
        end.step = 60;
        end.value = Number.isInteger(entry.endMinute) ? format(entry.endMinute) : '';
        end.setAttribute('aria-label', 'Čas konce');
        end.oninput = () => {
          const [hour, minute] = end.value.split(':').map(Number);
          delete entry.endMinute;
          delete entry.seconds;
          if (end.value) entry.endMinute = hour * 60 + minute;
        };
        endLabel.append(end);
        actions.append(endLabel);
      }
    } else {
      input.type = 'number';
      input.min = 1;
      input.max = 3600;
      input.value = entry.seconds;
      input.setAttribute('aria-label', 'Doba v sekundách');
      input.oninput = () => { entry.seconds = Number(input.value); };
      actions.append(input);
    }
    const up = button('↑', () => reorder(i, i - 1));
    const down = button('↓', () => reorder(i, i + 1));
    up.setAttribute('aria-label', 'Posunout nahoru');
    down.setAttribute('aria-label', 'Posunout dolů');
    up.disabled = i === 0;
    down.disabled = i === items.length - 1;
    actions.append(up, down);
    actions.append(button('Odebrat', () => { items.splice(i, 1); playlistRows(); }));
    const name = el('div', undefined, 'playlist-name');
    name.append(handle, el('strong', model.screens.find(s => s.id === entry.id)?.name || 'Obrazovka'));
    row.append(name, actions);
    return row;
  }));
}
async function loadPlaylist() {
  const data = await api('/api/playlist');
  model.entries = data.entries;
  model.schedule = data.schedule || [];
  setYes($('repeat'), data.repeat);
  $('playlist-mode').value = data.mode || 'interval';
  $('playlist-transition').value = data.transition || 'none';
  $('playlist-transition-ms').value = data.transitionMs || 600;
  $('playlist-transition').onchange();
  playlistRows();
}
$('playlist-mode').onchange = playlistRows;
$('combined-list').onchange = playlistRows;
$('playlist-transition').onchange = () => {
  $('transition-length').hidden = $('playlist-transition').value === 'none';
};
$('add-entry').onclick = () => {
  const daily = dailyList();
  const items = daily ? model.schedule : model.entries;
  const id = Number($('playlist-add').value);
  if (!id || items.length >= 16) return;
  items.push(daily ? {id, minute: null, seconds: 10} : {id, seconds: 10});
  playlistRows();
};
$('save-playlist').onclick = event => perform(async () => {
  const times = model.schedule.map(item => item.minute);
  if (times.some(minute => minute === null)) throw new Error('Zadejte čas všech položek denního rozvrhu.');
  if (new Set(times).size !== times.length) throw new Error('Každý čas může mít jen jednu obrazovku.');
  if ($('playlist-mode').value !== 'interval' && model.schedule.some(item =>
    !Number.isInteger(item.endMinute) || item.endMinute < 0 || item.endMinute > 1439))
    throw new Error('Zadejte čas konce všech časových událostí.');
  await api('/api/playlist', 'PUT', {
    entries: model.entries, schedule: model.schedule, repeat: yes($('repeat')),
    mode: $('playlist-mode').value,
    transition: $('playlist-transition').value, transitionMs: Number($('playlist-transition-ms').value)
  });
  await loadPlaylist();
  notice('Sekvence uložena.');
  await poll();
}, event.currentTarget);

async function devices() {
  const result = await api('/api/ble/devices');
  $('scan-status').textContent = result.scanning ? 'Vyhledávání probíhá…' : result.devices.length ? '' : 'Žádný výsledek.';
  model.scanWaiting = result.scanning;
  $('devices').replaceChildren(...result.devices.map(device => {
    const row = el('div', undefined, 'row');
    const label = el('div');
    label.append(el('strong', device.name || 'iPixel'), el('p', device.address + ' · ' + rssi(device.rssi)));
    row.append(label, button('Připojit', async () => {
      await api('/api/ble/connect', 'POST', {address: device.address, type: device.type});
      notice('Připojování displeje.');
    }));
    return row;
  }));
}
$('scan').onclick = event => perform(async () => {
  await api('/api/ble/scan', 'POST');
  model.scanWaiting = true;
  await devices();
}, event.currentTarget);
$('connect-saved').onclick = event => perform(async () => {
  await api('/api/ble/connect', 'POST', {address: model.display.address, type: model.display.addressType});
  notice('Připojování displeje.');
}, event.currentTarget);
$('power').onclick = event => perform(async () => {
  await api('/api/display/power', 'POST', { on: !model.display.power });
  await poll();
}, event.currentTarget);
const displayScheduleForm = $('display-schedule-form');
displayScheduleForm.oninput = () => { displayScheduleForm.dataset.changed = 'true'; };
displayScheduleForm.onchange = displayScheduleForm.oninput;
displayScheduleForm.onsubmit = event => {
  event.preventDefault();
  perform(async () => {
    const f = displayScheduleForm.elements;
    const minute = value => {
      if (!/^([01]\d|2[0-3]):[0-5]\d$/.test(value)) throw new Error('Zadejte čas ve formátu HH:mm.');
      const [h, m] = value.split(':').map(Number);
      return h * 60 + m;
    };
    const from = minute(f.from.value), to = minute(f.to.value), enabled = yes(f.enabled);
    if (enabled && from === to) throw new Error('Čas vypnutí a zapnutí musí být odlišný.');
    await api('/api/display/schedule', 'POST', {enabled, from, to});
    delete displayScheduleForm.dataset.changed;
    notice('Plán vypnutí uložen.');
    await poll();
  }, event.submitter);
};
$('brightness').oninput = () => { $('brightness').dataset.changed = 'true'; };
$('brightness-form').onsubmit = event => {
  event.preventDefault();
  perform(async () => {
    await api('/api/display/brightness', 'POST', { value: Number($('brightness').value) });
    delete $('brightness').dataset.changed;
    notice('Jas uložen.');
    await poll();
  }, event.submitter);
};
nodes('[data-action]').forEach(control => {
  control.onclick = () => perform(async () => {
    await api(control.dataset.action, 'POST');
    notice('Požadavek přijat.');
    await poll();
  }, control);
});

const settings = $('settings-form');
$('backup-export').onclick = event => perform(async () => {
  const data = await api('/api/system/backup');
  const url = URL.createObjectURL(new Blob([JSON.stringify(data, null, 2)], {type: 'application/json'}));
  const link = el('a');
  link.href = url;
  link.download = 'ipixel-gateway-backup.json';
  document.body.append(link);
  link.click();
  link.remove();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}, event.currentTarget);
$('backup-form').onsubmit = event => {
  event.preventDefault();
  perform(async () => {
    const file = $('backup-file').files[0];
    if (!file || file.size > 32768) throw new Error('Neplatná velikost zálohy.');
    const data = JSON.parse(await file.text());
    if (!confirm('Obnovit konfiguraci? Současné obrazovky a sekvence budou nahrazeny.')) return;
    await api('/api/system/backup', 'PUT', data);
    $('backup-file').value = '';
    await loadScreens();
    await loadSettings();
    notice('Konfigurace obnovena.');
    await poll();
  }, event.submitter);
};
async function loadSettings() {
  const cfg = await api('/api/settings');
  for (const [key, value] of Object.entries(cfg)) {
    const input = settings.elements.namedItem(key);
    if (!input) continue;
    if (input.hasAttribute('data-boolean')) setYes(input, value);
    else input.value = value;
  }
}
settings.onsubmit = event => {
  event.preventDefault();
  perform(async () => {
    const f = settings.elements;
    await api('/api/settings', 'PUT', {hostname: f.hostname.value, ntp: f.ntp.value, tz: f.tz.value,
      brightness: +f.brightness.value, active: +f.active.value, debug: yes(f.debug), repairPixels: yes(f.repairPixels)});
    notice('Nastavení uloženo.');
  }, event.submitter);
};
$('wifi-form').onsubmit = event => {
  event.preventDefault();
  perform(async () => {
    const f = $('wifi-form').elements;
    await api('/api/settings/wifi', 'POST', {ssid: f.ssid.value, password: f.password.value});
    f.password.value = '';
    notice('Ověřuji síť. Brána bude dostupná přes mDNS nebo novou IP.');
  }, event.submitter);
};
$('ota-form').onsubmit = event => {
  event.preventDefault();
  perform(async () => {
    const image = $('ota-file').files[0];
    if (!image || !confirm('Nahrát firmware a restartovat bránu?')) return;
    notice('Probíhá nahrávání firmwaru.');
    await api('/api/system/ota', 'POST', image);
    notice('Firmware je uložen. Brána se restartuje.');
    $('ota-file').value = '';
  }, event.submitter);
};
$('restart').onclick = event => perform(async () => {
  if (confirm('Restartovat bránu?')) {
    await api('/api/system/restart', 'POST');
    notice('Brána se restartuje.');
  }
}, event.currentTarget);
$('reset').onclick = event => perform(async () => {
  const value = prompt('Smazat nastavení brány včetně Wi-Fi a klíče? Pro potvrzení napište RESET ESP32.');
  if (value !== 'RESET ESP32') return;
  await api('/api/system/factory-reset', 'POST', {confirm: value});
  logout();
  notice('Brána obnovena. Po restartu vyžádejte nový klíč přes USB.');
}, event.currentTarget);
async function logs() {
  const output = await api('/api/logs');
  $('logs').textContent = output.events.map(e => '[' + (e.ms / 1000).toFixed(3) + '] ' + e.message).join('\n');
}
$('refresh-logs').onclick = event => perform(logs, event.currentTarget);
$('preview-mode').onchange = () => perform(preview);
const notificationForm = $('notification-config');
function notificationSettings() {
  const f = notificationForm.elements;
  return {webhookEnabled: f.webhookEnabled.value === 'true',
    duration: Number(f.duration.value), endMode: f.endMode.value, passes: Number(f.passes.value),
    color: parseInt(f.color.value.slice(1), 16),
    background: parseInt(f.background.value.slice(1), 16), font: f.font.value,
    align: Number(f.align.value), speed: Number(f.speed.value), scroll: f.scroll.value === 'true',
    scale: Number(f.scale.value), lowercase: f.lowercase.value === 'true',
    autoScroll: f.autoScroll.value === 'true', nativeScroll: f.nativeScroll.value === 'true', singlePass: f.singlePass.value === 'true',
    reverseScroll: f.reverseScroll.value === 'true', pauseMs: Number(f.pauseMs.value),
    textEffect: f.textEffect.value, effectColor: parseInt(f.effectColor.value.slice(1), 16)};
}
async function loadNotifications() {
  const s = await api('/api/notifications/config');
  const f = notificationForm.elements;
  for (const key of ['webhookEnabled','duration','endMode','passes','font','align','speed','scroll','scale','lowercase','autoScroll','nativeScroll','singlePass','reverseScroll','pauseMs','textEffect'])
    f[key].value = String(s[key]);
  f.color.value = colorHex(s.color); f.background.value = colorHex(s.background);
  f.effectColor.value = colorHex(s.effectColor);
  syncNotificationOptions();
}
function syncNotificationOptions() {
  const f = notificationForm.elements;
  const locked = f.nativeScroll.value === 'true';
  if (locked && !f.background.disabled) {
    f.background.dataset.previous = f.background.value;
    f.background.value = '#000000';
  } else if (!locked && f.background.disabled && f.background.dataset.previous) {
    f.background.value = f.background.dataset.previous;
  }
  f.background.disabled = locked;
  $('notification-effect-color').hidden = f.textEffect.value !== 'gradient';
  const byPasses = f.endMode.value === 'passes';
  $('notification-passes').hidden = !byPasses;
  $('notification-passes-help').hidden = !byPasses;
  f.passes.disabled = byPasses && f.singlePass.value === 'true';
  if (f.passes.disabled) f.passes.value = '1';
}
notificationForm.elements.endMode.addEventListener('change', syncNotificationOptions);
notificationForm.elements.singlePass.addEventListener('change', () => {
  if (notificationForm.elements.singlePass.value === 'true') notificationForm.elements.nativeScroll.value = 'true';
  syncNotificationOptions();
});
notificationForm.elements.nativeScroll.addEventListener('change', syncNotificationOptions);
notificationForm.elements.textEffect.addEventListener('change', syncNotificationOptions);
notificationForm.onsubmit = event => {
  event.preventDefault();
  perform(async () => {
    await api('/api/notifications/config', 'PUT', notificationSettings());
    await loadNotifications(); notice('Nastavení notifikací uloženo.');
  }, event.submitter);
};
$('notification-json').onclick = () => {
  const s = notificationSettings();
  $('notification-payload').value = JSON.stringify({message: $('notification-message').value,
    duration: s.duration, endMode: s.endMode, passes: s.passes,
    color: s.color, background: s.background, font: s.font,
    speed: s.speed, align: s.align, scroll: s.scroll, scale: s.scale, lowercase: s.lowercase,
    autoScroll: s.autoScroll, nativeScroll: s.nativeScroll, singlePass: s.singlePass, reverseScroll: s.reverseScroll,
    pauseMs: s.pauseMs, textEffect: s.textEffect, effectColor: s.effectColor}, null, 2);
};
$('notification-test').onsubmit = event => {
  event.preventDefault();
  perform(async () => {
    let data;
    try { data = JSON.parse($('notification-payload').value); }
    catch { throw new Error('Neplatný JSON.'); }
    await api('/api/notifications', 'POST', data); notice('Zpráva odeslána.');
  }, event.submitter);
};
async function view(name) {
  model.view = name;
  nodes('.view').forEach(section => { section.hidden = true; });
  nodes('#tabs button').forEach(tab => {
    if (tab.dataset.view === name) tab.setAttribute('aria-current', 'page');
    else tab.removeAttribute('aria-current');
  });
  if (name === 'screens' || name === 'playlist' || name === 'settings') await loadScreens();
  if (name === 'playlist') await loadPlaylist();
  if (name === 'settings') await loadSettings();
  if (name === 'notifications') await loadNotifications();
  if (name === 'display') await devices();
  if (name === 'diagnostics') await logs();
  if (model.view !== name) return;
  $(name).hidden = false;
  await poll();
}
nodes('#tabs button').forEach(tab => { tab.onclick = () => perform(() => view(tab.dataset.view)); });
async function login() {
  await api('/api/status');
  sessionStorage.setItem('ipixel-key', model.key);
  $('key').value = '';
  setLogin(true);
  await view(location.pathname === '/setup' || location.hostname === '192.168.4.1' ? 'settings' : 'overview');
}
$('login-form').onsubmit = event => {
  event.preventDefault();
  model.key = $('key').value.trim();
  perform(login, event.submitter);
};
$('logout').onclick = logout;
if (model.key) perform(login);
)JS";
