// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 madrobotnet
// The web page (a home view and the settings), kept in the program itself so one upload is all the board needs.
// Texts are in English and Korean; the page picks by the browser's language and has a switch.
#ifndef WEB_PAGE_H
#define WEB_PAGE_H
#include <pgmspace.h>

static const char WEB_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>FumeTower</title>
<link rel="icon" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 512 512'%3E%3Crect width='512' height='512' rx='116' fill='%23B4CF6A'/%3E%3Cg transform='translate(76 76) scale(3.75)'%3E%3Cpath d='M31 70L24.5 89M65 70L71.5 89' fill='none' stroke='%231A2407' stroke-width='6' stroke-linecap='round'/%3E%3Cpath fill='%231A2407' d='M42 4H54A2 2 0 0 1 56 6V11C56 23 63 29 71.5 31.5A2.2 2.2 0 0 1 73 33.6V40H23V33.6A2.2 2.2 0 0 1 24.5 31.5C33 29 40 23 40 11V6A2 2 0 0 1 42 4Z'/%3E%3Cpath fill='%23FBFDF4' fill-rule='evenodd' d='M23 44H73V72A3.5 3.5 0 0 1 69.5 75.5H26.5A3.5 3.5 0 0 1 23 72ZM39 53A3 3 0 0 0 39 59H57A3 3 0 0 0 57 53Z'/%3E%3C/g%3E%3C/svg%3E">
<style>
/* Nested corners share a centre: a control inside a card gets the card's radius less the padding, and never less
   than half of it (--ri). A control outside a card keeps its own radius (--own). */
