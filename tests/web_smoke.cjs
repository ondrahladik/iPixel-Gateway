// Run with Node.js and Playwright installed. Uses actual firmware assets and a simulated API.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { chromium } = require('playwright');

function asset(file, marker) {
    const source = fs.readFileSync(path.join(__dirname, '../firmware', file + '.h'), 'utf8');
    return source.split('R"' + marker + '(')[1].split(')' + marker + '"')[0];
}

async function main() {
    const browser = await chromium.launch({
        executablePath: process.env.IPIXEL_BROWSER || undefined,
        headless: true
    });
    try {
        const page = await browser.newPage({ viewport: { width: 390, height: 844 } });
        const errors = [];
        page.on('pageerror', err => errors.push(err.message));
        const key = 'b'.repeat(32);
        const requests = [];
        const savedScreens = [{id: 1, name: 'Hodiny', type: 'clock', color: 0xff9f43, background: 0,
            scale: 0, speed: 16, align: 1, blink: false, scroll: false, autoScroll: true, text: ''}];
        let displaySchedule = {displaySchedule: false, displayOffFrom: 1320, displayOffTo: 420, scheduledOff: false};
        let playlist = { repeat: true, running: false, entries: [] };
        let settings = { hostname: 'ipixel-gateway', ntp: 'pool.ntp.org', tz: 'UTC0', brightness: 35,
            active: 1, debug: false, repairPixels: false };
        let notifications = {webhookEnabled: true, duration: 10, endMode: 'duration', passes: 1, singlePass: false, color: 16777215, background: 0,
            font: 'classic', speed: 16, align: 1, scroll: false, scale: 0, lowercase: true,
            autoScroll: true, nativeScroll: false, reverseScroll: false, pauseMs: 0, textEffect: 'none', effectColor: 43775};
        const frame = Buffer.alloc(4608);
        frame[0] = 255;
        const assets = {
            '/': ['text/html; charset=utf-8', asset('WebPage', 'WEB')],
            '/app.css': ['text/css; charset=utf-8', asset('WebStyle', 'CSS')],
            '/app.js': ['text/javascript; charset=utf-8', asset('WebScript', 'JS')]
        };
        const serverSource = fs.readFileSync(path.join(__dirname, '../firmware/WebServerManager.cpp'), 'utf8');
        const firmwareVersion = fs.readFileSync(path.join(__dirname, '../firmware/SystemManager.h'), 'utf8')
            .match(/version = "([0-9]+\.[0-9]+\.[0-9]+)"/)[1];
        const policy = serverSource.match(/"Content-Security-Policy", "([^"]+)"/)[1];
        await page.route('**/wxmet.cz/api/v1/stations', route => route.fulfill({
            headers: {'access-control-allow-origin': '*'}, json: [
                {uuid_prefix: '0565', city: 'Chornice', place: 'OUTDOOR'},
                {uuid_prefix: '0135', city: 'RadioCaffe', place: 'PLANNED'},
                {uuid_prefix: '1234', city: 'Uvnitř', place: 'INDOOR'}
            ]
        }));
        await page.route('http://ipixel-gateway.local/**', async route => {
            const req = route.request();
            const endpoint = new URL(req.url()).pathname;
            const method = req.method();
            const json = (result, status = 200) => route.fulfill({ json: result, status });
            if (assets[endpoint]) {
                const [contentType, body] = assets[endpoint];
                return route.fulfill({ contentType, body, headers: endpoint === '/' ? {'Content-Security-Policy': policy} : {} });
            }
            if (req.headers().authorization !== 'Bearer ' + key)
                return json({error: {code: 'unauthorized', message: 'Zadejte přístupový klíč.'}}, 401);
            requests.push([method, endpoint]);
            if (endpoint === '/api/status') return json({
                version: firmwareVersion, uptime: 100, freeHeap: 100000, minHeap: 80000, time: '14:35:08',
                ntpSynced: true, active: 1, activeName: 'Hodiny', wifi: {connected: true, ip: '192.168.1.12'},
            });
            if (endpoint === '/api/weather') return json({source: 'esp32', httpCode: 200, networkError: 0});
            if (endpoint === '/api/display') return json({
                ...displaySchedule, connected: true, ready: true, state: 'ready', width: 96, height: 16, scanning: false,
                confirmed: true, name: 'LED_BLE_1234', brightness: 35, power: true, desiredId: 2, confirmedId: 1,
                address: 'AA:BB:CC:DD:EE:FF', addressType: 0, pendingFrames: 1, firmware: '11.03', sent: 9, failed: 0,
                reconnects: 0, transferMs: 300, mtu: 247
            });
            if (endpoint === '/api/display/schedule' && method === 'POST') {
                const data = req.postDataJSON();
                assert.deepEqual(data, {enabled: true, from: 1380, to: 420});
                displaySchedule = {displaySchedule: data.enabled, displayOffFrom: data.from, displayOffTo: data.to, scheduledOff: false};
                return json({ok: true}, 202);
            }
            if (endpoint === '/api/ble/devices') return json({scanning: false, devices: []});
            if (endpoint.startsWith('/api/display/framebuffer'))
                return json({ id: endpoint.endsWith('confirmed') ? 1 : 2, data: frame.toString('base64') });
            if (endpoint === '/api/screens') {
                if (method === 'POST') {
                    const data = req.postDataJSON();
                    if (data.type === 'timer' || data.type === 'stopwatch') {
                        if (data.type === 'timer') {
                            assert.equal(data.timerFixed, false);
                            assert.equal(data.timerSeconds, 7200);
                        }
                        const id = data.type === 'timer' ? 6 : 7;
                        savedScreens.push({...data, id});
                        return json({id}, 201);
                    }
                    if (data.type === 'composite') {
                        assert.equal(data.scrollLevel, 2);
                        assert.equal(data.speed, 8);
                        assert.equal(data.station, '0565');
                        assert.equal(data.text, 'Běžící zpráva');
                        assert.equal(data.clockColor, 0x00ff00);
                        assert.equal(data.showLines, true);
                        assert.equal(data.lineColor, 0x123456);
                        assert.equal(data.nativeScroll, false);
                        assert.equal(data.scale, 1);
                        savedScreens.push({...data, id: 5});
                        return json({id: 5}, 201);
                    }
                    if (data.type === 'weather') {
                        assert.equal(data.station, '0565');
                        assert.deepEqual(data.valueColors, [0xff0000, 0x00ff00, 0x0000ff]);
                        assert.equal(data.lineColor, 0x123456);
                        assert.equal(data.showLines, false);
                        savedScreens.push({...data, id: 4});
                        return json({id: 4}, 201);
                    }
                    if (data.name === 'Vzkaz kopie') {
                        assert.equal(data.textEffect, 'gradient');
                        savedScreens.push({...data, id: 3});
                        return json({id: 3, ok: true}, 201);
                    }
                    assert.equal(data.text, 'Příliš žluťoučký kůň');
                    assert.equal(data.font, 'bold');
                    assert.equal(data.speed, 120);
                    assert.equal(data.nativeScroll, true);
                    assert.equal(data.background, 0);
                    assert.equal(data.lowercase, true);
                    assert.equal(data.textEffect, 'gradient');
                    assert.equal(data.reverseScroll, true);
                    savedScreens.push({...data, id: 2});
                    return json({id: 2, ok: true}, 201);
                }
                return json({active: 1, screens: savedScreens});
            }
            if (endpoint === '/api/timers/7' && method === 'POST') {
                assert.equal(req.postDataJSON().action, 'start');
                return json({running: true}, 202);
            }
            if (endpoint === '/api/screens/1' && method === 'PUT') {
                const data = req.postDataJSON();
                assert.equal(data.font, 'bitmap');
                assert.equal(data.colonColor, 0x00ff00);
                savedScreens[0] = {...data, id: 1};
                return json({ok: true});
            }
            if (endpoint === '/api/playlist') {
                if (method === 'PUT') {
                    playlist = {...req.postDataJSON(), running: false};
                    assert.deepEqual(playlist.entries, [{id: 2, seconds: 10}]);
                    if (playlist.mode === 'daily') {
                        assert.deepEqual(playlist.schedule, [{id: 2, minute: 435, endMinute: 480}]);
                        assert.equal(playlist.transition, 'wipe');
                        assert.equal(playlist.transitionMs, 800);
                        assert.equal(playlist.scheduleAutostart, undefined);
                    }
                    if (playlist.mode === 'combined')
                        assert.deepEqual(playlist.schedule, [{id: 2, minute: 435, endMinute: 465}]);
                    return json({ok: true});
                }
                return json(playlist);
            }
            if (endpoint === '/api/notifications/config') {
                if (method === 'PUT') {
                    const data = req.postDataJSON();
                    assert.equal(data.duration, 25);
                    assert.equal(data.endMode, 'passes');
                    assert.equal(data.passes, 1);
                    assert.equal(data.singlePass, true);
                    assert.equal(data.webhookEnabled, true);
                    assert.equal(data.scale, 2);
                    assert.equal(data.reverseScroll, true);
                    assert.equal(data.textEffect, 'gradient');
                    assert.equal(data.effectColor, 0x00ff00);
                    notifications = {...notifications, ...data};
                    return json({ok: true});
                }
                return json(notifications);
            }
            if (endpoint === '/api/notifications' && method === 'POST') {
                const data = req.postDataJSON();
                assert.equal(data.message, 'Zpráva');
                assert.equal(data.duration, 25);
                return json({ok: true}, 202);
            }
            if (endpoint === '/api/settings') {
                if (method === 'PUT') {
                    settings = req.postDataJSON();
                    assert.equal(settings.tz, 'CET-1CEST,M3.5.0/2,M10.5.0/3');
                    return json({ok: true});
                }
                return json(settings);
            }
            if (endpoint === '/api/system/backup') {
                if (method === 'PUT') assert.equal(req.postDataJSON().schema, 1);
                return json({schema: 1, ok: true});
            }
            if (endpoint === '/api/logs') return json({events: [{ms: 100, message: 'BLE displej připraven'}]});
            return json({error: {code: 'missing_mock', message: endpoint}}, 404);
        });

        await page.goto('http://ipixel-gateway.local/');
        await page.getByLabel('Přístupový klíč').fill(key);
        await page.getByRole('button', {name: 'Přihlásit', exact: true}).click();
        await page.getByText(firmwareVersion, {exact: true}).waitFor();
        await page.getByText('Požadovaný #2 · potvrzený #1').waitFor();
        await page.locator('#preview-mode').selectOption({label: 'Potvrzený snímek'});
        await page.getByText('Potvrzený snímek #1').waitFor();
        assert.equal(await page.locator('canvas').evaluate(canvas => canvas.getContext('2d').getImageData(0,0,1,1).data[0]), 255);

        await page.getByRole('button', {name: 'Displej', exact: true}).click();
        const schedule = page.locator('#display-schedule-form');
        await schedule.waitFor({state: 'visible'});
        const boxes = await schedule.locator('.form-grid > label').evaluateAll(labels => labels.map(label => { const r = label.getBoundingClientRect(); return {x: r.x, y: r.y, width: r.width}; }));
        assert(boxes[0].y < boxes[1].y && boxes[1].y === boxes[2].y && Math.abs(boxes[1].width - boxes[2].width) < 1, JSON.stringify(boxes));
        await schedule.locator('[name=enabled]').selectOption('true');
        await schedule.locator('[name=from]').fill('23:00');
        await schedule.locator('[name=to]').fill('07:00');
        await schedule.getByRole('button', {name: 'Uložit plán'}).click();
        await page.getByText('Plán vypnutí uložen.').waitFor();
        assert.equal(displaySchedule.displayOffFrom, 1380);
        await page.getByRole('button', {name: 'Obrazovky', exact: true}).click();
        const editIcon = page.getByRole('button', {name: 'Upravit', exact: true}).first();
        await editIcon.waitFor();
        assert.equal(await editIcon.locator('svg').count(), 1);
        assert.equal(await editIcon.textContent(), '');
        assert.equal(await editIcon.getAttribute('title'), 'Upravit');
        await page.getByRole('button', {name: 'Upravit', exact: true}).click();
        await page.locator('#screen-form [name=font]').selectOption('bitmap');
        await page.getByLabel('Stejná barva jako číslice').selectOption('false');
        await page.getByLabel('Barva dvojteček').fill('#00ff00');
        await Promise.all([
            page.waitForResponse(response => response.url().endsWith('/api/screens') && response.request().method() === 'GET'),
            page.getByRole('button', {name: 'Uložit obrazovku'}).click()
        ]);
        await page.getByRole('button', {name: 'Přidat obrazovku'}).click();
        await page.locator('#screen-form [name=font]').selectOption('bold');
        await page.locator('#screen-form [name=name]').fill('Vzkaz');
        await page.locator('#screen-form [name=text]').fill('Příliš žluťoučký kůň');
        await page.getByLabel('Rychlost (px/s, 0 = bez pohybu)').fill('120');
        const background = page.locator('#screen-form [name=background]');
        await background.fill('#123456');
        await page.locator('#screen-form [name=nativeScroll]').selectOption('true');
        assert(await background.isDisabled());
        assert.equal(await background.inputValue(), '#000000');
        await page.locator('#screen-form [name=nativeScroll]').selectOption('false');
        assert.equal(await background.inputValue(), '#123456');
        await page.locator('#screen-form [name=nativeScroll]').selectOption('true');
        await page.locator('#screen-form [name=singlePass]').selectOption('true');
        assert(!(await page.locator('#screen-form [name=nativeScroll]').isDisabled()));
        assert.equal(await page.locator('#screen-form [name=nativeScroll]').inputValue(), 'true');
        assert(await background.isDisabled());
        assert.equal(await background.inputValue(), '#000000');
        await page.locator('#screen-form [name=singlePass]').selectOption('false');
        await page.locator('#screen-form [name=nativeScroll]').selectOption('true');
        await page.locator('#screen-form [name=textEffect]').selectOption('gradient');
        await page.locator('#screen-form [name=effectColor]').fill('#00aaff');
        await page.locator('#screen-form [name=reverseScroll]').selectOption('right');
        await page.locator('#screen-form [name=pauseMs]').fill('500');
        assert(await page.locator('#pause-notice').isVisible());
        await page.locator('#screen-form [name=pauseMs]').fill('0');
        await page.getByRole('button', {name: 'Uložit obrazovku'}).click();
        await page.getByText('Obrazovka uložena.').waitFor();
        await page.locator('#screen-list .row').filter({hasText: 'Vzkaz'}).getByRole('button', {name: 'Kopírovat'}).click();
        await page.getByText('Kopie obrazovky vytvořena.').waitFor();

        await page.getByRole('button', {name: 'Sekvence', exact: true}).click();
        await page.locator('#playlist-add').selectOption({label: 'Vzkaz'});
        await page.getByRole('button', {name: 'Přidat do sekvence'}).click();
        await page.locator('#playlist-add').selectOption({label: 'Hodiny'});
        await page.getByRole('button', {name: 'Přidat do sekvence'}).click();
        const handles = page.locator('.drag-handle');
        await handles.first().scrollIntoViewIfNeeded();
        const a = await handles.first().boundingBox();
        const b = await handles.last().boundingBox();
        await page.mouse.move(a.x + a.width / 2, a.y + a.height / 2);
        await page.mouse.down();
        await page.mouse.move(b.x + b.width / 2, b.y + b.height / 2, {steps: 12});
        await page.mouse.up();
        assert.deepEqual(await page.locator('.playlist-name strong').allTextContents(), ['Hodiny', 'Vzkaz']);
        await page.locator('.playlist-row').first().getByRole('button', {name: 'Posunout dolů'}).click();
        assert.deepEqual(await page.locator('.playlist-name strong').allTextContents(), ['Vzkaz', 'Hodiny']);
        await page.locator('.playlist-row').last().getByRole('button', {name: 'Odebrat'}).click();
        await page.locator('#save-playlist').click();
        await page.getByText('Sekvence uložena.').waitFor();
        await page.getByLabel('Režim sekvence').selectOption('daily');
        await page.locator('#playlist-add').selectOption({label: 'Vzkaz'});
        await page.getByRole('button', {name: 'Přidat do sekvence'}).click();
        await page.getByLabel('Čas začátku').fill('07:15');
        await page.getByLabel('Čas konce').fill('08:00');
        await page.getByLabel('Přechod obrazovek').selectOption('wipe');
        await page.getByLabel('Délka přechodu (ms)').fill('800');
        await page.getByText('Brána si pamatuje spuštění sekvence', {exact: false}).waitFor();
        await Promise.all([
            page.waitForResponse(response => response.url().endsWith('/api/playlist') && response.request().method() === 'PUT'),
            page.locator('#save-playlist').click()
        ]);
        await page.waitForFunction(() => !document.getElementById('save-playlist').disabled);
        assert.equal(playlist.mode, 'daily');
        await page.getByLabel('Režim sekvence').selectOption('combined');
        await page.locator('#combined-list').selectOption('daily');
        await page.getByLabel('Čas konce').fill('07:45');
        await Promise.all([
            page.waitForResponse(response => response.url().endsWith('/api/playlist') && response.request().method() === 'PUT'),
            page.locator('#save-playlist').click()
        ]);
        assert.equal(playlist.mode, 'combined');

        await page.getByRole('button', {name: 'Nastavení', exact: true}).click();
        await page.locator('#settings-form [name=tz]').fill('CET-1CEST,M3.5.0/2,M10.5.0/3');
        await page.getByRole('button', {name: 'Uložit nastavení'}).click();
        await page.getByText('Nastavení uloženo.').waitFor();
        const download = page.waitForEvent('download');
        await page.locator('#backup-export').click();
        assert.equal((await download).suggestedFilename(), 'ipixel-gateway-backup.json');
        page.once('dialog', dialog => dialog.accept());
        await page.locator('#backup-file').setInputFiles({name: 'backup.json', mimeType: 'application/json',
            buffer: Buffer.from('{"schema":1}')});
        await page.locator('#backup-form button').click();
        await page.getByText('Konfigurace obnovena.').waitFor();

        await page.getByRole('button', {name: 'Notifikace', exact: true}).click();
        await page.locator('#notification-config [name=duration]').fill('25');
        await page.locator('#notification-config [name=endMode]').selectOption('passes');
        await page.locator('#notification-config [name=passes]').fill('3');
        await page.locator('#notification-config [name=scale]').selectOption('2');
        await page.locator('#notification-config [name=reverseScroll]').selectOption('true');
        await page.locator('#notification-config [name=textEffect]').selectOption('gradient');
        await page.locator('#notification-config [name=effectColor]').fill('#00ff00');
        await page.locator('#notification-config [name=nativeScroll]').selectOption('true');
        assert(await page.locator('#notification-config [name=background]').isDisabled());
        await page.locator('#notification-config [name=singlePass]').selectOption('true');
        assert.equal(await page.locator('#notification-config [name=passes]').inputValue(), '1');
        assert(await page.locator('#notification-config [name=passes]').isDisabled());
        await page.locator('#notification-config button').click();
        await page.getByText('Nastavení notifikací uloženo.').waitFor();
        await page.locator('#notification-message').fill('Zpráva');
        await page.locator('#notification-json').click();
        await page.locator('#notification-test button.primary').click();
        await page.getByText('Zpráva odeslána.').waitFor();

        await page.getByRole('button', {name: 'Diagnostika', exact: true}).click();
        await page.getByText('BLE displej připraven', {exact: false}).waitFor();
        await page.getByRole('button', {name: 'Obrazovky', exact: true}).click();
        await page.getByRole('button', {name: 'Přidat obrazovku'}).click();
        await page.locator('#screen-form [name=type]').selectOption('weather');
        await page.locator('#weather-stations option[value="0565"]').waitFor({state: 'attached'});
        assert.equal(await page.locator('#weather-stations option').count(), 3);
        assert.match(await page.locator('#weather-stations option[value="1234"]').textContent(), /uvnitř/);
        assert.equal(await page.locator('#weather-stations option[value="0135"]').count(), 0);
        const messageRight = await page.locator('#weather-message').evaluate(el => el.getBoundingClientRect().right);
        const rowRight = await page.locator('#weather-message').evaluate(el => el.parentElement.getBoundingClientRect().right);
        assert(Math.abs(messageRight - rowRight) < 2);
        await page.locator('#weather-stations').selectOption('0565');
        await page.locator('#screen-form [name=name]').fill('Počasí');
        await page.locator('#value-mode').selectOption('each');
        await page.locator('#value-0').fill('#ff0000');
        await page.locator('#value-1').fill('#00ff00');
        await page.locator('#value-2').fill('#0000ff');
        await page.locator('#line-color').fill('#123456');
        await page.locator('#weather-lines').selectOption('false');
        assert(await page.locator('#line-color').isDisabled());
        await page.getByRole('button', {name: 'Uložit obrazovku'}).click();
        await page.getByText('Obrazovka uložena.').waitFor();
        await page.getByRole('button', {name: 'Přidat obrazovku'}).click();
        await page.locator('#screen-form [name=type]').selectOption('composite');
        assert(await page.locator('#text-native-field').isHidden());
        assert(await page.locator('#text-scale-field').isHidden());
        assert(await page.locator('#weather-options').isVisible());
        await page.locator('#weather-stations').selectOption('0565');
        await page.locator('#screen-form [name=name]').fill('Kombinace');
        await page.locator('#screen-form [name=text]').fill('Běžící zpráva');
        await page.locator('#screen-form [name=clockColor]').fill('#00ff00');
        await page.locator('#screen-form [name=compositeLine]').selectOption('true');
        await page.locator('#screen-form [name=compositeLineColor]').fill('#123456');
        await page.locator('#screen-form [name=scroll]').selectOption('true');
        await page.locator('#screen-form [name=scrollLevel]').selectOption('2');
        await page.getByRole('button', {name: 'Uložit obrazovku'}).click();
        await page.getByText('Obrazovka uložena.').waitFor();
        await page.getByRole('button', {name: 'Přidat obrazovku'}).click();
        await page.locator('#screen-form [name=type]').selectOption('timer');
        await page.locator('#screen-form [name=name]').fill('Odpočet');
        await page.locator('#timer-duration-minutes').fill('120');
        assert.equal(await page.locator('#timer-duration-time').inputValue(), '02:00:00');
        await page.locator('#screen-form [name=timerFixed]').selectOption('true');
        await page.locator('#timer-target-date').fill('2027-01-01');
        assert(await page.locator('#timer-target-date').isVisible());
        await page.locator('#screen-form [name=timerFixed]').selectOption('false');
        await page.locator('#timer-duration-time').fill('99:59:59');
        assert.equal(await page.locator('#timer-duration-minutes').inputValue(), '5999');
        await page.locator('#timer-duration-minutes').fill('120');
        await page.getByRole('button', {name: 'Uložit obrazovku'}).click();
        await page.getByText('Obrazovka uložena.').waitFor();
        await page.getByRole('button', {name: 'Přidat obrazovku'}).click();
        await page.locator('#screen-form [name=type]').selectOption('stopwatch');
        await page.locator('#screen-form [name=name]').fill('Měření');
        await page.getByRole('button', {name: 'Uložit obrazovku'}).click();
        const watchRow = page.locator('#screen-list .row').filter({hasText: 'Měření'});
        await watchRow.locator('.time-actions').waitFor();
        const mainBox = await watchRow.locator('.screen-main-actions').boundingBox();
        const timeBox = await watchRow.locator('.time-actions').boundingBox();
        assert(Math.abs(mainBox.x - timeBox.x) < 1 && Math.abs(mainBox.width - timeBox.width) < 1 && timeBox.y > mainBox.y);
        await page.getByRole('button', {name: 'Start · Měření'}).click();
        assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth));
        assert(requests.some(([method, endpoint]) => method === 'POST' && endpoint === '/api/screens'));
        assert.deepEqual(errors, []);
        console.log('Offline web, 390 px: přihlášení, náhledy, text, playlist, nastavení a log prošly.');
    } finally { await browser.close(); }
}

main().catch(error => { console.error(error); process.exitCode = 1; });
