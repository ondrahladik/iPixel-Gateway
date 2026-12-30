#pragma once
inline constexpr char WebStyle[] = R"CSS(
#weather-message{margin-left:auto;text-align:right}
:root{color-scheme:dark;--bg:#111719;--panel:#1a2225;--line:#354245;--text:#f1f5f2;--muted:#a7b9b7;--mint:#9aefcb;--ink:#172b23;--red:#ffc0b6;font:16px/1.5 system-ui,sans-serif}
*{box-sizing:border-box}[hidden]{display:none!important}
body{margin:0;background:var(--bg);color:var(--text)}
.top{height:67px;padding:0 max(5vw,16px);display:flex;align-items:center;justify-content:space-between;border-bottom:1px solid var(--line);background:#151c1e}
.brand,.top-actions,.actions,.heading,.row,.check{display:flex;align-items:center;gap:12px}
.brand{font-size:1.04rem;letter-spacing:.025em;white-space:nowrap}
.mark{width:24px;height:24px;display:inline-block;background:radial-gradient(circle,var(--mint) 1.6px,transparent 2.5px) 0 0/8px 8px}
main{width:min(1120px,92vw);margin:0 auto;padding:24px 0 70px}
nav{display:flex;overflow:auto;gap:6px;margin-bottom:32px;padding-bottom:8px;border-bottom:1px solid var(--line)}
nav button{white-space:nowrap;background:transparent;border-color:transparent;color:var(--muted)}
nav button[aria-current=page]{background:#243a32;color:var(--mint);border-color:#3b5f51}
h1,h2,p{margin:0}h1{font-size:clamp(1.7rem,4vw,2.4rem);line-height:1.15;letter-spacing:-.04em;margin-bottom:18px}
h2{font-size:1.09rem;letter-spacing:-.01em}p,.muted{color:var(--muted)}
.heading{justify-content:space-between;flex-wrap:wrap;margin-bottom:14px}.heading h1{margin:0}
.state{display:inline-flex;align-items:center;background:#25312f;border:1px solid #3c504b;color:var(--mint);padding:4px 10px;border-radius:20px;font-size:.81rem}
.card,.tiles>div{background:var(--panel);border:1px solid var(--line);border-radius:13px;padding:clamp(14px,3vw,24px)}
.matrix-card .heading p{font-size:.83rem;margin-top:3px}
.matrix{background:#080c0e;border:1px solid #303939;padding:clamp(6px,2.1vw,22px);border-radius:10px}
canvas{display:block;width:100%;height:auto;image-rendering:pixelated}
#frame-status{font-size:.84rem;margin-top:12px}
.tiles{margin:14px 0 0;display:grid;grid-template-columns:repeat(auto-fit,minmax(160px,1fr));gap:10px}
.tiles>div{padding:13px 15px;overflow-wrap:anywhere}
dt{font-size:.79rem;color:var(--muted)}dd{margin:2px 0;font-weight:650;font-variant-numeric:tabular-nums}
.split{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:15px;align-items:start}
.form,.stack,.login form,.rows{display:grid;gap:13px}.form-grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:12px}.wide{grid-column:1/-1}
#display-schedule-form .form-grid{grid-template-columns:repeat(2,minmax(0,1fr))}
.login{max-width:520px;margin:6vh auto 0}.login p{margin-bottom:20px}
label{display:grid;gap:4px;color:var(--muted);font-size:.87rem}
button,input,select{font:inherit;color:var(--text);background:#202b2e;border:1px solid #46585a;border-radius:7px;min-height:40px;padding:7px 11px}
input,select{width:100%;min-width:0}select{max-width:100%}.heading select,.actions select{width:auto}
input[type=color]{padding:4px;width:100%;height:43px}input[type=checkbox]{width:auto;min-height:0;accent-color:var(--mint)}
button{cursor:pointer;font-size:.9rem;font-weight:650}button:hover{border-color:var(--mint)}button:disabled{opacity:.5;cursor:default}
button,select{height:40px} .playlist-row .actions{align-items:flex-end} .playlist-row input[type=time]{height:40px;min-height:40px}
#brightness-form{align-items:flex-end} #brightness-form label{width:80px} #brightness-form input{height:40px}
.primary{color:var(--ink);background:var(--mint);border-color:var(--mint)}.quiet{background:transparent}.danger{color:var(--red)}
.icon-button{display:inline-grid;place-items:center;width:40px;height:40px;padding:8px;flex:none}
.icon-button svg{width:20px;height:20px;fill:none;stroke:currentColor;stroke-width:1.7;stroke-linecap:round;stroke-linejoin:round}
.actions{flex-wrap:wrap;gap:8px}.form>button,.login form>button{justify-self:start}
.row{justify-content:space-between;border-bottom:1px solid var(--line);padding:0 0 10px;flex-wrap:wrap}.row:last-child{border-bottom:0}
.row strong{overflow-wrap:anywhere}.row p{font-size:.82rem}.row input{width:88px}.row input[type=time]{width:132px}.details{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:7px;margin:0;overflow-wrap:anywhere}
#screen-list .row{align-items:flex-start} .screen-controls{display:grid;gap:8px;width:max-content;max-width:100%;margin-left:auto} .screen-main-actions{flex-wrap:nowrap} .time-actions{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:8px} .time-actions button{width:100%}
.playlist-name{display:flex;align-items:center;gap:10px;min-width:0}
.drag-handle{cursor:grab;touch-action:none;user-select:none;font-size:1.35rem;padding:4px 10px}
.dragging{opacity:.55}.drop-target{outline:2px solid var(--mint);outline-offset:3px}
#logs{margin:0;max-height:350px;overflow:auto;white-space:pre-wrap;overflow-wrap:anywhere;color:var(--muted)}
#diagnostic-fields{margin:0 0 15px}
#message{position:fixed;bottom:15px;right:4vw;max-width:92vw;background:#24453a;color:#ecfff6;padding:10px 16px;border:1px solid #51836e;border-radius:8px}
#message[data-error=true]{background:#452622;color:var(--red);border-color:#93594d}
:focus-visible{outline:2px solid var(--mint);outline-offset:3px}
.sr{position:absolute;width:1px;height:1px;overflow:hidden;clip-path:inset(50%)}
@media(max-width:730px){.split{grid-template-columns:1fr}nav{margin-bottom:22px}.tiles{grid-template-columns:repeat(2,minmax(0,1fr))}}
@media(max-width:390px){.top-actions .state{display:none}.form-grid{grid-template-columns:1fr}}
)CSS";