:root{color-scheme:dark;accent-color:#b4cf6a;--r:20px;--p:18px;--own:12px;--ri:max(calc(var(--r) - var(--p)),calc(var(--r)/2));--bg:#0b0d0e;--tile:#161a1d;--ctl:#232a2e;--tx:#eef2f3;--mu:#a3aeb4;--mint:#b4cf6a;--on:#1a2407;--amber:#ff9a4d}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--tx);font:16px/1.5 system-ui,-apple-system,"Segoe UI",sans-serif}
[hidden]{display:none!important}main{max-width:720px;margin:0 auto;padding:16px}h1{font-size:22px;margin:8px 0 16px;display:flex;justify-content:space-between;align-items:center}
#lang{flex:none;font-size:15px;font-weight:400;padding:9px 14px}.brand{display:flex;align-items:center;gap:8px}.brand svg{width:40px;height:40px}
section{background:var(--tile);border-radius:var(--r);padding:var(--p);margin:0 0 14px}h2{font-size:17px;margin:0 0 12px}
label{display:block;color:var(--mu);font-size:14px;margin:10px 0 4px}
input,select{width:100%;background:var(--ctl);color:var(--tx);border:0;border-radius:var(--own);padding:12px;font:inherit}
button{background:var(--ctl);color:var(--tx);border:0;border-radius:var(--own);padding:12px 16px;font:inherit;cursor:pointer}
section :is(input,select,button),details :is(input,select,button),dialog :is(input,select,button){border-radius:var(--ri)}
button.go{background:var(--mint);color:var(--on);font-weight:600}button.warn{color:var(--amber)}
.row{display:flex;gap:10px;flex-wrap:wrap;margin-top:12px}.row>*{flex:1}
.kv{display:grid;grid-template-columns:auto 1fr;gap:4px 14px}.kv dt{color:var(--mu)}.kv dd{margin:0;text-align:right}
.dot{display:inline-block;width:10px;height:10px;border-radius:50%;background:var(--mu);margin-right:6px}.dot.ok{background:var(--mint)}.dot.bad{background:var(--amber)}
.alert{color:var(--amber);font-weight:600}.kv dt[hidden],.kv dd[hidden]{display:none}
.hint{color:var(--mu);font-size:14px;margin:8px 0 0}.list button{display:block;width:100%;text-align:left;margin-top:8px}
.chk{display:flex;gap:10px;align-items:center;margin-top:12px}.chk input{flex:none;width:22px;height:22px}
.tabs{display:flex;gap:8px;margin:0 0 14px}.tabs button{flex:1}.tabs button.on{background:var(--mint);color:var(--on);font-weight:600}
.hero{text-align:center}.hero .chk,.hero .hint{text-align:left}.big{font-size:72px;font-weight:700;line-height:1.1;margin:6px 0}.big small{font-size:26px;color:var(--mu);font-weight:400}
.sub{color:var(--mu);margin:0}.line{display:flex;justify-content:space-between;gap:12px;align-items:center}
input[type=range]{padding:0;height:40px;background:none;accent-color:var(--mint)}#mp_out{min-width:60px;text-align:right}
.bar{height:12px;border-radius:6px;background:var(--ctl);overflow:hidden;margin:10px 0 6px}.bar i{display:block;height:100%;width:0;background:var(--mint)}.bar.low i{background:var(--amber)}
details{background:var(--tile);border-radius:var(--r);margin:0 0 14px}summary{padding:var(--p);font-size:17px;font-weight:600;cursor:pointer;list-style:none;display:flex;justify-content:space-between}
summary::-webkit-details-marker{display:none}summary::after{content:"+";color:var(--mu)}details[open]>summary::after{content:"\2013"}details>div{padding:0 var(--p) var(--p)}
dialog{background:var(--tile);color:var(--tx);border:0;border-radius:var(--r);padding:var(--p);width:min(92vw,440px)}dialog::backdrop{background:rgba(0,0,0,.65)}.line button{flex:none}.line input[type=number]{text-align:center}
@media(min-width:900px){main{max-width:1080px}.grid{display:grid;grid-template-columns:1fr 1fr;gap:0 14px;align-items:stretch}.big{font-size:96px}
.hero{display:flex;flex-direction:column;justify-content:center}.wide{grid-column:1/3}#v_set summary{pointer-events:none}#v_set summary::after{content:none}}
#msg{position:fixed;left:50%;bottom:18px;transform:translateX(-50%);background:var(--mint);color:var(--on);padding:10px 18px;border-radius:var(--own);display:none}
</style></head><body><main>
<h1><span class="brand"><svg viewBox="0 0 96 96" aria-hidden="true"><path d="M31 70L24.5 89M65 70L71.5 89" fill="none" stroke="#eef2f3" stroke-width="6" stroke-linecap="round"/><path fill="#eef2f3" d="M42 4H54A2 2 0 0 1 56 6V11C56 23 63 29 71.5 31.5A2.2 2.2 0 0 1 73 33.6V40H23V33.6A2.2 2.2 0 0 1 24.5 31.5C33 29 40 23 40 11V6A2 2 0 0 1 42 4Z"/><path fill="#b4cf6a" fill-rule="evenodd" d="M23 44H73V72A3.5 3.5 0 0 1 69.5 75.5H26.5A3.5 3.5 0 0 1 23 72ZM39 53A3 3 0 0 0 39 59H57A3 3 0 0 0 57 53Z"/></svg>FumeTower</span><button id="lang"></button></h1>

<section id="login" hidden><h2 data-t="login"></h2>
<form onsubmit="login();return false">
<label data-t="pw"></label><input id="pw" type="password" autocomplete="current-password" autocapitalize="none" spellcheck="false" maxlength="63">
<div class="row"><button class="go" data-t="enter"></button></div></form>
<p class="hint" data-t="login_hint"></p><p class="hint" id="login_msg"></p></section>

<div id="app" hidden>
<div class="tabs"><button id="t_home" data-t="home" onclick="tab('home')"></button><button id="t_set" data-t="settings" onclick="tab('set')"></button></div>

<div id="v_home"><div class="grid">
<section class="hero"><h2 data-t="fan"></h2>
<p class="alert" id="f_stall" data-t="stalled" hidden></p>
<div class="big"><span id="f_pct">&ndash;</span><small> %</small></div>
<p class="sub"><span id="f_rpm"></span><span id="f_why"></span></p>
<div class="chk"><input type="checkbox" id="manual" onchange="setManual()"><span data-t="manual"></span></div>
<div class="line"><input id="manual_pct" type="range" min="0" max="100" step="5" oninput="$('mp_out').textContent=this.value+' %'" onchange="setManual()"><output id="mp_out"></output></div>
<p class="hint" data-t="manual_hint"></p></section>

<div>
<section><h2 data-t="printer"></h2>
<div class="line"><span><span class="dot" id="p_dot"></span><span id="p_name"></span></span><span id="p_state"></span></div>
<div id="p_job" hidden><div class="bar"><i id="p_bar"></i></div><div class="line sub"><span id="p_prog"></span><span id="p_left"></span></div></div>
<div class="line" style="margin-top:8px"><span class="sub" data-t="exhaust"></span><span id="p_exh"></span></div></section>

<section><h2 data-t="filter"></h2>
<div class="line"><span id="c_run"></span><span class="sub" id="c_left"></span></div>
<div class="bar" id="c_box"><i id="c_bar"></i></div>
<p class="alert" id="c_due" data-t="replace_now" hidden></p>
<div class="row"><button id="c_done" data-t="replaced" onclick="openP('c_swap')"></button><button data-t="limit_edit" onclick="openP('c_edit')"></button></div>
</section>
</div>
</div>
<p class="hint" id="w_state" style="text-align:center"></p>
<dialog id="c_swap"><h2 data-t="replaced"></h2><p data-t="swap_q"></p>
<div class="chk"><input type="checkbox" id="c_keep"><span id="c_keep_t"></span></div>
<div class="row"><button class="go" data-t="replaced" onclick="replaced()"></button><button data-t="cancel" onclick="openP('')"></button></div></dialog>
<dialog id="c_edit"><h2 data-t="limit_edit"></h2><label data-t="limit"></label>
<div class="line"><button onclick="lim(-10)">&minus;10</button><input id="limit_hours" type="number" min="10" max="500" step="10"><button onclick="lim(10)">+10</button></div>
<div class="row"><button id="c_now" onclick="lim(0)"></button></div>
<p class="hint" data-t="limit_hint"></p>
<div class="row"><button class="go" data-t="save" onclick="saveFilter()"></button><button data-t="cancel" onclick="openP('')"></button></div></dialog>
</div>

<div id="v_set" class="grid" hidden>
<details open><summary data-t="auto"></summary><div>
<label data-t="base_pct"></label><input id="base_pct" type="number" min="0" max="100">
<label data-t="quiet_max_pct"></label><input id="quiet_max_pct" type="number" min="0" max="100">
<label data-t="purge_min"></label><input id="purge_min" type="number" min="0" max="120">
<div class="chk"><input type="checkbox" id="stall_watch"><span data-t="watch"></span></div>
<label data-t="pwm"></label><select id="pwm_pin" onchange="pins()"><option value="17">GPIO17 (P4)</option><option value="11">GPIO11 (P2)</option><option value="12">GPIO12 (P2)</option><option value="13">GPIO13 (P2)</option></select>
<label data-t="tach"></label><select id="tach_pin" onchange="pins()"><option value="18">GPIO18 (P4)</option><option value="11">GPIO11 (P2)</option><option value="12">GPIO12 (P2)</option><option value="13">GPIO13 (P2)</option><option value="-1" data-t="tach_none"></option></select>
<div class="row"><button class="go" data-t="save" onclick="saveFan()"></button></div>
<p class="hint" data-t="fan_hint"></p><p class="hint" data-t="watch_hint"></p><p class="hint" data-t="pins_hint"></p></div></details>

<details open><summary data-t="printer"></summary><div>
<div class="row"><button data-t="find" onclick="find()"></button></div><div class="list" id="found"></div>
<label data-t="p_host"></label><input id="printer_host" autocomplete="off" autocapitalize="none" spellcheck="false">
<label data-t="p_serial"></label><input id="printer_serial" autocomplete="off" autocapitalize="characters">
<label data-t="p_code"></label><input id="access_code" autocomplete="off" autocapitalize="none" spellcheck="false">
<label data-t="p_name"></label><input id="printer_name" autocomplete="off">
<div class="chk"><input type="checkbox" id="verify_cert" checked onchange="verifyWarn()"><span data-t="verify"></span></div>
<p class="hint" id="verify_off" data-t="verify_off" style="color:var(--amber)" hidden></p>
<div class="row"><button class="go" data-t="save" onclick="savePrinter()"></button><button class="warn" data-t="forget" onclick="forget()"></button></div>
<p class="hint" data-t="p_hint"></p><p class="hint" id="p_diag"></p></div></details>

<details><summary>Wi-Fi</summary><div>
<label data-t="ssid"></label><input id="wifi_ssid" autocomplete="off">
<label data-t="pass"></label><input id="wifi_pass" type="password" autocomplete="new-password">
<div class="chk"><input type="checkbox" id="wifi_open"><span data-t="open_net"></span></div>
<div class="row"><button class="go" data-t="save_restart" onclick="saveWifi()"></button></div>
<p class="hint" data-t="w_hint"></p></div></details>

<details><summary data-t="pw_title"></summary><div>
<form onsubmit="changePw();return false">
<label data-t="pw_cur"></label><input id="pw_cur" type="password" autocomplete="current-password" autocapitalize="none" spellcheck="false" maxlength="63">
<label data-t="pw_new"></label><input id="pw_new" type="password" autocomplete="new-password" maxlength="63">
<label data-t="pw_new2"></label><input id="pw_new2" type="password" autocomplete="new-password" maxlength="63">
<div class="row"><button class="go" data-t="pw_change"></button></div></form>
<p class="hint" id="pw_hint"></p></div></details>

<details class="wide" id="u_card"><summary data-t="up"></summary><div><p id="ver" style="margin:0"></p>
<p class="hint" id="u_state"></p>
<div class="chk"><input type="checkbox" id="update_look" onchange="save({update_look:this.checked?1:0},['update_look'])"><span data-t="up_daily"></span></div>
<div class="row"><button id="u_look" data-t="up_look" onclick="lookNow()"></button></div>
<label data-t="up_file"></label><input type="file" id="u_file" accept=".bin">
<div class="bar" id="u_box" hidden><i id="u_bar"></i></div>
<div class="row"><button id="u_send" data-t="up_send" onclick="sendFile()"></button></div>
<p class="hint"><span data-t="up_hint"></span><span id="u_board"></span></p></div></details>

<details class="wide"><summary data-t="device"></summary><div>
<div class="row"><button data-t="restart" onclick="post('/api/restart').then(()=>say(T.restarting))"></button>
<button class="warn" data-t="erase" onclick="erase()"></button></div>
<div class="row" id="out_row"><button data-t="logout" onclick="logout()"></button></div></div></details>
</div>
</div>
</main><div id="msg"></div>
<script>
const TX={en:{home:"Home",settings:"Settings",auto:"Automatic speed",manual_hint:"While this is on, the fan keeps this speed and the automatic rules wait.",left:"left",used:"used",min:"min",sp:" ",replace_now:"Time to replace the carbon.",limit_edit:"Change the limit",cancel:"Cancel",swap_q:"With new carbon in the drawer, the time left starts again from the full limit.",keep:"I replaced it because the air started to smell. Remind me at {n} h from now on",now_btn:"Use the run time so far ({n} h)",limit_hint:"200 hours is a starting value, not a measured one. When the air from the outlet starts to smell, set the limit to the run time at that moment. 10 to 500 hours.",status:"Now",printer:"Printer",exhaust:"Printer's exhaust fan",fan:"Fan",why:"Why",filter:"Carbon",manual:"Manual speed",
manual_pct:"Manual speed (%)",base_pct:"Speed while printing (%)",quiet_max_pct:"Highest automatic speed (%)",purge_min:"Keep running after a print (minutes)",
save:"Save",fan_hint:"In automatic mode the fan follows the printer's exhaust fan between the two speeds above.",
warn:"Warning",stalled:"The fan is not turning. Check the fan and its cable.",watch:"Warn when the fan is driven but does not turn",pwm:"Speed wire (fan pin 4) is on",pins_hint:"P4 takes both wires with one plug and is the layout to use. The P2 pins are for a build without the P4 cable: they work only with no card in the slot, P2 has no ground pin (ground comes through the USB-C lead), and pin 1 of P2 must stay empty. The P2 pins have not been tried on a board.",tach:"Tachometer wire (fan pin 3) is on",tach_none:"not connected",
watch_hint:"The warning needs the fan's third wire. It shows after the fan has been driven at 10 % or more for 5 seconds and no pulse has come for 3 seconds, and goes away when the fan turns again. Changing the pin restarts the tower.",find:"Look for printers",
p_host:"Printer address (IP)",p_serial:"Serial number",p_code:"Access code (leave empty to keep the saved one)",code_needed:"Saved. Enter the access code again: it is not kept when the address, the serial number or the check changes.",open_net:"This network has no password",need_ssid:"Enter the network name",wait:"Still loading, try again in a moment",p_name:"Name shown on the screen",
verify:"Check that the device is a Bambu printer with this serial number",verify_off:"With the check off, any device on your network that answers at that address is sent the access code. Leave it on unless the connection fails with a printer you are sure of.",sure_verify_off:"Switch the check off? The access code could then be sent to a device that only poses as your printer.",forget:"Forget printer",
p_hint:"The access code is on the printer's screen under LAN settings. It stays on this device and is sent only to the printer. If you change the address or the serial number, or switch the check off, enter the code again.",
limit:"Replace the carbon after (hours of fan run time)",replaced:"Carbon replaced",ssid:"Network name",pass:"Password (leave empty to keep the saved one; a new network name needs it again)",
save_restart:"Save and restart",w_hint:"After a restart, open this page at the tower's new address (shown on its screen).",device:"Device",restart:"Restart",
erase:"Erase all settings",saved:"Saved",restarting:"Restarting…",none:"No printers heard yet. They announce themselves every few seconds; try again.",
sure_replaced:"Set the run time back to zero?",sure_forget:"Forget the saved printer?",sure_erase:"Erase every setting and the run time?",
connected:"connected",set:"set",not_set:"not set",h:"h",of:"of",no_report:"not reported",
pst:{IDLE:"idle",PREPARE:"preparing",SLICING:"slicing",RUNNING:"printing",PAUSE:"paused",FINISH:"idle (last print finished)",FAILED:"idle (last print stopped or failed)"},
err:{ok:"connecting",not_tried:"not set",unreachable:"no answer at that address",certificate:"not a Bambu printer with this serial (certificate check failed)",access_code:"wrong access code",mqtt:"refused by the printer",silent:"connected but silent"},
login:"Log in",pw:"Password",enter:"Log in",logout:"Log out",
login_hint:"The password is on the tower's screen: Setup, then the Wi-Fi tile.",bad_pw:"Wrong password",
locked:"Too many wrong tries. Wait {s} seconds.",pw_title:"Password for this page",pw_cur:"Current password",pw_new:"New password (8 characters or more)",
pw_new2:"New password again",pw_change:"Change password",pw_short:"The new password needs 8 characters or more",pw_differ:"The two new passwords differ",
pw_changed:"Password changed. Other browsers were logged out.",
pw_dev:"Now in use: the password the tower made, shown on its screen. If you forget your own, the screen can make a new one.",
pw_own:"Now in use: a password you chose. If you forget it, make a new one on the tower's screen (Setup, Wi-Fi tile).",
up:"Firmware",up_daily:"Look for a new version on GitHub once a day and ask on the tower's screen",up_look:"Look now",up_looking:"Looking…",
up_none:"This is the newest version.",up_new:"Version {v} is out. Answer the question on the tower's screen to install it.",up_new_put:"Version {v} is out. Press \"Look now\" and the tower's screen asks again.",up_unread:"GitHub was not asked yet.",
up_file:"Install from a file",up_send:"Send the file",up_hint:"For firmware that is not on GitHub. Use the file whose name ends in -update.bin and has the name of this board in it: ",
up_pick:"Choose a file first",up_wait:"The file has arrived. Tap Install on the tower's screen.",up_wait_print:"The tower's screen asks as soon as the print is over.",up_loading:"Installing… {p} %",up_installed:"Installed. The tower is restarting.",
up_back:"Version {v} did not start properly here, and the tower went back to this one.",up_trial:"This version is new and still being checked. Leave the tower on for two minutes.",
up_err:{not_firmware:"This file is not an update for the tower.",other_board:"This firmware is for another board.",size:"The file is empty or too large.",damaged:"The file did not arrive in one piece. Send it again.",
no_answer:"GitHub could not be reached. Check the tower's internet connection.",flash:"The firmware could not be stored.",busy:"Another update is under way.",printing:"Not during a print, and not while the air is still being cleared after one.",
on_trial:"The last update is still being checked. Try again in two minutes.",broke:"The connection broke off. The tower stays on its present version."},
pw_ap:"You are on the tower's setup network, so no login was asked. ",
why_:{idle:"waiting for a print",manual:"set by hand",printing:"printing",tracking:"following the printer's exhaust fan",purge:"clearing the air after a print",hold:"lost the printer during a print; running on for the time the print had left",no_printer:"no printer saved"}},
ko:{home:"홈",settings:"설정",auto:"자동 속도",manual_hint:"켜 두면 자동 규칙 대신 이 속도로 계속 돌아요.",left:"남음",used:"사용",min:"분",sp:"",replace_now:"활성탄을 교체할 때예요.",limit_edit:"기준 바꾸기",cancel:"취소",swap_q:"새 활성탄을 넣었으면 남은 시간을 처음부터 다시 세요.",keep:"냄새가 나서 갈았어요. 다음부터 {n}시간에 알려 주세요",now_btn:"지금까지 쓴 시간으로 맞추기 ({n}시간)",limit_hint:"200시간은 측정한 값이 아니라 시작값이에요. 배출구 공기에서 냄새가 나기 시작하면 그때의 사용 시간을 기준으로 맞추세요. 10~500시간.",status:"지금",printer:"프린터",exhaust:"프린터 배기팬",fan:"팬",why:"이유",filter:"활성탄",manual:"수동 속도로 돌리기",
manual_pct:"수동 속도 (%)",base_pct:"출력 중 속도 (%)",quiet_max_pct:"자동 모드 최고 속도 (%)",purge_min:"출력이 끝난 뒤 더 돌리는 시간 (분)",
save:"저장",fan_hint:"자동 모드에서는 프린터 배기팬에 맞춰 위 두 속도 사이에서 돌아요.",
warn:"경고",stalled:"팬이 돌지 않아요. 팬과 선을 확인하세요.",watch:"팬을 돌렸는데 안 돌면 경고하기",pwm:"속도 선(팬 4번 핀)을 꽂은 곳",pins_hint:"P4는 플러그 하나로 두 선을 다 받아요. 기본은 P4예요. P2 핀은 P4 케이블이 없을 때 쓰는 자리예요. 카드 슬롯이 비어 있어야 하고, P2에는 GND 핀이 없어서 접지는 USB-C 선으로만 이어져요. P2의 1번 핀은 꼭 비워 두세요. P2 핀은 실제 보드에서 시험하지 못했어요.",tach:"회전수 선(팬 3번 핀)을 꽂은 곳",tach_none:"연결 안 함",
watch_hint:"경고에는 팬의 3번 선이 필요해요. 팬을 10% 이상으로 5초 넘게 돌렸는데 3초 동안 신호가 없으면 뜨고, 팬이 다시 돌면 사라져요. 핀을 바꾸면 타워가 다시 시작돼요.",find:"프린터 찾기",
p_host:"프린터 주소 (IP)",p_serial:"시리얼 번호",p_code:"액세스 코드 (비워 두면 저장된 값 유지)",code_needed:"저장했어요. 액세스 코드를 다시 넣어 주세요. 주소나 시리얼, 확인 설정이 바뀌면 저장된 코드를 지워요.",open_net:"비밀번호가 없는 네트워크",need_ssid:"네트워크 이름을 넣어 주세요",wait:"아직 불러오는 중이에요. 잠시 뒤에 다시 눌러 주세요",p_name:"화면에 표시할 이름",
verify:"이 시리얼 번호의 Bambu 프린터가 맞는지 확인",verify_off:"확인을 끄면 그 주소에서 응답하는 아무 기기에나 액세스 코드가 전송돼요. 확실한 프린터인데 연결이 안 될 때만 끄세요.",sure_verify_off:"확인을 끌까요? 프린터인 척하는 기기에 액세스 코드가 전송될 수 있어요.",forget:"프린터 지우기",
p_hint:"액세스 코드는 프린터 화면의 LAN 설정에 있어요. 이 기기에만 저장되고 프린터에만 전송돼요. 주소나 시리얼을 바꾸거나 확인을 끄면 코드를 다시 넣어야 해요.",
limit:"활성탄 교체 기준 (팬이 돈 시간)",replaced:"활성탄 교체 완료",ssid:"네트워크 이름",pass:"비밀번호 (비워 두면 저장된 값 유지, 이름을 바꾸면 다시 넣어야 해요)",
save_restart:"저장하고 다시 시작",w_hint:"다시 시작한 뒤에는 타워 화면에 나오는 새 주소로 이 페이지를 여세요.",device:"기기",restart:"다시 시작",
erase:"모든 설정 지우기",saved:"저장했어요",restarting:"다시 시작하는 중…",none:"아직 들리는 프린터가 없어요. 몇 초마다 신호를 보내니 다시 눌러 보세요.",
sure_replaced:"사용 시간을 0으로 되돌릴까요?",sure_forget:"저장된 프린터를 지울까요?",sure_erase:"모든 설정과 사용 시간을 지울까요?",
connected:"연결됨",set:"설정됨",not_set:"설정 안 됨",h:"시간",of:"/",no_report:"값 없음",
pst:{IDLE:"대기",PREPARE:"준비 중",SLICING:"슬라이스 중",RUNNING:"출력 중",PAUSE:"일시정지",FINISH:"대기 (지난 출력 완료)",FAILED:"대기 (지난 출력 중단·실패)"},
err:{ok:"연결 중",not_tried:"설정 안 됨",unreachable:"그 주소에서 응답이 없어요",certificate:"이 시리얼의 Bambu 프린터가 아니에요 (인증서 확인 실패)",access_code:"액세스 코드가 틀려요",mqtt:"프린터가 거절했어요",silent:"연결됐지만 보고가 없어요"},
login:"로그인",pw:"비밀번호",enter:"들어가기",logout:"로그아웃",
login_hint:"비밀번호는 타워 화면에 있어요. 설정에서 Wi-Fi 칸을 누르세요.",bad_pw:"비밀번호가 틀려요",
locked:"여러 번 틀렸어요. {s}초 뒤에 다시 해 보세요.",pw_title:"이 페이지의 비밀번호",pw_cur:"지금 비밀번호",pw_new:"새 비밀번호 (8자 이상)",
pw_new2:"새 비밀번호 한 번 더",pw_change:"비밀번호 바꾸기",pw_short:"새 비밀번호는 8자 이상이어야 해요",pw_differ:"새 비밀번호 두 개가 서로 달라요",
pw_changed:"비밀번호를 바꿨어요. 다른 브라우저는 로그아웃됐어요.",
pw_dev:"지금은 타워가 만든 비밀번호를 쓰고 있어요. 타워 화면에 나와요. 직접 정한 비밀번호를 잊으면 화면에서 새로 만들 수 있어요.",
pw_own:"지금은 직접 정한 비밀번호를 쓰고 있어요. 잊으면 타워 화면(설정의 Wi-Fi 칸)에서 새로 만드세요.",
up:"펌웨어",up_daily:"하루에 한 번 GitHub에서 새 버전을 확인하고 타워 화면에서 물어보기",up_look:"지금 확인",up_looking:"확인하는 중…",
up_none:"지금이 최신 버전이에요.",up_new:"새 버전이 나왔어요: {v}. 타워 화면의 물음에 답하면 설치돼요.",up_new_put:"새 버전이 나왔어요: {v}. \"지금 확인\"을 누르면 타워 화면에서 다시 물어봐요.",up_unread:"아직 GitHub를 확인하지 않았어요.",
up_file:"파일로 설치하기",up_send:"파일 보내기",up_hint:"GitHub에 없는 펌웨어를 넣을 때 써요. 이름이 -update.bin으로 끝나고 이 보드의 이름이 들어 있는 파일을 고르세요: ",
up_pick:"파일을 먼저 골라 주세요",up_wait:"파일을 받았어요. 타워 화면에서 설치를 누르세요.",up_wait_print:"출력이 끝나면 타워 화면에서 물어봐요.",up_loading:"설치하는 중… {p} %",up_installed:"설치했어요. 타워를 다시 켜는 중이에요.",
up_back:"{v} 버전이 제대로 켜지지 않아서 지금 버전으로 돌아왔어요.",up_trial:"새로 설치한 버전을 확인하는 중이에요. 2분 동안 전원을 켜 두세요.",
up_err:{not_firmware:"타워용 업데이트 파일이 아니에요.",other_board:"다른 보드용 펌웨어예요.",size:"파일이 비었거나 너무 커요.",damaged:"파일을 온전히 받지 못했어요. 다시 보내 주세요.",
no_answer:"GitHub에 연결하지 못했어요. 타워의 인터넷 연결을 확인하세요.",flash:"펌웨어를 저장하지 못했어요.",busy:"다른 업데이트가 진행 중이에요.",printing:"출력 중이거나 출력 뒤 공기를 빼는 동안에는 할 수 없어요.",
on_trial:"지난 업데이트를 아직 확인하는 중이에요. 2분 뒤에 다시 해 주세요.",broke:"연결이 끊겼어요. 타워는 지금 버전을 그대로 써요."},
pw_ap:"타워의 설정용 Wi-Fi로 들어와서 로그인을 묻지 않았어요. ",
why_:{idle:"출력을 기다리는 중",manual:"수동 속도",printing:"출력 중",tracking:"프린터 배기팬에 맞추는 중",purge:"출력 뒤 남은 공기를 빼는 중",hold:"출력 중 프린터 연결이 끊김. 남은 출력 시간만큼 계속 돌아요",no_printer:"저장된 프린터 없음"}}};
let L="en",T,ready=false,K="",viaAp=false,devPw=true;
try{K=localStorage.getItem("ft_token")||""}catch(e){}
try{const v=localStorage.getItem("ft_lang");if(TX[v])L=v;else if((navigator.language||"").startsWith("ko"))L="ko"}catch(e){if((navigator.language||"").startsWith("ko"))L="ko"}
T=TX[L];
const $=id=>document.getElementById(id);
const FIELDS=["manual_pct","base_pct","quiet_max_pct","purge_min","printer_host","printer_serial","printer_name","limit_hours","wifi_ssid"];
// A field the user has typed in is left alone by the refresh until its section is saved.
document.querySelectorAll("input,select").forEach(e=>e.addEventListener("input",()=>{e.dataset.d="1"}));
function clean(ids){ids.forEach(k=>{delete $(k).dataset.d})}
function put(k,v){const e=$(k);if(e.dataset.d||document.activeElement===e)return;if(e.type=="checkbox")e.checked=!!v;else e.value=v}
function texts(){T=TX[L];document.documentElement.lang=L;document.querySelectorAll("[data-t]").forEach(e=>e.textContent=T[e.dataset.t]);$("lang").textContent=L=="ko"?"English":"한국어"}
$("lang").onclick=()=>{L=L=="ko"?"en":"ko";try{localStorage.setItem("ft_lang",L)}catch(e){}texts();pwHint();if(!$("app").hidden)tick()};
function setK(v){K=v||"";try{if(K)localStorage.setItem("ft_token",K);else localStorage.removeItem("ft_token")}catch(e){}}
function show(app){$("app").hidden=!app;$("login").hidden=app;if(!app){ready=false;$("pw").value="";$("pw").focus()}}
// Every request carries the session token. A 401 means the session is gone: back to the login card.
function api(url,opt){opt=opt||{};opt.headers=Object.assign({"X-FT-Token":K},opt.headers||{});
 return fetch(url,opt).then(r=>{if(r.status==401&&url!="/api/login"&&url!="/api/password"){setK("");show(false);throw new Error("login")}return r.json()})}
function lockedText(s){return T.locked.replace("{s}",s)}
function hello(){fetch("/api/hello",{headers:{"X-FT-Token":K}}).then(r=>r.json()).then(h=>{viaAp=!!h.via_setup;$("out_row").hidden=viaAp;
 if(h.auth){show(true);tick()}else{show(false);$("login_msg").textContent=h.locked_s?lockedText(h.locked_s):""}}).catch(()=>setTimeout(hello,3000))}
function login(){post("/api/login",{password:$("pw").value}).then(r=>{if(r.ok){setK(r.token);$("login_msg").textContent="";show(true);tick()}
 else $("login_msg").textContent=r.error=="locked"?lockedText(r.locked_s):T.bad_pw+(r.locked_s?" · "+lockedText(r.locked_s):"");$("pw").value=""}).catch(()=>{$("login_msg").textContent="error"})}
function logout(){post("/api/logout").catch(()=>{}).then(()=>{setK("");show(false)})}
function pwHint(){$("pw_hint").textContent=(viaAp?T.pw_ap:"")+(devPw?T.pw_dev:T.pw_own)}
function changePw(){const a=$("pw_new").value;if(a.length<8){say(T.pw_short);return}if(a!=$("pw_new2").value){say(T.pw_differ);return}
 post("/api/password",{current:$("pw_cur").value,"new":a}).then(r=>{if(r.ok){["pw_cur","pw_new","pw_new2"].forEach(k=>$(k).value="");say(T.pw_changed);tick()}
  else say(r.error=="locked"?lockedText(r.locked_s):r.error=="new"?T.pw_short:T.bad_pw)}).catch(()=>say("error"))}
function dur(m){const h=Math.floor(m/60);return(h?h+T.sp+T.h+" ":"")+(m%60)+T.sp+T.min}
function tab(v){const h=v!="set";$("v_home").hidden=!h;$("v_set").hidden=h;$("t_home").className=h?"on":"";$("t_set").className=h?"":"on";try{localStorage.setItem("ft_tab",h?"home":"set")}catch(e){}}
function say(t){const m=$("msg");m.textContent=t;m.style.display="block";setTimeout(()=>m.style.display="none",3500)}
function post(url,data){return api(url,{method:"POST",headers:{"X-Requested-With":"fumetower","Content-Type":"application/x-www-form-urlencoded"},body:new URLSearchParams(data||{})})}
function save(data,ids){if(!ready){say(T.wait);return Promise.resolve({ok:false})}
 return post("/api/settings",data).then(r=>{if(r.ok)clean(ids||[]);say(r.ok?(r.restart?T.restarting:(r.code_needed?T.code_needed:T.saved)):(r.error||"error"));tick();return r}).catch(()=>{say("error");return{ok:false}})}
function setManual(){save({manual:$("manual").checked?1:0,manual_pct:$("manual_pct").value},["manual","manual_pct"])}
function saveFan(){save({base_pct:$("base_pct").value,quiet_max_pct:$("quiet_max_pct").value,purge_min:$("purge_min").value,stall_watch:$("stall_watch").checked?1:0,pwm_pin:$("pwm_pin").value,tach_pin:$("tach_pin").value},["base_pct","quiet_max_pct","purge_min","stall_watch","pwm_pin","tach_pin"])}
function pins(){[["pwm_pin","tach_pin"],["tach_pin","pwm_pin"]].forEach(p=>[...$(p[0]).options].forEach(o=>o.disabled=o.value!="-1"&&o.value==$(p[1]).value))}
let VC=true;
function verifyWarn(){$("verify_off").hidden=$("verify_cert").checked}
function savePrinter(){if(!$("verify_cert").checked&&VC&&!confirm(T.sure_verify_off))return;const d={printer_host:$("printer_host").value,printer_serial:$("printer_serial").value,printer_name:$("printer_name").value,verify_cert:$("verify_cert").checked?1:0};
 if($("access_code").value)d.access_code=$("access_code").value;
 save(d,["printer_host","printer_serial","printer_name","verify_cert","access_code"]).then(r=>{if(r.ok)$("access_code").value=""})}
function forget(){if(confirm(T.sure_forget))save({printer_forget:1},["printer_host","printer_serial","printer_name","verify_cert","access_code"])}
let usedH=0;const fit=h=>Math.max(10,Math.min(500,h));
// The two dialogs of the carbon card. Closing one (a button, Esc or a tap outside) drops what was typed into the limit.
function openP(id){["c_swap","c_edit"].forEach(k=>{if($(k).open)$(k).close()});if(id)$(id).showModal()}
["c_swap","c_edit"].forEach(k=>{$(k).addEventListener("close",()=>{clean(["limit_hours"]);$("c_keep").checked=false;tick()});
 $(k).addEventListener("click",e=>{if(e.target===$(k))$(k).close()})});
// d = 0 takes the run time so far.
function lim(d){const e=$("limit_hours");e.value=fit(d?(+e.value||200)+d:usedH);e.dataset.d="1"}
function saveFilter(){save({limit_hours:fit(+$("limit_hours").value||200)},["limit_hours"]).then(r=>{if(r.ok)openP("")})}
function replaced(){if(!ready){say(T.wait);return}const go=()=>post("/api/filter/reset").then(()=>{say(T.saved);openP("")});
 if($("c_keep").checked)post("/api/settings",{limit_hours:fit(usedH)}).then(go).catch(()=>say("error"));else go().catch(()=>say("error"))}
function saveWifi(){const n=$("wifi_ssid").value.trim();if(!n){say(T.need_ssid);return}
 const d={wifi_ssid:n};if($("wifi_pass").value)d.wifi_pass=$("wifi_pass").value;else if($("wifi_open").checked)d.wifi_open=1;
 save(d,["wifi_ssid","wifi_pass","wifi_open"])}
function erase(){if(ready&&confirm(T.sure_erase))post("/api/factory-reset",{confirm:"ERASE"}).then(()=>say(T.restarting))}
// New firmware: GitHub is asked by the tower, a file goes to it as it is. Both end with a question on its screen.
let sending=false,gone=false;
function upErr(e){return T.up_err[e]||e||"error"}
function lookNow(){post("/api/update/look").then(r=>{if(!r.ok)say(upErr(r.error));tick()}).catch(()=>say("error"))}
function sendFile(){const f=$("u_file").files[0];if(!f){say(T.up_pick);return}if(sending)return;
 f.slice(0,112).arrayBuffer().then(b=>{const h=new Uint8Array(b);
  if(h.length<112||h[0]!=0xE9||String.fromCharCode(...h.slice(80,90))!="FumeTower ")throw{why:"not_firmware"};
  return post("/api/update/ready",{size:f.size})}).then(r=>{if(!r.ok)throw{why:r.error};
  sending=true;$("u_send").disabled=true;$("u_bar").style.width="0";$("u_box").hidden=false;
  const x=new XMLHttpRequest(),end=t=>{sending=false;$("u_send").disabled=false;$("u_box").hidden=true;$("u_file").value="";say(t);tick()};
  x.open("POST","/api/update");x.setRequestHeader("X-Requested-With","fumetower");x.setRequestHeader("X-FT-Token",K);x.setRequestHeader("Content-Type","application/octet-stream");
  x.upload.onprogress=e=>{$("u_bar").style.width=Math.round(e.loaded*100/e.total)+"%"};
  x.onload=()=>{let r={};try{r=JSON.parse(x.responseText)}catch(e){}end(r.ok?T.up_wait:upErr(r.error))};x.onerror=()=>end(T.up_err.broke);x.send(f)})
 .catch(e=>say(e&&e.why?upErr(e.why):"error"))}
// After the restart the tower serves the page of its new version: wait for it, then load that one.
function reopen(){if(gone)return;gone=true;const ask=()=>fetch("/api/hello").then(r=>r.json()).then(()=>location.reload()).catch(()=>setTimeout(ask,2000));setTimeout(ask,9000)}
function drawUp(u,busy){$("u_board").textContent=u.board;$("u_look").disabled=u.looking;
 const v=t=>t.replace("{v}",u.version||u.newest);
 $("u_state").textContent=u.stage=="installed"?T.up_installed:u.stage=="loading"?T.up_loading.replace("{p}",u.pct):u.stage=="went_back"?v(T.up_back):u.stage=="failed"?upErr(u.why)
  :u.stage=="ask"?(busy?T.up_wait_print:u.from_file?T.up_wait:v(T.up_new)):u.looking?T.up_looking:u.on_trial?T.up_trial:u.look!="ok"&&u.look!="not_firmware"?upErr(u.look)
  :u.newer?T.up_new_put.replace("{v}",u.newest):u.newest||u.look!="ok"?T.up_none:T.up_unread;
 if(u.stage=="installed")reopen()}
function find(){api("/api/printers").then(d=>{const box=$("found");box.textContent="";
 if(!d.printers.length){const p=document.createElement("p");p.className="hint";p.textContent=T.none;box.append(p);return}
 d.printers.forEach(p=>{const b=document.createElement("button");b.textContent=(p.name||p.model||"Printer")+" · "+p.ip+" · "+p.serial;
  b.onclick=()=>{[["printer_host",p.ip],["printer_serial",p.serial]].concat(p.name?[["printer_name",p.name]]:[]).forEach(([k,v])=>{$(k).value=v;$(k).dataset.d="1"});$("access_code").focus()};box.append(b)})}).catch(()=>{})}
function tick(){if($("app").hidden)return;api("/api/status").then(s=>{const p=s.printer,f=s.fan;devPw=!!s.page.device_password;viaAp=!!s.page.via_setup;pwHint();
 $("p_dot").className="dot "+(p.connected?"ok":(p.serial?"bad":""));$("p_name").textContent=p.name||T.printer;
 $("p_state").textContent=p.connected?(T.pst[p.state]||p.state||T.connected):T.err[p.error]||p.error;
 const job=p.printing&&p.progress_pct>=0;$("p_job").hidden=!job;
 if(job){$("p_bar").style.width=p.progress_pct+"%";$("p_prog").textContent=p.progress_pct+" %";$("p_left").textContent=p.remaining_min>=0?dur(p.remaining_min)+" "+T.left:""}
 $("p_exh").textContent=p.exhaust_pct<0?T.no_report:p.exhaust_pct+" %";
 $("f_pct").textContent=f.pct;$("f_rpm").textContent=f.rpm>=0?f.rpm+" rpm \u00b7 ":"";$("f_why").textContent=T.why_[f.reason]||f.reason;$("f_stall").hidden=!f.stalled;
 const used=usedH=Math.floor(s.filter.run_minutes/60),lim=s.filter.limit_hours,fr=Math.min(1,s.filter.run_minutes/60/lim);
 $("c_run").textContent=Math.max(0,lim-used)+T.sp+T.h+" "+T.left;$("c_left").textContent=used+" "+T.of+" "+lim+T.sp+T.h+" "+T.used;
 $("c_keep_t").textContent=T.keep.replace("{n}",fit(used));$("c_now").textContent=T.now_btn.replace("{n}",fit(used));
 $("c_bar").style.width=(fr<1?Math.max(1,100-fr*100):100)+"%";$("c_box").className="bar"+(fr>=.9?" low":"");$("c_due").hidden=fr<1;$("c_done").className=fr<1?"":"go";
 $("w_state").textContent=s.wifi.connected?s.wifi.ssid+" \u00b7 "+s.wifi.ip+" \u00b7 "+s.wifi.rssi+" dBm":(s.wifi.setup_ap?"FumeTower-Setup":"\u2014");
 $("p_diag").textContent="exhaust "+p.exhaust_src+" \u00b7 reports "+p.reports+" \u00b7 last "+p.last_report_bytes+" B \u00b7 access code "+(p.code_set?T.set:T.not_set);
 $("ver").textContent=s.name+" "+s.version;
 if(!$("manual_pct").dataset.d&&document.activeElement!==$("manual_pct"))$("mp_out").textContent=f.manual_pct+" %";
 put("manual",f.manual);["manual_pct","base_pct","quiet_max_pct","purge_min","stall_watch","pwm_pin","tach_pin"].forEach(k=>put(k,f[k]));pins();
 put("printer_host",p.host);put("printer_serial",p.serial);put("printer_name",p.name);put("verify_cert",p.verify_cert);VC=p.verify_cert;verifyWarn();
 put("update_look",s.update.daily);drawUp(s.update,p.printing||f.reason=="purge"||f.reason=="hold");
 put("limit_hours",s.filter.limit_hours);put("wifi_ssid",s.wifi.ssid);ready=true}).catch(()=>{})}
let t0="home";try{t0=localStorage.getItem("ft_tab")||"home"}catch(e){}tab(t0);texts();hello();
// On a wide screen every settings card stays open, so the two columns line up.
const wideQ=matchMedia("(min-width:900px)");function lay(){if(wideQ.matches)document.querySelectorAll("#v_set details").forEach(d=>d.open=true)}wideQ.addEventListener("change",lay);lay();
setInterval(tick,2000);
</script></body></html>
)HTML";

#endif
