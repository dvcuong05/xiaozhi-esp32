#ifndef KYNANGSO_ROBOT_WEB_UI_H_
#define KYNANGSO_ROBOT_WEB_UI_H_

#include "web/ui/web_navigation.h"
#include "web/ui/face_themes_ui.h"

namespace kynangso::web_ui {

static constexpr char kIndexHtml[] =
    R"WEBUI(<!doctype html>
<html lang="vi">
<head>
    <meta charset="utf-8">
    <meta name="viewport" content="width=device-width,initial-scale=1">
    <title>Kỹ Năng Số Robot Control</title>
    <style>
        :root{color-scheme:dark;--bg:#08111f;--panel:#101d30;--panel2:#142640;--line:#263b56;--text:#eef6ff;--muted:#8ea3bd;--accent:#37d7b1;--accent2:#5ba7ff;--danger:#ff687d;--shadow:0 18px 55px #0006}
        *{box-sizing:border-box}body{margin:0;background:radial-gradient(circle at 0 0,#173453 0,#08111f 42%,#050b13 100%);color:var(--text);font:14px/1.45 system-ui,-apple-system,Segoe UI,sans-serif;min-height:100vh}
        .shell{max-width:1160px;margin:auto;padding:22px}.top{display:flex;justify-content:space-between;gap:16px;align-items:center;margin-bottom:22px}.brand{display:flex;align-items:center;gap:14px}.logo{width:46px;height:46px;border-radius:15px;background:linear-gradient(135deg,var(--accent),var(--accent2));display:grid;place-items:center;color:#06131e;font-weight:900;font-size:20px;box-shadow:0 8px 30px #37d7b144}.eyebrow{color:var(--accent);font-size:11px;letter-spacing:.14em;text-transform:uppercase;font-weight:800}.title{font-size:25px;font-weight:800;letter-spacing:-.03em}.subtitle{color:var(--muted);font-size:12px}.connection{border:1px solid var(--line);background:#0d1a2bcc;border-radius:14px;padding:10px 14px;min-width:185px}.dot{display:inline-block;width:9px;height:9px;border-radius:50%;background:#ffb84d;margin-right:7px;box-shadow:0 0 12px currentColor}.dot.ok{background:var(--accent)}.connection small{color:var(--muted)}
        .grid{display:grid;grid-template-columns:repeat(12,1fr);gap:16px}.card{grid-column:span 6;background:linear-gradient(145deg,#14253cdd,#0e1a2cdd);border:1px solid var(--line);border-radius:20px;padding:18px;box-shadow:var(--shadow);backdrop-filter:blur(10px)}.wide{grid-column:span 12}.third{grid-column:span 4}.card h2{font-size:16px;margin:0 0 4px}.card p{margin:0 0 15px;color:var(--muted);font-size:12px}.card-head{display:flex;justify-content:space-between;align-items:flex-start;gap:10px;margin-bottom:15px}.tag{font-size:11px;color:var(--accent);border:1px solid #37d7b155;background:#37d7b112;border-radius:999px;padding:4px 8px;white-space:nowrap}
        .row{display:flex;gap:10px;align-items:center;flex-wrap:wrap}.field{display:flex;flex-direction:column;gap:6px;flex:1;min-width:115px}.field label{color:var(--muted);font-size:11px}.field input,.field select,textarea{width:100%;border:1px solid var(--line);border-radius:10px;background:#071322;color:var(--text);padding:10px;outline:none}.field input:focus,.field select:focus,textarea:focus{border-color:var(--accent)}textarea{min-height:83px;resize:vertical}.check{display:flex;align-items:center;gap:8px;color:var(--muted);font-size:12px}.check input{accent-color:var(--accent)}
        button{border:0;border-radius:11px;padding:10px 13px;color:var(--text);background:var(--panel2);cursor:pointer;font-weight:700;transition:.15s transform,.15s filter}button:hover{filter:brightness(1.18);transform:translateY(-1px)}button:active{transform:translateY(0)}button:disabled{opacity:.55;cursor:wait}.primary{background:linear-gradient(135deg,#26cda9,#2f9ce5);color:#04131e}.danger{background:#8e2e48}.ghost{background:transparent;border:1px solid var(--line)}.mode.active{background:var(--accent);color:#04131e}.statusline{min-height:19px;margin-top:10px;color:var(--muted);font-size:12px}.statusline.good{color:var(--accent)}.statusline.bad{color:var(--danger)}
        .motor{display:grid;grid-template-columns:repeat(3,1fr);max-width:310px;margin:6px auto 12px;gap:9px}.motor button{height:58px;font-size:20px}.motor .empty{visibility:hidden}.stop{background:var(--danger)}.range{accent-color:var(--accent);width:100%}.stats{display:grid;grid-template-columns:repeat(3,1fr);gap:9px}.stat{padding:12px;border:1px solid var(--line);border-radius:12px;background:#091626}.stat b{display:block;font-size:16px;margin-top:2px}.stat span{color:var(--muted);font-size:11px}.modes{display:flex;gap:7px;flex-wrap:wrap;margin-bottom:12px}.modes button{font-size:12px;padding:8px 10px}.hint{color:var(--muted);font-size:11px;margin-top:9px}.footer{color:#7188a4;text-align:center;font-size:11px;padding:20px 0 4px}.divider{height:1px;background:var(--line);margin:15px 0}.console{height:260px;overflow:auto;margin:0;padding:12px;border:1px solid var(--line);border-radius:12px;background:#050b13;color:#b9f7dd;font:12px/1.45 ui-monospace,SFMono-Regular,Consolas,monospace;white-space:pre-wrap;word-break:break-word}.console-actions{display:flex;gap:9px;align-items:center;flex-wrap:wrap}
        @media(max-width:800px){.card,.wide,.third{grid-column:span 12}.top{align-items:flex-start;flex-direction:column}.connection{width:100%}.shell{padding:14px}.title{font-size:22px}}
            .section-nav{grid-column:span 12;display:flex;gap:8px;flex-wrap:wrap;margin:-2px 0 4px}.section-nav a{padding:8px 12px;border:1px solid var(--line);border-radius:999px;background:#0d1a2b;color:#b6c7dd;text-decoration:none;font-size:11px;font-weight:700}.section-nav a:hover{border-color:#37d7b177;color:var(--text)}
        .feature-group{grid-column:span 12;margin-top:12px}.group-head{display:flex;justify-content:space-between;align-items:flex-end;gap:16px;margin:0 2px 12px}.group-kicker{color:var(--accent);font-size:10px;font-weight:800;letter-spacing:.15em;text-transform:uppercase}.group-head h2{margin:3px 0;font-size:20px;letter-spacing:-.025em}.group-head p{margin:0;color:var(--muted);font-size:12px}.group-count{padding:6px 10px;border:1px solid var(--line);border-radius:999px;color:#9db0ca;font-size:10px;white-space:nowrap}
        .group-grid{display:grid;grid-template-columns:repeat(12,minmax(0,1fr));gap:14px}.group-grid>.card{grid-column:span 6;margin:0}.group-grid>.card.third{grid-column:span 4}.group-grid>.card.wide{grid-column:span 12}
        .card{padding:17px;border-radius:18px}.card h2{font-size:15px}.card p{line-height:1.55}.card-head{margin-bottom:13px}.tag{font-size:9px;letter-spacing:.1em}.group-grid .motor{max-width:270px;gap:7px}.group-grid .motor button{height:52px}.mini-note{color:var(--muted);font-size:11px;line-height:1.55;margin:8px 0 0}.quick-link{display:flex;justify-content:space-between;align-items:center;gap:12px;padding:13px 14px;border:1px solid var(--line);border-radius:13px;background:#091626;color:var(--text);text-decoration:none;font-weight:700}.quick-link span:last-child{color:var(--accent);font-size:18px}.quick-link:hover{border-color:#37d7b177;background:#0d1c2f}
        details.advanced{margin-top:13px;border:1px solid var(--line);border-radius:12px;background:#091626}details.advanced summary{padding:11px 13px;color:#aebed4;font-size:12px;font-weight:700;cursor:pointer}details.advanced[open] summary{border-bottom:1px solid var(--line)}details.advanced .advanced-body{padding:13px}
        .group-grid .statusline{min-height:18px}.group-grid .row+.row{margin-top:10px}.control-label{display:block;color:var(--muted);font-size:11px;margin-bottom:6px}.display-modes{margin:10px 0}.display-help{border-left:2px solid var(--accent2);padding-left:10px;color:var(--muted);font-size:11px;line-height:1.55}.safe-stop{background:#6b283c;border:1px solid #aa4059}
        @media(max-width:800px){.group-grid>.card,.group-grid>.card.third{grid-column:span 12}.feature-group{margin-top:8px}.group-head h2{font-size:18px}}
        @media(max-width:520px){.group-head{align-items:flex-start;flex-direction:column;gap:8px}.section-nav{overflow-x:auto;flex-wrap:nowrap;padding-bottom:5px}.section-nav a{white-space:nowrap}.group-grid{gap:10px}.stats{grid-template-columns:1fr}.card{padding:15px}.motor button{height:49px}}
        .system-strip{grid-column:span 12;display:flex;align-items:center;justify-content:space-between;gap:12px;padding:8px 10px;border:1px solid var(--line);border-radius:14px;background:#0d1a2b99}
        .system-strip>.tag{display:flex;align-items:center;gap:7px;flex:none}.system-strip .stats{flex:1;grid-template-columns:repeat(3,minmax(115px,1fr));gap:7px;max-width:660px}.system-strip .stat{padding:6px 9px;border-radius:9px}.system-strip .stat span{font-size:9px}.system-strip .stat b{font-size:13px}
        .routine-control{margin-top:9px;padding-top:9px;border-top:1px solid var(--line)}.routine-label{display:block;margin-bottom:7px;color:var(--muted);font-size:10px;font-weight:750;letter-spacing:.08em;text-transform:uppercase}.routine-actions{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));align-items:center;gap:6px}.routine-control .routine-action{display:inline-flex;align-items:center;justify-content:center;gap:6px;min-width:0;min-height:40px;padding:8px 7px;border:1px solid transparent;border-radius:12px;font-size:11px;line-height:1.2;white-space:nowrap}.routine-action .action-icon{display:grid;place-items:center;width:16px;height:16px;flex:none}.routine-action .action-icon svg{display:block;width:16px;height:16px;fill:none;stroke:currentColor;stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round}.routine-control .routine-action--explore{background:#123449;border-color:#2b8fa0;color:#a6eff1}.routine-control .routine-action--stop{background:#67283b;border-color:#963d56;color:#ffe7ed}.routine-control .statusline{margin:6px 0 0}
        @media(max-width:620px){.routine-actions{grid-template-columns:repeat(2,minmax(0,1fr))}.system-strip{align-items:stretch;flex-direction:column}.system-strip .stats{width:100%;grid-template-columns:repeat(3,minmax(0,1fr))}.system-strip .stat{padding:6px}.system-strip .stat b{font-size:12px}}
)WEBUI" ROBOT_FACE_THEME_CSS ROBOT_WEB_NAV_STYLE
    R"WEBUI(        .local-address{grid-column:1/-1;min-width:0;overflow-wrap:anywhere}
        .local-address[hidden]{display:none}
        .local-address a{color:var(--accent)}
        .touch-sound-table-wrap{overflow-x:auto;margin:12px 0;border:1px solid var(--line);border-radius:14px;background:#091626;scrollbar-color:#36516d #091626}
        .touch-sound-table{width:100%;min-width:740px;border-collapse:separate;border-spacing:0;text-align:left}
        .touch-sound-table th{padding:10px 12px;background:#142640;color:#91a9c5;font-size:10px;font-weight:800;letter-spacing:.08em;text-transform:uppercase;white-space:nowrap}
        .touch-sound-table th:first-child{border-top-left-radius:13px}.touch-sound-table th:last-child{border-top-right-radius:13px}
        .touch-sound-table td{padding:10px 12px;border-top:1px solid #1c3049;vertical-align:middle}
        .touch-sound-table tbody tr:hover{background:#102039}
        .touch-sound-file{display:block;max-width:220px;overflow:hidden;color:var(--text);font-size:12px;font-weight:750;text-overflow:ellipsis;white-space:nowrap}
        .touch-sound-meta{display:block;margin-top:3px;color:var(--muted);font-size:10px}
        .touch-sound-audio{display:block;width:210px;height:36px;accent-color:var(--accent)}
        .touch-sound-select{width:100%;min-width:175px;border:1px solid var(--line);border-radius:9px;background:#071322;color:var(--text);padding:9px;outline:none}
        .touch-sound-select:focus-visible,.touch-sound-remove:focus-visible{outline:2px solid var(--accent);outline-offset:2px}
        .touch-sound-badge{display:inline-flex;align-items:center;gap:6px;padding:4px 9px;border:1px solid #526079;border-radius:999px;color:#aebed4;background:#142238;font-size:10px;font-weight:750;white-space:nowrap}
        .touch-sound-badge::before{width:6px;height:6px;border-radius:50%;background:currentColor;content:""}
        .touch-sound-badge.is-ok{border-color:#37d7b155;color:var(--accent);background:#37d7b112}
        .touch-sound-badge.is-warn{border-color:#ffb84d66;color:#ffc36e;background:#ffb84d12}
        .touch-sound-remove{min-height:36px;padding:8px 11px;white-space:nowrap}
        .touch-sound-empty{padding:15px;border:1px dashed #36516d;border-radius:12px;color:var(--muted);background:#091626;font-size:12px}
        @media(max-width:620px){.touch-sound-table-wrap{margin-left:-2px;margin-right:-2px}.touch-sound-table th,.touch-sound-table td{padding:9px}.touch-sound-file{max-width:180px}}
        @media(max-width:620px){
            .shell{padding:10px}
            .section-nav{flex-wrap:nowrap;overflow-x:auto;scrollbar-width:thin;min-width:0}
            .section-nav a{flex:none;min-height:44px;display:inline-flex;align-items:center}
            .card,.group-grid,.group-head>*{min-width:0}
            .card button,.card input:not([type=checkbox]):not([type=radio]),.card select{max-width:100%}
            .card input:not([type=checkbox]):not([type=radio]):not([type=range]),.card textarea,.card select{font-size:16px}
            .card button{min-height:44px}
        }
        .theme-editor>summary{cursor:pointer;list-style:none;margin-bottom:0;justify-content:flex-start;align-items:center;gap:12px;min-height:44px;border-radius:8px}
        .theme-editor>summary::-webkit-details-marker{display:none}
        .theme-editor>summary:focus-visible{outline:2px solid var(--accent);outline-offset:4px}
        .theme-editor-chevron{flex:0 0 10px;height:10px;border-right:2px solid var(--accent);border-bottom:2px solid var(--accent);transform:rotate(-45deg);margin:0 8px 0 4px}
        .theme-editor[open] .theme-editor-chevron{transform:rotate(45deg)}
        .theme-editor-open,.theme-editor-close{display:block;margin-top:4px;color:var(--accent);font-size:12px;font-weight:650}
        .theme-editor-close,.theme-editor[open] .theme-editor-open{display:none}
        .theme-editor[open] .theme-editor-close{display:block}
        .theme-editor[open]>summary{margin-bottom:16px}
        .joystick{position:relative;width:min(220px,100%);aspect-ratio:1;margin:12px auto;border:1px solid var(--line);border-radius:50%;background:radial-gradient(circle,#1a3551,#0b1627 70%);touch-action:none;user-select:none;cursor:grab}
        .joystick:active{cursor:grabbing}
        .joystick-stick{pointer-events:none;position:absolute;left:50%;top:50%;width:34%;aspect-ratio:1;border-radius:50%;background:linear-gradient(135deg,#37d6bb,#2b90cd);transform:translate(-50%,-50%);box-shadow:0 5px 18px #0008}
        .joystick-axis{position:absolute;pointer-events:none;color:#b9cce2}
        .joystick-axis.up{top:5%;left:50%;transform:translateX(-50%)}
        .joystick-axis.down{bottom:5%;left:50%;transform:translateX(-50%)}
        .joystick-axis.left{left:6%;top:50%;transform:translateY(-50%)}
        .joystick-axis.right{right:6%;top:50%;transform:translateY(-50%)}
.edison-panel{margin-top:16px;padding:16px;border:1px solid #60513a;border-radius:16px;background:linear-gradient(135deg,#231f20,#0e1c30 65%)}
.edison-head{display:flex;gap:12px;align-items:center;flex-wrap:wrap}
.edison-head h3{margin:0;font-size:1rem}.edison-head p{margin:4px 0 0;color:var(--muted);font-size:.85rem}
.edison-head>div{flex:1 1 170px}.edison-icon{display:grid;place-items:center;width:42px;height:42px;border-radius:12px;background:#3d3123;color:#ffc36e}.edison-icon svg{width:24px;height:24px}
.edison-channels{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,185px),1fr));gap:8px;margin-top:12px}
.edison-toggle{display:flex;align-items:center;gap:8px;min-height:44px;padding:4px 10px;border-radius:10px;background:#0b1728;border:1px solid var(--line);cursor:pointer}
.edison-toggle input{appearance:none;flex:none;width:36px;height:21px;border-radius:99px;background:#3a4a60;margin:0;position:relative;cursor:pointer}
.edison-toggle input::after{content:"";position:absolute;width:15px;height:15px;border-radius:50%;background:#ecf4ff;left:3px;top:3px}
.edison-toggle input:checked{background:#138775}.edison-toggle input:checked::after{left:18px}.edison-toggle input:focus-visible{outline:2px solid #ffc36e;outline-offset:3px}.edison-toggle input:disabled{opacity:.5}
.edison-dot{width:9px;height:9px;border-radius:50%;flex:none}.edison-warm{background:#ffc36e}.edison-cool{background:#65bbff}
.edison-help{margin-top:10px;padding:8px 10px;border:1px solid var(--line);border-radius:10px;background:#0b1728}
.edison-help summary{cursor:pointer;color:#ffc36e;font-weight:600}
.edison-help dl{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:6px 12px;margin:10px 0;font-size:.85rem}
.edison-help dd{margin:0;color:var(--muted)}.edison-help p{margin:8px 0;color:var(--muted);font-size:.85rem}
.edison-help dd.edison-action{display:flex;align-items:center;justify-content:space-between;gap:8px}
.edison-action button{flex:none}
@media(max-width:540px){.edison-help dl{grid-template-columns:1fr}.edison-help dd+dt{margin-top:5px}}
/* Dashboard */
body{background:radial-gradient(ellipse at top left,#192a51,transparent 46rem),#080b14;background-attachment:fixed;color:#f6f8ff;font:15px/1.45 -apple-system,BlinkMacSystemFont,"Segoe UI",system-ui,sans-serif;--muted:#afbcd4;--line:#ffffff1c;--accent:#68ddff;--panel:#161d30;--panel2:#212b42}
.shell{padding:0 clamp(13px,3vw,32px) 110px}.shell .robot-topbar{margin:0 0 16px;padding:16px 0}.grid{gap:16px}
.shell .system-strip{background:linear-gradient(112deg,#184686,#4945aa 75%,#7446b4);border-radius:26px;padding:20px;box-shadow:inset 0 1px #ffffff30;flex-wrap:wrap}
.hero-name{display:flex;align-items:center;gap:13px}.hero-name h1{margin:0;font-size:24px;letter-spacing:-.045em}
.shell .system-strip .stats{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));margin:0;min-width:min(100%,320px)}
.shell .system-strip .stat{border:none;background:#0b103333;border-radius:13px;padding:9px;overflow-wrap:anywhere}
.shell .system-strip .stat span{font-size:12px;color:#e4ecff}.shell .system-strip .stat b{font-size:14px;color:white}.system-strip .local-address{grid-column:1/-1}.system-strip .local-address a{color:#fff}
.shell .section-nav{display:grid;grid-template-columns:repeat(7,1fr);gap:8px;margin:0;overflow:visible}
.shell .section-nav a{display:flex;flex-direction:column;justify-content:center;gap:8px;align-items:center;border-radius:18px;padding:13px 3px;background:#ffffff0a;color:#ced9ef;text-align:center;font-size:13px;line-height:1.3;letter-spacing:-.015em;white-space:normal}
.section-nav i,.card h2 i{display:inline-grid;place-items:center;width:39px;height:39px;background:linear-gradient(150deg,#ffffff36,transparent),var(--tile);border-radius:12px;color:white;box-shadow:inset 0 1px #ffffff38,0 5px 12px #0002}
.section-nav svg,.card h2 svg,#chatOpen svg{width:24px;height:24px;fill:none;stroke:currentColor;stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round}
.shell .section-nav a:is(:hover,[aria-current]){background:#ffffff18;border-color:#a4caff99;color:white}
.shell .feature-group{margin:0;min-width:0}.feature-group[hidden]{display:none}.group-count,.group-kicker,.group-head p,.card-head>.tag{display:none}
.shell .group-head h2{font-size:24px}.shell .card{background:linear-gradient(130deg,#1c263b,#121929);box-shadow:inset 0 1px #ffffff09;border:1px solid var(--line);border-radius:23px;padding:clamp(15px,2vw,24px);min-width:0}
.shell .card h2{font-size:17px;letter-spacing:-.02em;display:flex;align-items:center;gap:9px}.card h2 i{width:29px;height:29px;border-radius:9px;flex:none}.card h2 svg{width:18px;height:18px}
.shell .card :is(p,label,summary,.statusline,.mini-note){font-size:14px;line-height:1.5}.shell .card button,dialog button,#chatOpen{font-family:inherit;font-weight:650;font-size:14px;border-radius:14px;min-height:42px}
.shell button.primary,#sendPromptButton{background:#147afa;color:white}.shell button.secondary{background:#ffffff10;color:#dbeaff}
.shell .card :is(input:not([type]),input[type=text],input[type=number],select,textarea),#prompt{background:#080f1ea8;color:white;font:inherit;font-size:16px;border:1px solid var(--line);border-radius:13px;max-width:100%}
.shell .card input[type=checkbox]:not([role=switch]){appearance:none;cursor:pointer;flex:none;width:40px;height:24px;min-height:0;padding:3px;border:0;border-radius:20px;background:#485267;vertical-align:middle}
.shell .card input[type=checkbox]:not([role=switch])::before{content:"";display:block;background:white;width:18px;height:18px;border-radius:50%;box-shadow:0 1px 4px #0004}
.shell .card input[type=checkbox]:not([role=switch]):checked{background:#24bd66}
.shell .card input[type=checkbox]:not([role=switch]):checked::before{transform:translateX(16px)}
.shell .card input[type=checkbox]:disabled{opacity:.5}
@media(max-width:820px){.shell .section-nav a:last-child{grid-column:span 2;flex-direction:row}.shell .robot-nav{display:flex;flex-wrap:nowrap;justify-content:space-between;gap:0}.shell .robot-nav a{flex:1;display:flex;flex-direction:column;align-items:center;padding:7px 0;gap:3px;font-size:11px}.shell .robot-nav .nav-icon{width:18px;height:18px}.shell .robot-topbar{padding:12px 0;margin-bottom:12px}}
#chatOpen{position:fixed;right:max(18px,env(safe-area-inset-right));bottom:calc(18px + env(safe-area-inset-bottom));z-index:30;width:59px;height:59px;display:grid;place-items:center;background:linear-gradient(#489aff,#1068ff);color:white;box-shadow:0 8px 28px #005de566,inset 0 1px #ffffff66;border:0;border-radius:50%;padding:0}
#chatOpen svg{width:31px;height:31px}
#chatSheet{position:fixed;inset:auto 16px max(16px,env(safe-area-inset-bottom)) auto;margin:0;background:#141b29;color:white;border:1px solid #ffffff24;border-radius:26px;padding:0;width:min(415px,100% - 32px);max-width:none;max-height:none;overflow:hidden;box-shadow:0 24px 90px #0009}
#chatSheet::backdrop{background:#02081266;backdrop-filter:blur(5px)}
.chat-body{height:min(600px,85dvh);display:flex;flex-direction:column}.chat-head,.composer{display:flex;align-items:center;justify-content:space-between;gap:10px;padding:13px 16px;background:#ffffff06}
.chat-head{font-size:18px;border-bottom:1px solid var(--line);flex-wrap:wrap}.chat-head>strong{flex:1;min-width:0}.chat-touch-controls{display:flex;gap:6px;border:0;padding:0;margin:0}.chat-touch-button{min-height:34px;padding:0 10px!important;border:1px solid var(--line)!important;border-radius:12px!important;background:#ffffff0d!important;color:#dbeaff!important;font-size:12px!important;white-space:nowrap}.chat-touch-button:disabled{opacity:.5}.chat-touch-status{padding:3px 16px 0;font-size:12px;color:#8ee3c8}.chat-touch-status.good{color:#8ee3c8}.chat-touch-status.bad{color:#ff7e91}.chat-touch-status:empty{display:none}#chatClose,#sendPromptButton{border-radius:50%;width:42px;height:42px;flex:none;font-size:25px;line-height:1;padding:0;color:white}#chatClose{background:#ffffff14}
#thread{flex:1;overflow:auto;overscroll-behavior:contain;padding:16px;display:flex;flex-direction:column;gap:12px}
#chatEmpty{margin:auto;color:var(--muted)}.incoming,.outgoing{max-width:86%;width:fit-content;overflow-wrap:anywhere;white-space:pre-wrap;padding:10px 14px;background:#30394d;border-radius:19px 19px 19px 5px;font-size:16px}.outgoing{align-self:flex-end;background:#1171ec;border-radius:19px 19px 5px 19px}
#promptStatus{margin:0 16px 6px;font-size:13px}#prompt{min-width:0;min-height:0;flex:1;resize:none;padding:10px}
@media(max-width:820px){.shell .section-nav{grid-template-columns:repeat(4,1fr)}.shell .system-strip{padding:14px}.shell .section-nav a{font-size:12px;padding:9px 1px;gap:5px}.shell .group-grid>.card{grid-column:span 12}.shell .grid{gap:12px}.hero-name svg{width:42px;height:42px}.shell .system-strip .stat b{font-size:12px}.shell .system-strip .stat{padding:7px}.shell .system-strip .stat span{font-size:11px}}
@media(max-width:480px){#chatSheet{right:0;bottom:0;width:100%;border-radius:24px 24px 0 0}.composer{padding-bottom:max(14px,env(safe-area-inset-bottom))}}
</style>
</head>
<body>
<main class="shell">
    )WEBUI" ROBOT_WEB_NAV(
        ROBOT_WEB_NAV_CURRENT, "", "", "", "Điều khiển robot", "dashboard",
        "<div class=\"robot-nav-status\"><span id=\"dot\" class=\"dot\"></span><span "
        "id=\"connection\">Đang kiểm tra…</span></div>")
        R"WEBUI(

    <section class="grid">
        <aside class="system-strip" aria-label="Tình trạng hệ thống">
            <div class="hero-name"><svg width="54" height="54" viewBox="0 0 60 60" aria-hidden="true"><rect x="2" y="9" width="56" height="43" rx="18" fill="#ecf6ff"/><rect x="7" y="15" width="46" height="31" rx="13" fill="#101c43"/><path d="M17 30q4-10 8 0m10 0q4-10 8 0M26 36q4 4 8 0" stroke="#71f6ff" fill="none" stroke-width="3" stroke-linecap="round"/></svg><h1>Robot của tôi</h1></div>
            <div class="stats">
                <div class="stat"><span>Kết nối</span><b id="state">—</b></div>
                <div class="stat"><span>Địa chỉ IP</span><b id="ipStat">—</b></div>
                <div class="stat"><span>RAM trống</span><b id="heap">—</b></div>
                <div class="stat local-address" id="localAddress" hidden><span>Địa chỉ nội bộ</span><b><a id="localAddressLink"></a></b></div>
            </div>
        </aside>
        <nav class="section-nav" aria-label="Điều khiển"></nav>
        <section class="feature-group" id="movement">
            <div class="group-head"><div><span class="group-kicker">01 · Robot</span><h2>Chuyển động</h2></div><span class="group-count">Điều khiển · Cấu hình · Routine</span></div>
            <div class="group-grid">
                <article class="card"><div class="card-head"><div><h2>Điều khiển hướng</h2><p>Kéo để lái, thả để dừng.</p></div><span class="tag">MOTOR</span></div><div class="joystick" id="joystick" role="group" aria-label="Joystick điều khiển robot">
                    <span class="joystick-axis up" aria-hidden="true">↑</span><span class="joystick-axis left" aria-hidden="true">←</span><span class="joystick-axis right" aria-hidden="true">→</span><span class="joystick-axis down" aria-hidden="true">↓</span>
                    <span class="joystick-stick" id="joystickStick"></span>
                </div><div id="moveStatus" class="statusline">Sẵn sàng.</div>
<div class="routine-control"><span class="routine-label">Hành vi nhanh</span><div class="routine-actions">
<button type="button" class="primary routine-action" onclick="runRoutine('lively')"><span class="action-icon" aria-hidden="true"><svg viewBox="0 0 24 24"><path d="m12 2 1.8 6.2L20 10l-6.2 1.8L12 18l-1.8-6.2L4 10l6.2-1.8L12 2Z"/><path d="m19 14 .9 2.1L22 17l-2.1.9L19 20l-.9-2.1L16 17l2.1-.9L19 14Z"/></svg></span>Hiếu động</button>
<button type="button" class="primary routine-action" onclick="runRoutine('dance')"><span class="action-icon" aria-hidden="true"><svg viewBox="0 0 24 24"><path d="M9 18V5l12-2v13"/><circle cx="6" cy="18" r="3"/><circle cx="18" cy="16" r="3"/></svg></span>Dancing</button>
<button type="button" class="secondary routine-action routine-action--explore" onclick="runRoutine('explore')"><span class="action-icon" aria-hidden="true"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="9"/><path d="m15.5 8.5-2.2 4.8-4.8 2.2 2.2-4.8 4.8-2.2Z"/><path d="M12 3v2m0 14v2M3 12h2m14 0h2"/></svg></span>Tự khám phá</button>
<button type="button" class="danger routine-action routine-action--stop" onclick="stopRobot()" aria-label="Dừng mọi hành vi"><span class="action-icon" aria-hidden="true"><svg viewBox="0 0 24 24"><rect x="5" y="5" width="14" height="14" rx="2"/></svg></span>STOP</button>
</div><div id="routineStatus" class="statusline">Tự khám phá cần bật bảo vệ VL53L0X và hiệu chuẩn nếu dùng chế độ mặt bàn.</div></div>
<details id="scriptStudio"><summary>🎬 Xưởng kịch bản</summary>
<style>
#scriptStudio{margin-top:18px;padding:14px;border:1px solid #364866;border-radius:16px;background:linear-gradient(140deg,#202543,#111e30)}
#scriptStudio summary{font-weight:750;cursor:pointer;font-size:1.15rem;padding:5px}
#scriptPalette{display:grid;grid-template-columns:repeat(auto-fit,minmax(115px,1fr));gap:8px}
#scriptPalette button{display:grid;gap:4px;text-align:left;min-height:78px;padding:12px;border:1px solid var(--block);border-radius:14px;background:#18243a;color:var(--block)}
#scriptPalette button span{font-size:1.45rem}
#scriptPalette button:hover{background:#293858}
#scriptPalette button:focus-visible,#scriptBlocks button:focus-visible{outline:2px solid white;outline-offset:2px}
#scriptStudio [data-block="move"]{--block:#67dbff}
#scriptStudio [data-block="face"]{--block:#ffb1d5}
#scriptStudio [data-block="light"]{--block:#ffdd81}
#scriptStudio [data-block="wait"]{--block:#bcaaff}
.script-controls{padding:12px;background:#101a2b;border-radius:12px}
.script-controls button,#scriptBlocks button{min-height:42px}
.script-step{display:inline-grid;place-items:center;width:26px;height:26px;margin-right:6px;border-radius:50%;background:var(--block);color:#172035}
#scriptSavedPanel{margin-top:14px;padding-top:10px;border-top:1px solid #526079}
#scriptBlocks{list-style:none;padding:0;margin:12px 0;display:grid;gap:7px}
#scriptBlocks li{display:flex;flex-wrap:wrap;align-items:center;gap:6px;padding:8px;border:1px solid #526079;border-left:5px solid var(--block);border-radius:10px;background:#141e33}
#scriptBlocks strong{color:var(--block);min-width:90px}
#scriptBlocks input{width:76px}
#scriptBlocks button{padding:6px 9px}
#scriptStudio .row{margin:9px 0}
</style>
<p>Bấm một khối để thêm vào bài diễn. Mỗi bước di chuyển tối đa 30 giây; đặt robot trên sàn rộng, xa mép bàn/cầu thang và trong tầm tay để bấm Dừng.</p>
<div id="scriptPalette" class="row">
<button type="button" data-block="move"><span aria-hidden="true">🛞</span>Di chuyển</button>
<button type="button" data-block="face"><span aria-hidden="true">😊</span>Biểu cảm</button>
<button type="button" data-block="light"><span aria-hidden="true">✨</span>Đèn Edison</button>
<button type="button" data-block="wait"><span aria-hidden="true">⏳</span>Chờ</button>
</div>
<h3>Bài diễn của bé</h3>
<ol id="scriptBlocks" aria-label="Các bước kịch bản"></ol>
<p id="scriptLength"></p>
<div class="row script-controls"><button type="button" class="primary" id="scriptPreview" disabled>▶ Chạy thử</button><button type="button" class="danger" id="scriptStop">■ Dừng</button></div>
<p id="scriptStatus" role="status"></p>
<details id="scriptSavedPanel"><summary>💾 Lưu và mở bài diễn</summary>
<div class="row"><label>Mã bài <input id="scriptName" maxlength="24" placeholder="vi-du: chao-ban"></label>
<button type="button" class="primary" id="scriptSave">Lưu bài mới</button></div>
<div class="row"><label>Bài trên thẻ <select id="scriptSaved"><option value="">Chọn bài</option></select></label>
<button type="button" id="scriptRefresh">Làm mới</button><button type="button" id="scriptLoad">Mở để sửa</button>
<button type="button" class="primary" id="scriptPlay">▶ Phát bài đã lưu</button></div>
</details>
</details></article>
                <article class="card"><div class="card-head"><div><h2>Cấu hình motor</h2><p>Thời lượng áp dụng khi di chuyển theo bước.</p></div><span class="tag">THIẾT LẬP</span></div><div class="row"><div class="field"><label for="steps">Độ dài lệnh · đơn vị</label><input id="steps" type="number" min="1" max="30000" value="512"></div><div class="field"><label for="delay">Thời gian mỗi đơn vị · ms</label><input id="delay" type="number" min="1" max="100" value="1"></div></div><p id="motionLimitNote" class="mini-note">Thời lượng ước tính = độ dài lệnh × thời gian mỗi đơn vị. Giới hạn an toàn: 10 giây.</p><div class="divider"></div><div class="row"><label class="check"><input id="swap_motor_channels" type="checkbox"> Kênh A bên phải, kênh B bên trái</label><label class="check"><input id="left_inv" type="checkbox"> Đảo chiều motor trái</label><label class="check"><input id="right_inv" type="checkbox" checked> Đảo chiều motor phải</label></div><div class="row"><div class="field"><label for="left_power">Công suất bánh trái (%)</label><input id="left_power" type="number" min="0" max="100" step="1" value="100" required></div><div class="field"><label for="right_power">Công suất bánh phải (%)</label><input id="right_power" type="number" min="0" max="100" step="1" value="100" required></div></div><p class="mini-note">100% là toàn công suất. Giảm bánh chạy nhanh hơn để robot đi thẳng hơn.</p><button class="primary" onclick="saveMotor()" style="margin-top:14px">Lưu cấu hình motor</button><div id="motorStatus" class="statusline"></div></article>

                <article class="card wide"><div class="card-head"><div><h2>Cảm biến khoảng cách & an toàn</h2><p>VL53L0X · SDA GPIO42 · SCL GPIO41 · cấp nguồn 3,3 V</p></div><span class="tag">TOF · I²C</span></div>
                    <div class="stats"><div class="stat"><span>Khoảng cách</span><b id="distanceRange">Đang đọc…</b></div><div class="stat"><span>Cảm biến</span><b id="distanceSensorState">Đang khởi tạo</b></div><div class="stat"><span>An toàn chuyển động</span><b id="distanceSafetyState">Đang kiểm tra</b></div></div>
                    <p id="distanceMessage" class="mini-note">Đang khởi tạo VL53L0X.</p>
                    <p id="distanceDiagnostic" class="mini-note"></p>
                    <div class="row"><label class="check"><input id="distanceEnabled" type="checkbox"> Bật interlock bảo vệ chuyển động</label><div class="field"><label for="distanceMode">Hướng cảm biến</label><select id="distanceMode"><option value="forward">Chĩa về trước · tránh vật cản</option><option value="desk">Chĩa xuống mặt bàn · bảo vệ mép</option></select></div></div>
                    <div class="row"><div class="field"><label for="distanceObstacle">Ngưỡng vật cản phía trước · mm</label><input id="distanceObstacle" type="number" min="80" max="1000" value="180"></div><div class="field"><label for="distanceEdgeMargin">Biên độ nhận diện mép bàn · mm</label><input id="distanceEdgeMargin" type="number" min="30" max="500" value="100"></div></div>
                    <p class="mini-note">Chỉ chọn một hướng mỗi lần: một cảm biến không thể đồng thời nhìn trước và nhìn xuống. Chế độ mặt bàn cần đặt robot trên mặt phẳng ổn định rồi hiệu chuẩn; thử lần đầu khi bánh được kê khỏi mép.</p>
                    <details class="advanced"><summary>⚙️ Tinh chỉnh an toàn · Tự khám phá</summary><div class="advanced-body">
                        <p class="mini-note">Tự khám phá đi từng đoạn tiến ngắn 300–800 ms. Với cảm biến trước, xen kẽ ngẫu nhiên cung rẽ nhẹ, nhún lùi-tiến, lắc trái-phải và nghỉ ngắn; mặt robot đổi giữa tò mò, vui vẻ và ngạc nhiên theo hành vi. Khi gặp vật cản, robot lùi khoảng 60–150 mm; nếu vẫn còn vật cản, thử cung lùi ngẫu nhiên tối đa 4 lần rồi chỉ xoay khi vùng trước đã thoáng. Chế độ mặt bàn chỉ chạy thẳng từng đoạn ngắn và nghỉ, tránh quay/lùi ngẫu nhiên vì cảm biến hướng xuống không thấy vùng bên/hậu. Tốc độ khám phá cố định ở 85%; hãy đo tốc độ thực tế trên mặt phẳng rộng để ước tính sát hơn.</p>
                        <div class="row"><div class="field"><label for="exploreSpeed">Tốc độ bánh đã đo ở 85% · mm/s</label><input id="exploreSpeed" type="number" min="60" max="200" value="80" required></div><div class="field"><label for="wheelTrack">Khoảng cách tâm hai bánh · mm</label><input id="wheelTrack" type="number" min="60" max="180" value="100" required></div></div>
                        <div class="row"><div class="field"><label for="edgeRetreatMin">Lùi tối thiểu sau khi thấy mép · mm</label><input id="edgeRetreatMin" type="number" min="80" max="300" value="180" required></div><div class="field"><label for="edgeRetreatMax">Giới hạn lùi tối đa · mm</label><input id="edgeRetreatMax" type="number" min="80" max="350" value="300" required></div></div>
                        <div class="row"><div class="field"><label for="edgeClearance">Thời gian xác nhận mặt bàn an toàn · ms</label><input id="edgeClearance" type="number" min="300" max="1000" step="50" value="700" required></div><div class="field"><label for="edgeTurnAngle">Góc xoay mục tiêu khi thoát nguy hiểm · độ</label><input id="edgeTurnAngle" type="number" min="120" max="270" step="5" value="240" required></div></div>
                        <p id="exploreMotionEstimate" class="mini-note">Ước tính lùi và xoay sẽ hiện tại đây.</p>
                        <p class="mini-note">Không có encoder nên quãng đường/góc là ước tính theo thời gian, không phải đo trực tiếp. Sau vật cản, các cung thoát chỉ quay bằng bánh lùi hoặc dừng để interlock không cấp bánh tiến khi phía trước còn nguy hiểm. Robot chỉ xoay tại chỗ sau khi cảm biến xác nhận đã thoáng; bán kính quỹ đạo mỗi bánh xấp xỉ nửa khoảng cách hai bánh.</p>
                    </div></details>
                    <div class="row"><button class="primary" id="saveDistanceConfigButton" onclick="saveDistanceSafety()">Lưu cấu hình</button><button class="secondary" id="calibrateDeskButton" onclick="calibrateDesk()" disabled>Hiệu chuẩn mặt bàn</button></div><div id="distanceConfigStatus" class="statusline"></div>
                    <details class="advanced"><summary>Hướng dẫn cảm biến & khẩu lệnh MCP</summary><div class="advanced-body">
                        <p>VL53L0X đo từng lần riêng lẻ, không chạy chế độ đo liên tục. Khi phần mở rộng đang bật nhưng bảo vệ tắt, cảm biến lấy một mẫu khoảng mỗi 3 giây rồi vào standby giữa các lần đo; khi bật bảo vệ, nhịp đo tăng lên khoảng 120 ms. Tắt interlock chỉ giảm tần suất. Muốn dừng hoàn toàn task và giao tiếp I²C, tắt công tắc VL53L0X trong mục <b>Phần mở rộng tùy chọn</b> phía cuối trang.</p>
                        <p><b>Chọn một hướng lắp:</b> “Chĩa về trước” để chặn lệnh tiến khi có vật cản hoặc số đo cũ; “Chĩa xuống mặt bàn” để nhận biết mép sau khi hiệu chuẩn. Một cảm biến không thể quan sát đồng thời cả hai vùng.</p>
                        <p><b>Cách MCP điều khiển:</b> truy vấn dùng <code>self.robot.get_status</code> và đọc <code>distance_sensor</code>; điều khiển dùng <code>self.robot.be_lively</code> với <code>mode=distance_safety</code> và các action <code>enable</code>, <code>disable</code>, <code>forward</code>, <code>desk</code> hoặc <code>calibrate</code>. Tự khám phá dùng <code>mode=explore</code>.</p>
                        <p><b>Khẩu lệnh MCP:</b></p><ul>
                            <li>“Cảm biến khoảng cách đang đọc gì?” hoặc “Có vật cản phía trước không?” — robot trả số đo, tuổi mẫu và trạng thái trên OLED.</li>
                            <li>“Bật tránh vật cản phía trước” — chọn hướng trước và bật bảo vệ.</li>
                            <li>“Bật bảo vệ mép bàn”, sau đó “Hiệu chuẩn mặt bàn” khi robot đứng yên trên mặt phẳng.</li>
                            <li>“Tắt bảo vệ cảm biến khoảng cách” — tắt interlock nhưng vẫn lấy mẫu tiết kiệm năng lượng khi phần mở rộng đang bật. Dùng switch VL53L0X trên trang này để dừng hẳn task đo.</li>
                            <li>“Robot tự khám phá đi” — chỉ chạy khi bảo vệ bật, cảm biến có mẫu mới và mặt bàn đã hiệu chuẩn nếu đang dùng chế độ mép.</li>
                        </ul>
                        <p class="mini-note">VL53L0X chỉ nhìn theo hướng lắp và không thay thế giám sát trực tiếp hay nút dừng vật lý. Khi bật bảo vệ, nếu cảm biến mất hoặc dữ liệu quá cũ, lệnh tiến sẽ bị chặn.</p>
                    </div></details>
                </article>

            </div>
        </section>

        <section class="feature-group" id="expressions">
            <div class="group-head"><div><span class="group-kicker">02 · Tương tác</span><h2>Biểu cảm robot</h2></div><span class="group-count">Hiển thị · Hoạt ảnh · Chuyển động tùy chọn</span></div>
            <div class="group-grid">
)WEBUI" ROBOT_FACE_THEME_HTML R"WEBUI(

                <article class="card wide"><div class="card-head"><div><h2>Gương mặt & cảm xúc</h2></div><span class="tag">TFT · FACE</span></div>
                    <fieldset id="faceControls" disabled style="border:0;padding:0;margin:0">
                        <div class="row"><label class="check"><input id="faceEyes" type="checkbox" checked> Hiện đôi mắt</label><label class="check"><input id="faceAnimation" type="checkbox" checked> Hoạt ảnh mắt và miệng</label><label class="check"><input id="faceFollow" type="checkbox" checked> Theo cảm xúc hội thoại</label></div>
                        <div class="field" style="margin-top:12px"><label for="faceIdle">Biểu cảm mặc định khi nghỉ</label><select id="faceIdle"><option value="0">Bình thường</option><option value="1">Vui vẻ</option><option value="2">Buồn</option><option value="3">Giận</option><option value="4">Ngạc nhiên</option><option value="5">Buồn ngủ</option><option value="6">Suy nghĩ</option><option value="7">Lắng nghe</option><option value="8">Cười lớn</option><option value="9">Yêu thích</option><option value="10">Chóng mặt</option><option value="11">Lo lắng</option><option value="12">Tinh nghịch</option><option value="13">Tự tin</option><option value="14">Ngáp</option><option value="15">Nháy mắt</option><option value="16">Ăn ngon</option><option value="17">Khóc</option><option value="18">Ngại ngùng</option><option value="19">Ngầu</option></select></div>
                        <div class="row" style="margin-top:10px"><button class="ghost" onclick="previewFace()">Xem thử biểu cảm</button><span class="hint">Chỉ đổi gương mặt trong 5 giây, không làm bánh xe chạy.</span></div>
                        <details class="advanced"><summary>Chuyển động theo cảm xúc · tùy chọn</summary><div class="advanced-body"><label class="check"><input id="faceMotion" type="checkbox"> Cho phép robot cử động khi đang nói</label><div class="row" style="margin-top:10px"><button class="primary" onclick="setEmotionMotion(true)">Bật chuyển động</button><button class="ghost" onclick="setEmotionMotion(false)">Tắt chuyển động</button></div><div class="field" style="margin-top:12px"><label for="faceIntensity">Cường độ chuyển động: <span id="faceIntensityValue">60</span>%</label><input id="faceIntensity" class="range" type="range" min="20" max="100" value="60" oninput="$('faceIntensityValue').textContent=this.value"></div><p class="mini-note">Lệnh điều khiển tay luôn được ưu tiên. VL53L0X chỉ bảo vệ hướng cảm biến đã chọn và chỉ có tác dụng khi bật interlock ở mục Chuyển động.</p><div class="divider"></div><p>Chạy thử từng preset; dùng cường độ đã lưu.</p><div class="modes"><button onclick="previewEmotion(0)">Lắc lư</button><button onclick="previewEmotion(1)">Xoay vòng</button><button onclick="previewEmotion(2)">Lùi và lắc</button><button onclick="previewEmotion(3)">Giật mình</button><button onclick="previewEmotion(4)">Buồn</button><button onclick="previewEmotion(5)">Suy nghĩ</button><button onclick="previewEmotion(6)">Ngủ gật</button><button onclick="previewEmotion(7)">Tự tin</button></div><button class="danger" onclick="stopEmotionMotion()">Dừng robot</button></div></details>
                        <div class="row" style="margin-top:14px"><button class="primary" onclick="saveFace()">Lưu & áp dụng</button></div>
                    </fieldset><div id="faceStatus" class="statusline">Đang tải cấu hình…</div>
                    <section class="edison-panel" aria-labelledby="edisonTitle">
                        <div class="edison-head">
                            <span class="edison-icon" aria-hidden="true"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="M9 18h6m-5 4h4M8 14c-1.3-1.2-2-2.7-2-4.4a6 6 0 1 1 12 0c0 1.7-.7 3.2-2 4.4-.7.6-1 1.2-1 2H9c0-.8-.3-1.4-1-2Z"/></svg></span>
                            <div><h3 id="edisonTitle">Đèn Edison</h3></div>
                            <label class="edison-toggle"><input id="edisonEnabled" type="checkbox" role="switch" disabled onchange="saveEdison(this,'enabled')"> Công tắc tổng</label>
                        </div>
                        <div class="edison-channels">
                            <label class="edison-toggle"><span class="edison-dot edison-warm" aria-hidden="true"></span><input id="edisonWarm" type="checkbox" role="switch" disabled onchange="saveEdison(this,'warm_enabled')"> Vàng cam · bên trái</label>
                            <label class="edison-toggle"><span class="edison-dot edison-cool" aria-hidden="true"></span><input id="edisonCool" type="checkbox" role="switch" disabled onchange="saveEdison(this,'cool_enabled')"> Xanh dương · bên phải</label>
                        </div>
                        <div id="edisonStatus" class="statusline" role="status">Đang tải cấu hình đèn…</div>
                        <details class="edison-help">
                            <summary>Khẩu lệnh và hiệu ứng đèn</summary>
                            <p>Bật công tắc tổng hoặc nói “Bật đèn Edison” trước khi chọn hiệu ứng. Chỉ những màu đang bật mới tham gia.</p>
                            <dl>
                                <dt>“Bật chế độ cảnh sát 1”</dt><dd class="edison-action"><span>Luân phiên vàng cam và xanh dương.</span><button type="button" class="secondary" data-edison-mode="police" aria-label="Phát thử Cảnh sát 1" disabled>▶ Phát thử</button></dd>
                                <dt>“Bật chế độ cảnh sát 2”</dt><dd class="edison-action"><span>Chớp cụm 3 lần, nghỉ 600 ms rồi lặp.</span><button type="button" class="secondary" data-edison-mode="burst" aria-label="Phát thử Cảnh sát 2" disabled>▶ Phát thử</button></dd>
                                <dt>“Bật đèn chớp nhanh liên tục”</dt><dd class="edison-action"><span>Cả hai đèn chớp đồng bộ, không nghỉ theo cụm.</span><button type="button" class="secondary" data-edison-mode="strobe" aria-label="Phát thử Chớp nhanh liên tục" disabled>▶ Phát thử</button></dd>
                                <dt>“Bật đèn chớp đôi luân phiên”</dt><dd class="edison-action"><span>Vàng cam chớp 2 lần, rồi xanh dương chớp 2 lần.</span><button type="button" class="secondary" data-edison-mode="double" aria-label="Phát thử Chớp đôi luân phiên" disabled>▶ Phát thử</button></dd>
                                <dt>“Bật đèn chớp ba luân phiên”</dt><dd class="edison-action"><span>Vàng cam chớp 3 lần, rồi xanh dương chớp 3 lần.</span><button type="button" class="secondary" data-edison-mode="triple" aria-label="Phát thử Chớp ba luân phiên" disabled>▶ Phát thử</button></dd>
                                <dt>“Bật đèn chạy quét”</dt><dd class="edison-action"><span>Vàng cam → cả hai → xanh dương → nghỉ.</span><button type="button" class="secondary" data-edison-mode="sweep" aria-label="Phát thử Chạy quét" disabled>▶ Phát thử</button></dd>
                                <dt>“Bật đèn cảnh báo nguy hiểm”</dt><dd class="edison-action"><span>Vàng cam chớp theo chu kỳ.</span><button type="button" class="secondary" data-edison-mode="hazard" aria-label="Phát thử Cảnh báo nguy hiểm" disabled>▶ Phát thử</button></dd>
                                <dt>“Cho đèn chớp theo nhạc”</dt><dd class="edison-action"><span>Độ sáng theo âm lượng. Phát nhạc để thấy hiệu ứng.</span><button type="button" class="secondary" data-edison-mode="music" aria-label="Phát thử đèn theo nhạc" disabled>▶ Phát thử</button></dd>
                                <dt>“Bật đèn song tấu theo nhạc”</dt><dd class="edison-action"><span>Vàng cam theo âm trầm, xanh dương theo âm cao.</span><button type="button" class="secondary" data-edison-mode="duet" aria-label="Phát thử song tấu" disabled>▶ Phát thử</button></dd>
                                <dt>“Robot ơi, bạn ở đâu?”</dt><dd class="edison-action"><span>Hai đèn sáng luân phiên trong 15 giây rồi trở về chế độ trước.</span><button type="button" class="secondary" data-edison-mode="find" aria-label="Tìm robot bằng đèn" disabled>▶ Phát thử</button></dd>
                                <dt>“Bật đèn ngủ”</dt><dd class="edison-action"><span>Vàng cam sáng nhẹ liên tục.</span><button type="button" class="secondary" data-edison-mode="night" aria-label="Phát thử Đèn ngủ" disabled>▶ Phát thử</button></dd>
                                <dt>“Bật đèn định vị”</dt><dd class="edison-action"><span>Xanh dương chớp thưa.</span><button type="button" class="secondary" data-edison-mode="beacon" aria-label="Phát thử Đèn định vị" disabled>▶ Phát thử</button></dd>
                                <dt>“Cho đèn về tự động”</dt><dd class="edison-action"><span>Dừng hiệu ứng đang thử và trở về đèn trạng thái.</span><button type="button" class="secondary" data-edison-mode="auto" disabled>Về tự động</button></dd>
                                <dt>“Tắt đèn vàng cam” hoặc “Tắt đèn xanh dương”</dt><dd>Tắt riêng màu được gọi. Nói “Bật lại đèn…” để cho màu đó tham gia hiệu ứng.</dd>
                                <dt>“Tắt cả hai đèn Edison”</dt><dd>Tắt công tắc tổng và dừng mọi hiệu ứng.</dd>
                            </dl>
                            <p>Robot nhớ chế độ đã chọn. Bấm Về tự động để quay lại đèn trạng thái, hoặc tắt công tắc tổng để dừng đèn.</p>
                            <div id="edisonPreviewStatus" class="statusline" role="status"></div>
                        </details>
                    </section>
                </article>
            </div>
        </section>

        <section class="feature-group" id="display">
            <div class="group-head"><div><span class="group-kicker">03 · Hiển thị</span><h2>Màn hình & thông tin</h2></div><span class="group-count">TFT · OLED · QR</span></div>
            <div class="group-grid">
                <article class="card wide"><div class="card-head"><div><h2>Màn hình chờ động</h2><p>Mỗi nội dung mở thành thẻ toàn màn hình. Radio, nhạc, TV, đồng hồ và hội thoại sẽ tạm dừng màn hình chờ động.</p></div><span class="tag">TỰ ĐỘNG</span></div><fieldset id="infoShuttleControls" disabled style="border:0;padding:0;margin:0"><div class="row"><label class="check"><input id="infoShuttleEnabled" type="checkbox" checked> Bật màn hình chờ động</label><label class="check"><input id="infoShuttleRandom" type="checkbox" checked> Chọn thẻ ngẫu nhiên</label><div class="field" style="max-width:180px"><label for="infoShuttleInterval">Đổi thẻ sau · giây</label><input id="infoShuttleInterval" type="number" min="5" max="120" value="30"></div></div><div class="row" style="margin-top:10px"><label class="check"><input id="infoShuttleFace" type="checkbox" checked> Khuôn mặt robot</label><label class="check"><input id="infoShuttleSchedule" type="checkbox" checked> Lịch tiếp theo</label><label class="check"><input id="infoShuttleWeather" type="checkbox" checked> Thời tiết</label></div><div class="row" style="margin-top:12px"><div class="field" style="flex:2"><label for="infoShuttleLocation">Địa điểm thời tiết</label><input id="infoShuttleLocation" maxlength="96" value="Phường Đông Hưng Thuận, Hồ Chí Minh" placeholder="Phường Đông Hưng Thuận, Hồ Chí Minh"></div><div class="field" style="min-width:180px"><label for="infoShuttleCalendarTheme">Tông màu Calendar</label><select id="infoShuttleCalendarTheme"><option value="0">Đại dương · xanh lam</option><option value="1">Rừng xanh · ngọc lục bảo</option><option value="2">Tím hoàng hôn</option><option value="3">Cam san hô</option></select></div><div class="field" style="min-width:180px"><label for="infoShuttleWeatherTheme">Tông màu Thời tiết</label><select id="infoShuttleWeatherTheme"><option value="0">Đại dương · xanh lam</option><option value="1">Rừng xanh · ngọc lục bảo</option><option value="2">Tím hoàng hôn</option><option value="3">Cam san hô</option></select></div></div><div class="row" style="margin-top:14px"><button class="primary" onclick="saveInfoShuttle()">Lưu và áp dụng</button></div><div class="row" style="margin-top:14px"><div class="field" style="flex:2"><label for="waitScreenPackSelect">Theme .packl trên microSD</label><select id="waitScreenPackSelect"><option value="">Mặc định firmware</option></select></div><button type="button" class="ghost" onclick="loadWaitScreenPacks()">Tải lại kho pack</button><button type="button" class="primary" onclick="selectWaitScreenPack(this)">Dùng pack đã chọn</button></div></fieldset><div id="infoShuttleStatus" class="statusline">Đang tải cấu hình.</div><p class="mini-note">Để thêm theme, tạo thư mục <code>/robot/wait-screens/</code> trong trang Thẻ nhớ, rồi tải file <code>.packl</code> vào đó. Pack do MyRobot Studio xuất giới hạn 1 MiB. Thời tiết cập nhật mỗi 15–16 phút khi kết nối máy chủ.</p></article>
                <article class="card">
                    <div class="card-head"><div><h2>Màn hình chính TFT</h2></div><span class="tag">ST7789</span></div>
                    <div class="field"><label for="tft_rotation">Góc xoay</label><select id="tft_rotation"><option value="0">0°</option><option value="90">90° · khuyến nghị</option><option value="180">180°</option><option value="270">270°</option></select></div>
                    <div class="field" style="margin-top:14px"><label for="tft_brightness">Độ sáng: <output id="tftBrightnessValue">75%</output></label><input id="tft_brightness" class="range" type="range" min="1" max="100" step="1" value="75" aria-label="Độ sáng màn hình TFT" disabled oninput="updateTftBrightnessValue(this.value)" onchange="saveTftBrightness()"></div>
                    <button class="primary" onclick="saveTft()" style="margin-top:14px">Áp dụng TFT</button><div id="tftStatus" class="statusline"></div>
                </article>
                <article class="card"><div class="card-head"><div><h2>Màn hình phụ OLED</h2></div><span class="tag">SSD1306</span></div><div class="modes display-modes"><button class="mode" data-mode="0" onclick="chooseMode(0)">Đồng hồ</button><button class="mode" data-mode="1" onclick="chooseMode(1)">Chữ chạy</button><button class="mode" data-mode="2" onclick="chooseMode(2)">Trạng thái</button><button class="mode" data-mode="3" onclick="chooseMode(3)">Tắt</button></div><div class="row"><div class="field" style="flex:2"><label for="oled_text">Nội dung chữ chạy</label><input id="oled_text" maxlength="240" placeholder="Xin chào từ Kỹ Năng Số"></div><div class="field"><label for="oled_speed">Tốc độ</label><select id="oled_speed"><option value="1">Chậm</option><option value="2" selected>Vừa</option><option value="3">Nhanh</option><option value="4">Rất nhanh</option><option value="5">Cực nhanh</option></select></div><div class="field"><label for="oled_font">Cỡ chữ</label><select id="oled_font"><option value="0">Tự động</option><option value="1">Nhỏ</option><option value="2">Lớn</option></select></div></div><div class="row" style="margin-top:12px"><div class="field"><label for="oled_contrast">Độ tương phản: <span id="contrastValue">255</span></label><input id="oled_contrast" class="range" type="range" min="0" max="255" value="255" oninput="$('contrastValue').textContent=this.value"></div><label class="check"><input id="oled_invert" type="checkbox"> Đảo màu</label><div class="field" style="max-width:150px"><label for="oled_rotation">Xoay OLED</label><select id="oled_rotation"><option value="0">0°</option><option value="180">180°</option></select></div></div><div class="row" style="margin-top:14px"><button class="primary" onclick="saveOled()">Lưu cài đặt</button><button class="ghost" onclick="sendOledMessage()">Chạy chữ ngay</button><button class="ghost" onclick="clearOled()">Xóa màn hình</button><button class="ghost" onclick="testOled()">Khởi tạo lại</button></div><div id="oledStatus" class="statusline"></div><p class="display-help">Mẫu trạng thái hiển thị giờ và ngày ở bên trái, Wi-Fi cùng trạng thái robot ở bên phải.</p>
                    <details class="advanced"><summary>Thông số phần cứng OLED</summary><div class="advanced-body"><p>Sơ đồ hiện tại: SDA GPIO1, SCL GPIO2. Chân đã lưu được giữ khi nâng cấp firmware.</p><button type="button" class="ghost" onclick="useOledWiring()">Dùng chân theo sơ đồ</button><div class="row"><div class="field"><label for="oled_addr">Địa chỉ I²C · hex</label><input id="oled_addr" maxlength="2" value="3C"></div><div class="field"><label for="oled_sda">GPIO SDA</label><input id="oled_sda" type="number" value="1"></div><div class="field"><label for="oled_scl">GPIO SCL</label><input id="oled_scl" type="number" value="2"></div></div><div class="row" style="margin-top:10px"><div class="field"><label for="oled_width">Rộng · px</label><input id="oled_width" type="number" value="128"></div><div class="field"><label for="oled_height">Cao · px</label><input id="oled_height" type="number" value="32"></div></div></div></details>
                </article>
                <article class="card wide"><div class="card-head"><div><h2>Mã QR trên TFT</h2></div><span class="tag">QR ĐỘNG</span></div><div class="field"><label for="qr_payload">Nội dung QR · tối đa 256 byte UTF-8</label><textarea id="qr_payload" placeholder="Dán chuỗi hoặc URL cần mã hóa. Để trống để dùng bitmap ngân hàng mặc định."></textarea></div><div class="row" style="margin-top:10px"><div class="field"><label for="qr_caption">Chú thích dưới QR · tối đa 96 byte</label><input id="qr_caption" placeholder="Tên người nhận hoặc ngân hàng"></div><div class="field" style="max-width:150px"><label for="qr_duration">Thời gian hiển thị · giây</label><input id="qr_duration" type="number" min="5" max="120" value="30"></div></div><div class="row" style="margin-top:14px"><button class="primary" onclick="saveQr()">Lưu QR mặc định</button><button class="ghost" onclick="showQr('payment')">Hiện QR đã lưu</button><button class="ghost" onclick="showQr('custom')">Xem thử, không lưu</button><button class="ghost" onclick="showQr('ip')">Hiện QR webserver</button></div><div id="qrStatus" class="statusline"></div><p class="mini-note">Đây là dữ liệu QR, không phải ảnh. Hãy quét thử và xác nhận người nhận trước khi dùng.</p></article>
            </div>
        </section>

        <section class="feature-group" id="sound">
            <div class="group-head"><div><span class="group-kicker">04 · Âm thanh</span><h2>Loa & khởi động</h2></div><span class="group-count">Phát âm thanh · Boot</span></div>
            <div class="group-grid">
                <article class="card"><div class="card-head"><div><h2>Âm lượng loa</h2></div><span class="tag">AUDIO</span></div><label class="control-label" for="speakerVolume">Âm lượng: <b id="speakerVolumeValue">40</b>%</label><input id="speakerVolume" class="range" type="range" min="0" max="100" value="40" oninput="$('speakerVolumeValue').textContent=this.value" onchange="saveVolume()"><div class="row" style="margin-top:10px"><button class="ghost" onclick="changeVolume(-10)">−10</button><button class="ghost" onclick="changeVolume(10)">+10</button><button class="ghost" onclick="loadVolume()">Đọc từ robot</button></div><div id="volumeStatus" class="statusline"></div></article>
                <article class="card"><div class="card-head"><div><h2>Âm thanh khởi động</h2></div><span class="tag">STARTUP</span></div><label class="check"><input id="boot_enabled" type="checkbox" checked> Bật âm thanh khởi động</label><div class="field" style="margin-top:12px"><label for="boot_volume">Âm lượng boot: <span id="boot_volume_value">45</span>%</label><input id="boot_volume" class="range" type="range" min="0" max="100" value="45" oninput="$('boot_volume_value').textContent=this.value"></div><button class="primary" onclick="saveBoot()" style="margin-top:14px">Lưu cài đặt âm thanh</button><div id="bootStatus" class="statusline"></div></article>
                <article class="card wide">
                    <h2>Âm báo theo biểu cảm</h2>

                    <fieldset id="touchSoundControls" style="border:0;padding:0;margin:0">
                        <label for="touchSoundFiles">MP3 · tối đa 1 MiB mỗi tệp</label>
                        <input id="touchSoundFiles" type="file" accept=".mp3,audio/mpeg" multiple>
                        <div id="touchSoundMappings" class="touch-sound-table-wrap" aria-live="polite"><div class="touch-sound-empty">Chọn file MP3 để nghe thử và gán biểu cảm.</div></div>
                        <button id="saveTouchSounds" type="button" class="primary" disabled>Lưu âm báo vào thẻ</button>
                    </fieldset>

                    <div id="touchSoundStatus" class="statusline" role="status"></div>
                </article>
            </div>
        </section>

        <section class="feature-group" id="extensions"><article class="card wide"><h2>Phần mở rộng tùy chọn</h2><p>OLED và VL53L0X áp dụng ngay sau khi lưu. Bluetooth và touch cần khởi động lại robot.</p><div class="edison-channels"><label class="edison-toggle"><input id="extBluetooth" type="checkbox" role="switch"> Bluetooth D1 Mini (UART TX10 / RX21)</label><label class="edison-toggle"><input id="extOled" type="checkbox" role="switch"> OLED phụ (SDA1 / SCL2 hoặc chân đã lưu)</label><label class="edison-toggle"><input id="extTouch" type="checkbox" role="switch"> Touch TTP223 (GPIO20)</label><label class="edison-toggle"><input id="extVl53l0x" type="checkbox" role="switch"> VL53L0X · đo khoảng cách I²C (GPIO42/41)</label></div><p class="mini-note">Tắt VL53L0X sẽ dừng task đo, đóng giao tiếp I²C và ngừng các lần thử khởi tạo lại. Bật lại nếu muốn dùng tránh vật cản hoặc bảo vệ mép bàn.</p><button onclick="saveExtensions()">Lưu phần mở rộng</button><div id="extStatus" class="statusline"></div></article></section>
        <section class="feature-group" id="diagnostics">
            <div class="group-head"><div><span class="group-kicker">06 · Hệ thống</span><h2>Chẩn đoán</h2></div><span class="group-count">Chỉ hoạt động khi bật</span></div>
            <div class="group-grid">
                <article class="card wide">
                    <h2>Giả lập cảm biến chạm</h2>
                    <p>Thử thao tác trên robot mà không cần cắm TTP223. Chạm đôi có thể mở hội thoại hoặc dừng nội dung đang phát. Giữ chạm dừng motor.</p>
                    <fieldset id="touchControls" style="border:0;padding:0;margin:0">
                        <button type="button" onclick="simulateTouch('tap')">Chạm</button>
                        <button type="button" onclick="simulateTouch('double_tap')">Chạm đôi</button>
                        <button type="button" onclick="simulateTouch('hold')">Giữ chạm</button>
                    </fieldset>
                    <div id="touchStatus" class="statusline" role="status"></div>
                </article>
                <article class="card wide"><div class="card-head"><div><h2>Nhật ký chẩn đoán offline</h2><p>Lưu một số sự kiện firmware vào microSD để xem lại khi robot gặp sự cố.</p></div><span class="tag">MICROSD · TÙY CHỌN</span></div><label class="check"><input id="offlineDiagnosticsEnabled" type="checkbox"> Bật lưu sự kiện hệ thống</label><div class="row" style="margin-top:10px"><button class="primary" onclick="saveOfflineDiagnostics()">Lưu lựa chọn</button><span id="offlineDiagnosticsStatus" class="statusline" style="flex:1;margin:0">Đang tải trạng thái…</span></div><p class="mini-note">Chỉ ghi mã sự kiện và mã lỗi; không ghi âm, nội dung hội thoại hay gửi dữ liệu ra mạng. Giới hạn tối đa 64 KiB, tự xoay vòng và dọn log quá 7 ngày. File nằm trong /robot/logs/.</p></article>
                <article class="card wide"><div class="card-head"><div><h2>Console robot</h2><p>Khi tắt, firmware không giữ bộ đệm và không gửi log qua web.</p></div><span class="tag">OPT-IN</span></div><div class="console-actions"><button id="logToggle" class="primary" onclick="toggleLogs()">Bật xem console</button><button class="ghost" onclick="clearLogs()">Xóa màn hình</button><span id="logStatus" class="statusline" style="margin:0">Đang tắt.</span></div><pre id="consoleLog" class="console" aria-live="polite"></pre><p class="mini-note">Chỉ hiện log phát sinh từ lúc kết nối; tự ngắt khi rời trang.</p></article>
            </div>
        </section>
    </section>    <div class="footer">KyNangSo Robot · tenclass.net transport · board-local control panel</div>
</main>
<button id="chatOpen" aria-label="Chat với robot" aria-haspopup="dialog"><svg viewBox="0 0 24 24"><path d="M21 11a9 8 0 0 1-12 7.6L4 21l1.4-5A9 8 0 1 1 21 11Z"/><path d="M8 11h.1m3.9 0h.1m3.9 0h.1"/></svg></button>
<dialog id="chatSheet" aria-labelledby="chatTitle">
  <div class="chat-body">
    <div class="chat-head"><strong id="chatTitle">Chat với robot</strong><fieldset id="chatTouchControls" class="chat-touch-controls" aria-label="Giả lập cảm biến chạm"><button class="chat-touch-button" type="button" title="Gửi thao tác chạm" aria-label="Chạm robot" onclick="simulateTouch('tap','chatTouchStatus','chatTouchControls')">Chạm</button><button class="chat-touch-button" type="button" title="Gửi thao tác chạm đôi để dừng hoặc thoát hội thoại" aria-label="Chạm đôi để đưa robot về nghỉ" onclick="simulateTouch('double_tap','chatTouchStatus','chatTouchControls')">Chạm đôi</button></fieldset><button id="chatClose" aria-label="Đóng">×</button></div>
    <div id="chatTouchStatus" class="chat-touch-status" role="status" aria-live="polite"></div>
    <div id="thread" role="log" aria-label="Hội thoại"><div id="chatEmpty">Bạn muốn hỏi robot điều gì?</div></div>
    <div id="promptStatus" class="statusline" role="status"></div>
    <div class="composer"><textarea id="prompt" rows="2" maxlength="1000" aria-label="Tin nhắn" placeholder="Tin nhắn"></textarea><button class="primary" id="sendPromptButton" aria-label="Gửi" onclick="sendPrompt()">↑</button></div>
  </div>
</dialog>
<script>
    function showLocalAddress(host) {
        const link = document.getElementById('localAddressLink');
        document.getElementById('localAddress').hidden = !host;
        if (host) {
            link.href = 'http://' + host;
            link.textContent = host;
        }
    }
    const $=id=>document.getElementById(id); let selectedMode=0, logSocket=null;
    function say(id,text,good=false){$(id).textContent=text;$(id).className='statusline'+(good?' good':'')}
    function sayError(id,text){$(id).textContent=text;$(id).className='statusline bad'}
    async function json(url,options={}){const r=await fetch(url,options);const text=await r.text();let d={};try{d=text?JSON.parse(text):{}}catch(_){d={error:text}}if(!r.ok)throw new Error(d.error||'HTTP '+r.status);return d}
    function showOfflineDiagnostics(d){$('offlineDiagnosticsEnabled').checked=!!d.enabled;const card=d.sd_state==='mounted'?'microSD sẵn sàng':('microSD: '+d.sd_state+(d.enabled?' · chưa ghi được log':''));const dropped=Number(d.dropped||0);say('offlineDiagnosticsStatus',(d.enabled?'Đang bật':'Đang tắt')+' · '+card+' · sự kiện bị bỏ: '+dropped,d.enabled&&d.sd_state==='mounted')}
    async function loadOfflineDiagnostics(){try{showOfflineDiagnostics(await json('/api/diagnostics'))}catch(e){say('offlineDiagnosticsStatus','Không đọc được trạng thái: '+e.message)}}
    async function saveOfflineDiagnostics(){const enabled=$('offlineDiagnosticsEnabled').checked;try{showOfflineDiagnostics(await json('/api/diagnostics',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({enabled})}))}catch(e){say('offlineDiagnosticsStatus',e.message)}}
    function chooseMode(mode){selectedMode=mode;document.querySelectorAll('.mode').forEach(b=>b.classList.toggle('active',Number(b.dataset.mode)===mode));}
    function appendLog(text){const box=$('consoleLog');box.textContent+=text;if(box.textContent.length>24000)box.textContent=box.textContent.slice(-20000);box.scrollTop=box.scrollHeight}
    function clearLogs(){$('consoleLog').textContent=''}
    function facePayload(){return {eyes:$('faceEyes').checked,animation:$('faceAnimation').checked,follow_emotion:$('faceFollow').checked,motion:$('faceMotion').checked,intensity:Number($('faceIntensity').value),idle_emotion:Number($('faceIdle').value)}}
    function showFaceConfig(d){$('faceEyes').checked=d.eyes;$('faceAnimation').checked=d.animation;$('faceFollow').checked=d.follow_emotion;$('faceMotion').checked=d.motion;$('faceIntensity').value=d.intensity;$('faceIntensityValue').textContent=d.intensity;$('faceIdle').value=d.idle_emotion}
    async function loadFace(){try{showFaceConfig(await json('/api/face_config'));$('faceControls').disabled=false;say('faceStatus','Đã tải cấu hình đã lưu.',true)}catch(e){say('faceStatus','Không tải được cấu hình cảm xúc: '+e.message)}}
    async function saveFace(){const payload=facePayload();$('faceControls').disabled=true;try{showFaceConfig(await json('/api/face_config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(payload)}));say('faceStatus','Đã lưu vào chip và áp dụng.',true)}catch(e){say('faceStatus',e.message)}finally{$('faceControls').disabled=false}}
    function setEmotionMotion(enabled){$('faceMotion').checked=enabled;saveFace()}
    function infoShuttlePayload(){return {enabled:$('infoShuttleEnabled').checked,random:$('infoShuttleRandom').checked,show_face:$('infoShuttleFace').checked,show_schedule:$('infoShuttleSchedule').checked,show_weather:$('infoShuttleWeather').checked,interval_seconds:Number($('infoShuttleInterval').value),color_theme:Number($('infoShuttleWeatherTheme').value),calendar_theme:Number($('infoShuttleCalendarTheme').value),weather_location:$('infoShuttleLocation').value.trim()}}
    function showInfoShuttle(d){$('infoShuttleEnabled').checked=d.enabled;$('infoShuttleRandom').checked=d.random;$('infoShuttleFace').checked=d.show_face;$('infoShuttleSchedule').checked=d.show_schedule;$('infoShuttleWeather').checked=d.show_weather;$('infoShuttleInterval').value=d.interval_seconds;$('infoShuttleWeatherTheme').value=d.color_theme??0;$('infoShuttleCalendarTheme').value=d.calendar_theme??0;$('infoShuttleLocation').value=d.weather_location||'Phường Đông Hưng Thuận, Hồ Chí Minh'}
    async function loadInfoShuttle(){try{showInfoShuttle(await json('/api/info_shuttle'));$('infoShuttleControls').disabled=false;say('infoShuttleStatus','Đã tải cấu hình đã lưu.',true);await loadWaitScreenPacks()}catch(e){say('infoShuttleStatus','Không tải được cấu hình: '+e.message)}}
    async function saveInfoShuttle(){const controls=$('infoShuttleControls');controls.disabled=true;try{showInfoShuttle(await json('/api/info_shuttle',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(infoShuttlePayload())}));say('infoShuttleStatus','Đã lưu và áp dụng cấu hình.',true)}catch(e){say('infoShuttleStatus',e.message)}finally{controls.disabled=false}}
    async function loadWaitScreenPacks(){try{const d=await json('/api/wait_screen_packs');const select=$('waitScreenPackSelect');const active=d.active_id||'';select.replaceChildren(new Option('Mặc định firmware',''));for(const pack of d.packs||[])select.add(new Option(pack.name+' · '+(pack.size/1024).toFixed(0)+' KiB',pack.id));select.value=Array.from(select.options).some(option=>option.value===active)?active:'';if(d.truncated)say('infoShuttleStatus','Kho có nhiều tệp; danh sách đang giới hạn 240 mục đầu.',false);else if(d.message)say('infoShuttleStatus',d.message,!d.available||!!d.packs?.length)}catch(e){say('infoShuttleStatus','Không đọc được kho pack: '+e.message)}}
    async function selectWaitScreenPack(button){const select=$('waitScreenPackSelect');if(button)button.disabled=true;try{await json('/api/wait_screen_packs',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({action:'select',id:select.value})});say('infoShuttleStatus',select.value?'Đã chọn theme .packl. Thẻ thời tiết sẽ dùng bố cục mới.':'Đã quay về giao diện thời tiết mặc định.',true);await loadWaitScreenPacks()}catch(e){say('infoShuttleStatus',e.message)}finally{if(button)button.disabled=false}}
    async function previewEmotion(preset){try{const d=await json('/api/emotion/preview',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({preset})});say('faceStatus',d.result,true)}catch(e){say('faceStatus',e.message)}}
    async function previewFace(){try{const d=await json('/api/face/preview',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({emotion:Number($('faceIdle').value)})});say('faceStatus',d.result,true)}catch(e){say('faceStatus',e.message)}}
    async function stopEmotionMotion(){try{await json('/api/stop',{method:'POST'});say('faceStatus','Đã dừng robot.',true)}catch(e){say('faceStatus',e.message)}}
    function toggleLogs(){
        if(logSocket){logSocket.close();return}
        const scheme=location.protocol==='https:'?'wss':'ws';
        const socket=new WebSocket(scheme+'://'+location.host+'/api/logs');
        logSocket=socket;let ready=false,failure='';
        $('logToggle').disabled=true;say('logStatus','Đang kết nối...');
        const timer=setTimeout(()=>{if(logSocket!==socket||ready)return;failure='Robot chưa xác nhận bật nhật ký. Hãy kiểm tra firmware.';say('logStatus',failure);socket.close()},5000);
        socket.onopen=()=>{if(logSocket!==socket)return;$('logToggle').disabled=false;$('logToggle').textContent='Tắt xem console';say('logStatus','Đang chờ robot bật nhật ký...');socket.send('start')};
        socket.onmessage=e=>{if(logSocket!==socket)return;if(e.data==='{"type":"log_ready"}'){ready=true;clearTimeout(timer);say('logStatus','Đang đồng bộ log trực tiếp.',true);appendLog('--- Đã kết nối nhật ký console; đang chờ log mới ---\n');return}appendLog(e.data)};
        socket.onerror=()=>{if(logSocket!==socket)return;failure='Không mở được kênh console';say('logStatus',failure)};
        socket.onclose=e=>{clearTimeout(timer);if(logSocket!==socket)return;logSocket=null;$('logToggle').disabled=false;$('logToggle').textContent='Bật xem console';say('logStatus',failure||(e.wasClean?'Đang tắt.':'Mất kết nối nhật ký (mã '+e.code+').'))};
    }
    async function saveExtensions(){
        try{
            const d=await json('/api/extensions',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({bluetooth:$('extBluetooth').checked,oled:$('extOled').checked,touch:$('extTouch').checked,vl53l0x:$('extVl53l0x').checked})});
            $('extVl53l0x').disabled=d.vl53l0x_supported===false;
            const sensorText=d.vl53l0x_supported===false?' VL53L0X chưa được biên dịch vào firmware.':(d.vl53l0x?' Task cảm biến đã bật.':' Đã dừng task VL53L0X và ngắt I²C.');
            const message=(d.bluetooth_supported===false?'Đã lưu OLED/touch. Bluetooth D1 Mini chưa được bật trong firmware.':'Đã lưu. OLED áp dụng ngay; Bluetooth và touch cần khởi động lại robot.')+sensorText;
            say('extStatus',message,true);
            setTimeout(refreshOledStatus,800);await loadDistanceSafety()
        }catch(e){say('extStatus',e.message)}
    }
    async function load(){
        loadOfflineDiagnostics();
        try{const d=await json('/api/extensions');const btSupported=d.bluetooth_supported!==false,vl53Supported=d.vl53l0x_supported!==false;$('extBluetooth').disabled=!btSupported;$('extBluetooth').checked=btSupported&&d.bluetooth;$('extOled').checked=d.oled;$('extTouch').checked=d.touch;$('extVl53l0x').disabled=!vl53Supported;$('extVl53l0x').checked=vl53Supported&&!!d.vl53l0x;if(!btSupported||!vl53Supported)say('extStatus',(!btSupported?'Bluetooth D1 Mini chưa được bật trong firmware. ':'')+(!vl53Supported?'VL53L0X chưa được biên dịch vào firmware. ':'')+'Công tắc tương ứng được khóa an toàn.')}catch(e){say('extStatus',e.message)}
        loadVolume();
        loadFace();
        loadEdison();
        loadInfoShuttle();
        loadDistanceSafety();
        try{const d=await json('/api/config');$('steps').value=d.steps;$('delay').value=d.delay_ms;$('swap_motor_channels').checked=!!d.swap_motor_channels;$('left_inv').checked=!!d.left_inverted;$('right_inv').checked=!!d.right_inverted;$('left_power').value=d.left_power??100;$('right_power').value=d.right_power??100;const motion=updateMotionLimit();if(motion&&motion.limited)say('motorStatus','Cấu hình cũ vượt 10 giây; đã giới hạn độ dài trên trang. Lưu cấu hình để ghi lại giá trị an toàn.')}catch(e){say('motorStatus',e.message)}
        try{const d=await json('/api/oled_config');$('oled_addr').value=d.addr;$('oled_sda').value=d.sda;$('oled_scl').value=d.scl;$('oled_width').value=d.width;$('oled_height').value=d.height;$('oled_rotation').value=d.rotation;$('oled_text').value=d.text||'';$('oled_speed').value=d.speed||2;$('oled_font').value=d.font_size||0;$('oled_contrast').value=d.contrast??255;$('contrastValue').textContent=$('oled_contrast').value;$('oled_invert').checked=!!d.invert;chooseMode(Number(d.mode||0));showOledConnection(d)}catch(e){say('oledStatus',e.message)}
        try{const d=await json('/api/tft_config');$('tft_rotation').value=d.rotation;$('tft_brightness').disabled=!d.brightness_available;if(Number.isInteger(d.brightness)){$('tft_brightness').value=d.brightness;updateTftBrightnessValue(d.brightness)}}catch(e){say('tftStatus',e.message)}
        try{const d=await json('/api/boot_config');$('boot_enabled').checked=!!d.enabled;$('boot_volume').value=d.volume;$('boot_volume_value').textContent=d.volume}catch(e){say('bootStatus',e.message)}
        try{const d=await json('/api/qr_config');$('qr_payload').value=d.payload||'';$('qr_caption').value=d.caption||'';say('qrStatus',d.valid?(d.source==='custom'?'Đang dùng QR tùy chỉnh':'Đang dùng bitmap ngân hàng cũ'):'Cấu hình QR lỗi: lưu lại trước khi dùng',!!d.valid)}catch(e){say('qrStatus',e.message)}
        poll();
    }
    async function poll(){if(joystickPointer!==null){setTimeout(poll,2500);return}try{const d=await json('/api/status');$('dot').classList.toggle('ok',!!d.wifi_connected);$('connection').textContent=d.wifi_connected?'Đã kết nối':'Mất kết nối';showLocalAddress(d.local_hostname);$('ipStat').textContent=d.ip||'-';$('state').textContent=d.state||'-';$('heap').textContent=d.free_heap?Math.round(d.free_heap/1024)+' KB':'-'}catch(_){$('connection').textContent='Không truy cập được'}setTimeout(poll,2500)}
    function updateMotionLimit(){const delayMs=Number($('delay').value),stepsInput=$('steps'),note=$('motionLimitNote');if(!Number.isInteger(delayMs)||delayMs<1||delayMs>100){note.textContent='Thời gian mỗi đơn vị phải từ 1 đến 100 ms.';return null}const maxSteps=Math.floor(10000/delayMs),requested=Number(stepsInput.value);if(!Number.isInteger(requested)||requested<1){note.textContent='Độ dài lệnh phải là số nguyên dương.';return null}const limited=requested>maxSteps,steps=limited?maxSteps:requested;if(limited)stepsInput.value=String(steps);stepsInput.max=String(maxSteps);note.textContent=limited?'Đã giới hạn từ '+requested+' xuống '+steps+' đơn vị để không vượt quá 10 giây. Lưu cấu hình motor để ghi lại.':'Thời lượng ước tính: '+(steps*delayMs)+' ms · tối đa '+maxSteps+' đơn vị ở mức này (10 giây).';return {steps,delay_ms:delayMs,limited}}
    $('steps').addEventListener('input',updateMotionLimit);$('delay').addEventListener('input',updateMotionLimit);
    async function simulateTouch(gesture, statusId='touchStatus', controlsId='touchControls') {
        const controls = $(controlsId), status = $(statusId);
        if (controls.disabled) return;
        controls.disabled = true;
        try {
            await json('/api/touch', {method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify({gesture})});
            const message = statusId === 'chatTouchStatus'
                ? (gesture === 'double_tap' ? 'Đã gửi chạm đôi đến robot.' : 'Đã gửi chạm đến robot.')
                : 'Robot đã nhận thao tác giả lập.';
            if (statusId === 'chatTouchStatus') {
                status.textContent = message;
                status.className = 'chat-touch-status good';
            } else say(statusId, message, true);
        } catch (error) {
            if (statusId === 'chatTouchStatus') {
                status.textContent = error.message;
                status.className = 'chat-touch-status bad';
            } else say(statusId, error.message);
        } finally {
            controls.disabled = false;
        }
    }
    const joystick = $('joystick');
    const edisonControls = {enabled:'edisonEnabled', warm_enabled:'edisonWarm', cool_enabled:'edisonCool'};
    const edisonModeButtons = [...document.querySelectorAll('[data-edison-mode]')];
    function showEdison(config) {
        for (const [field, id] of Object.entries(edisonControls))
            $(id).checked = config[field];
        say('edisonStatus', config.enabled ? 'Công tắc tổng đang bật.' : 'Cả hai đèn đang tắt.', true);
    }
    function lockEdison(locked) {
        for (const id of Object.values(edisonControls))
            $(id).disabled = locked;
        for (const button of edisonModeButtons)
            button.disabled = locked || !$('edisonEnabled').checked;
    }
    for (const button of edisonModeButtons) {
        button.addEventListener('click', async () => {
            const mode = button.dataset.edisonMode;
            lockEdison(true);
            try {
                const result = await json('/api/edison', {
                    method:'POST', headers:{'Content-Type':'application/json'},
                    body:JSON.stringify({mode})
                });
                showEdison(result);
                say('edisonPreviewStatus', mode === 'auto' ? 'Đã về tự động.' : 'Robot đã nhận lệnh phát hiệu ứng.', true);
            } catch (error) {
                say('edisonPreviewStatus', error.message);
            } finally {
                lockEdison(false);
            }
        });
    }
    async function loadEdison() {
        try {
            showEdison(await json('/api/edison'));
            lockEdison(false);
        } catch (error) {
            say('edisonStatus', error.message);
        }
    }
    async function saveEdison(toggle, field) {
        lockEdison(true);
        try {
            const result = await json('/api/edison', {
                method:'POST', headers:{'Content-Type':'application/json'},
                body:JSON.stringify({[field]:toggle.checked})
            });
            showEdison(result);
        } catch (error) {
            toggle.checked = !toggle.checked;
            say('edisonStatus', error.message);
        } finally {
            lockEdison(false);
        }
    }
    const joystickStick = $('joystickStick');
    let joystickPointer = null, joystickTimer = 0, joystickSocket = null;
    let joystickX = 0, joystickY = 0;
    const joystickPending = [];
    let joystickLastRejection = '';
    let joystickConnectDeadline = 0;
    let joystickReadyDeadline = 0;
    function releaseJoystick(message = 'Đã nhả joystick.') {
        if (joystickPointer === null && !joystickSocket) return;
        const wasDriving = joystickPointer !== null;
        joystickPointer = null;
        joystickLastRejection = '';
        clearInterval(joystickTimer);
        joystickStick.style.transform = 'translate(-50%,-50%)';
        say('moveStatus', message);
        const socket = joystickSocket;
        joystickSocket = null;
        if (socket) {
            if (wasDriving && socket.readyState === WebSocket.OPEN)
                socket.send(new Uint8Array([100, 100]));
            socket.close();
        }
    }
    function positionJoystick(event) {
        const area = joystick.getBoundingClientRect();
        const radius = area.width * .3;
        let x = (event.clientX - area.left - area.width / 2) / radius;
        let y = (event.clientY - area.top - area.height / 2) / radius;
        const scale = Math.max(1, Math.hypot(x, y));
        x /= scale; y /= scale;
        joystickX = Math.round(x * 100);
        joystickY = Math.round(-y * 100);
        joystickStick.style.transform = 'translate(-50%,-50%) translate(' +
            (x * radius) + 'px,' + (y * radius) + 'px)';
    }
    function refreshJoystick(socket) {
        if (joystickSocket !== socket) return;
        const now = performance.now();
        if (joystickPointer === null && socket.readyState === WebSocket.OPEN &&
            now >= joystickReadyDeadline) {
            releaseJoystick('Chế độ lái đã nghỉ.');
            return;
        }
        if (socket.readyState === WebSocket.CONNECTING && now >= joystickConnectDeadline ||
            joystickPending.length > 0 && now - joystickPending[0] >= 300) {
            releaseJoystick('Robot không phản hồi joystick. Hãy giữ lại để lái.');
            return;
        }
        if (joystickPointer === null || socket.readyState !== WebSocket.OPEN || socket.bufferedAmount !== 0 ||
            joystickPending.length >= 3) return;
        joystickPending.push(now);
        socket.send(new Uint8Array([joystickX + 100, joystickY + 100]));
    }

    function connectJoystick() {
        const socket = new WebSocket('ws://' + location.host + '/api/joystick/stream');
        joystickSocket = socket;
        joystickPending.length = 0;
        joystickLastRejection = '';
        joystickConnectDeadline = performance.now() + 1500;
        const disconnected = () => {
            if (joystickSocket === socket)
                releaseJoystick('Mất kết nối joystick. Hãy giữ lại để lái.');
        };
        socket.addEventListener('error', disconnected);
        socket.addEventListener('close', disconnected);
        socket.addEventListener('open', () => {
            if (joystickSocket !== socket) return;
            joystickReadyDeadline = performance.now() + 5000;
            if (joystickPointer === null)
                say('moveStatus', 'Sẵn sàng lái. Giữ và kéo joystick.', true);
            refreshJoystick(socket);
        });
        socket.addEventListener('message', event => {
            if (joystickSocket !== socket || !['1', 'H', 'U', 'E'].includes(event.data)) return;
            if (joystickPending.length && performance.now() - joystickPending[0] >= 300) {
                releaseJoystick('Phản hồi joystick đến quá muộn. Hãy nhấn lại để lái.');
                return;
            }
            joystickPending.shift();
            if (event.data !== '1') {
                const messages = {
                    H: 'Bảo vệ VL53L0X đang chặn hướng tiến/xoay. Kéo joystick lùi để rời mép hoặc vật cản.',
                    U: 'Cảm biến khoảng cách chưa sẵn sàng hoặc đang hiệu chuẩn; lệnh này bị khóa an toàn.',
                    E: 'Bộ điều khiển động cơ từ chối lệnh. Kiểm tra cấu hình motor và console robot.'
                };
                if (joystickLastRejection !== event.data)
                    say('moveStatus', messages[event.data]);
                joystickLastRejection = event.data;
                return;
            }
            joystickLastRejection = '';
            say('moveStatus', 'Đang điều khiển joystick.', true);
        });
        joystickTimer = setInterval(() => refreshJoystick(socket), 100);
    }
    joystick.addEventListener('contextmenu', event => event.preventDefault());
    joystick.addEventListener('dragstart', event => event.preventDefault());
    joystick.addEventListener('pointerdown', event => {
        if (event.button !== 0 || joystickPointer !== null) return;
        event.preventDefault();
        joystickPointer = event.pointerId;
        joystick.setPointerCapture(event.pointerId);
        positionJoystick(event);
        say('moveStatus', 'Đang kết nối joystick…');
        if (joystickSocket) refreshJoystick(joystickSocket);
        else connectJoystick();
    });
    joystick.addEventListener('pointermove', event => {
        if (event.pointerId === joystickPointer) positionJoystick(event);
    });
    const joystickEndMessages = {
        pointerup: 'Đã nhả joystick.',
        pointercancel: 'Trình duyệt đã hủy thao tác kéo joystick.',
        lostpointercapture: 'Joystick mất theo dõi thao tác kéo.'
    };
    for (const [name, message] of Object.entries(joystickEndMessages))
        joystick.addEventListener(name, event => {
            if (event.pointerId === joystickPointer) releaseJoystick(message);
        });
    window.addEventListener('blur', () => releaseJoystick('Cửa sổ mất tiêu điểm.'));
    window.addEventListener('pagehide', () => releaseJoystick('Đã rời trang điều khiển.'));
    document.addEventListener('visibilitychange', () => {
        if (document.hidden) releaseJoystick('Trang điều khiển đã bị ẩn.');
    });
    async function runRoutine(routine){say('routineStatus','Đang chạy '+routine+'...');try{const d=await json('/api/routine',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({routine})});say('routineStatus',d.result||'Đã bắt đầu',true)}catch(e){sayError('routineStatus',e.message)}}
    {
      const get = id => document.getElementById(id);
      const kinds = {
        move: ['🛞 Bánh xe','#67dbff',['Tiến','Lùi','Trái','Phải'],30000],
        face: ['😊 Khuôn mặt','#ffb1d5',['Bình thường','Vui','Buồn','Giận','Ngạc nhiên','Buồn ngủ','Bối rối','Lắng nghe','Cười','Yêu','Chóng mặt','Xao nhãng','Tinh nghịch','Tự tin','Ngáp','Vui đùa','Ngon','Khóc','Ngượng','Ngầu'],5000],
        light: ['✨ Edison','#ffdd81',['Vàng cam','Xanh dương','Ăn mừng'],5000],
        wait: ['⏳ Chờ','#bcaaff',[],5000]
      };
      let steps = [];
      function length() {
        const seconds = steps.reduce((sum, step) => sum + step.duration, 0) / 1000;
        get('scriptPreview').disabled = !steps.length || seconds > 60;
        get('scriptLength').textContent = steps.length
          ? steps.length + ' khối · ' + seconds.toFixed(1) + ' giây'
          : 'Thêm một khối ở trên để bắt đầu.';
      }
      function render() {
        get('scriptBlocks').replaceChildren(...steps.map((step, index) => {
          const [label, color, options, max] = kinds[step.action];
          const block = document.createElement('li');
          block.style.setProperty('--block', color);
          const title = document.createElement('strong');
          const number = document.createElement('span');
          number.className = 'script-step';
          number.textContent = index + 1;
          title.append(number, label);
          block.append(title);
          if (options.length) {
            const select = document.createElement('select');
            select.setAttribute('aria-label', label);
            options.forEach((option, value) => select.add(new Option(option, value)));
            select.value = step.value;
            select.onchange = () => step.value = Number(select.value);
            block.append(select);
          }
          const duration = document.createElement('input');
          Object.assign(duration, {type:'number', min:0.1, max:max / 1000, step:0.1, value:step.duration / 1000});
          duration.setAttribute('aria-label', 'Thời lượng bước ' + (index + 1) + ' tính bằng giây');
          duration.onchange = () => {
            step.duration = Math.min(max, Math.max(100, Math.round((Number(duration.value) || 0.1) * 10) * 100));
            duration.value = step.duration / 1000;
            length();
          };
          block.append(duration, ' giây');
          for (const [icon, name, offset] of [['↑','Đưa lên',-1],['↓','Đưa xuống',1],['×','Xóa',0]]) {
            const button = document.createElement('button');
            button.type = 'button';
            button.textContent = icon;
            button.setAttribute('aria-label', name + ' khối ' + (index + 1));
            const next = index + offset;
            button.disabled = next < 0 || next >= steps.length;
            button.onclick = () => {
              if (!offset) steps.splice(index, 1);
              else [steps[index], steps[next]] = [steps[next], steps[index]];
              render();
            };
            block.append(button);
          }
          return block;
        }));
        length();
      }
      async function command(op, extra = {}) {
        const data = await json('/api/routine', {method:'POST', headers:{'Content-Type':'application/json'},
          body:JSON.stringify({routine:'script', op, ...extra})});
        if (!data.ok) throw new Error(data.message || 'Không thực hiện được.');
        return data;
      }
      async function refresh() {
        const result = await command('list');
        get('scriptSaved').replaceChildren(new Option('Chọn bài', ''),
          ...result.data.map(name => new Option(name, name)));
      }
      function bind(id, run) {
        get(id).onclick = async () => {
          get(id).disabled = true;
          try { await run(); } catch (error) { get('scriptStatus').textContent = error.message; }
          finally { get(id).disabled = false; }
        };
      }
      get('scriptPalette').onclick = event => {
        const action = event.target.closest('button[data-block]')?.dataset.block;
        if (!kinds[action]) return;
        if (steps.length >= 24) {
          get('scriptStatus').textContent = 'Bài diễn chứa tối đa 24 khối.';
          return;
        }
        steps.push({action, value:0, duration:action === 'move' ? 400 : 1000});
        render();
      };
      bind('scriptRefresh', refresh);
      bind('scriptSave', async () => {
        const name = get('scriptName').value.trim();
        const result = await command('save', {name, steps});
        get('scriptStatus').textContent = result.message;
        await refresh();
        get('scriptSaved').value = name;
      });
      bind('scriptLoad', async () => {
        const name = get('scriptSaved').value;
        const result = await command('load', {name});
        steps = result.data;
        get('scriptName').value = name;
        get('scriptStatus').textContent = 'Đã mở bài. Đặt mã mới để lưu phiên bản chỉnh sửa.';
        render();
      });
      bind('scriptPlay', async () => {
        get('scriptStatus').textContent = (await command('play', {name:get('scriptSaved').value})).message;
      });
      get('scriptPreview').onclick = async () => {
        get('scriptPreview').disabled = true;
        try {
          await command('preview', {steps});
          get('scriptStatus').textContent = 'Robot đang chạy thử bản đang soạn.';
        } catch (error) {
          get('scriptStatus').textContent = error.message;
        } finally {
          length();
        }
      };
      bind('scriptStop', async () => {
        get('scriptStatus').textContent = (await command('stop')).message;
      });
      get('scriptSavedPanel').addEventListener('toggle', () => {
        if (get('scriptSavedPanel').open) refresh().catch(error => get('scriptStatus').textContent = error.message);
      });
      render();
    }
    async function stopRobot(){releaseJoystick();try{await json('/api/stop',{method:'POST'});say('routineStatus','Đã dừng hành vi.',true)}catch(e){sayError('routineStatus',e.message)}}
    async function saveMotor(){const command=updateMotionLimit();if(!command){say('motorStatus','Kiểm tra lại độ dài lệnh và thời gian mỗi đơn vị.');return}if(!$('left_power').reportValidity()||!$('right_power').reportValidity())return;try{const d=await json('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({steps:command.steps,delay_ms:command.delay_ms,swap_motor_channels:$('swap_motor_channels').checked,left_inverted:$('left_inv').checked,right_inverted:$('right_inv').checked,left_power:Number($('left_power').value),right_power:Number($('right_power').value)})});say('motorStatus',d.result||'Đã lưu',true)}catch(e){say('motorStatus',e.message)}}
    let distanceRequest=0,distancePollTimer=null,distanceSensorReady=false,distanceCalibrationState='idle',distanceSensorSupported=false,distanceExtensionEnabled=false;
    function updateDistanceControls(){const desk=$('distanceMode').value==='desk',unavailable=!distanceSensorSupported||!distanceExtensionEnabled;$('distanceEnabled').disabled=unavailable;$('distanceMode').disabled=unavailable;$('distanceObstacle').disabled=unavailable||desk;$('distanceEdgeMargin').disabled=unavailable;$('saveDistanceConfigButton').disabled=unavailable||distanceCalibrationState==='running';$('calibrateDeskButton').disabled=unavailable||!desk||!distanceSensorReady||distanceCalibrationState==='running';['exploreSpeed','wheelTrack','edgeTurnAngle'].forEach(id=>$(id).disabled=unavailable);['edgeRetreatMin','edgeRetreatMax','edgeClearance'].forEach(id=>$(id).disabled=unavailable||!desk);updateExploreMotionEstimate()}
    function updateExploreMotionEstimate(){const desk=$('distanceMode').value==='desk',speed=Math.max(1,Number($('exploreSpeed').value)||80),track=Number($('wheelTrack').value)||100,angle=Number($('edgeTurnAngle').value)||240,turnMs=Math.ceil(angle*Math.PI*track*1000/(360*speed));if(!desk){const minMs=Math.ceil(60*1000/speed),maxMs=Math.ceil(150*1000/speed);$('exploreMotionEstimate').textContent=`Ước tính tránh vật cản: lùi 60–150 mm (${minMs}–${maxMs} ms); góc xoay ${turnMs} ms cho khoảng ${angle}°. Nếu còn vật cản, robot thử tối đa 4 cung lùi ngẫu nhiên trái/phải.`;return}const min=Number($('edgeRetreatMin').value)||180,max=Number($('edgeRetreatMax').value)||300,clearance=Number($('edgeClearance').value)||700,requiredGap=Math.ceil(speed*clearance/1000),availableGap=max-min;const warning=availableGap<requiredGap?` Cảnh báo: khoảng lùi tối đa cần lớn hơn tối thiểu ít nhất ${requiredGap} mm để xác nhận mặt bàn (hiện ${availableGap} mm).`:'';$('exploreMotionEstimate').textContent=`Ước tính: lùi ${Math.ceil(min*1000/speed)}–${Math.ceil(max*1000/speed)} ms; xác nhận mặt bàn ${clearance} ms; xoay ${turnMs} ms cho khoảng ${angle}° (các lần gặp nguy hiểm lặp có thể tăng tối đa đến 300°).${warning}`}
    function showDistanceStatus(d){
        const wasCalibrating=distanceCalibrationState==='running';
        distanceSensorSupported=d.supported!==false;distanceExtensionEnabled=!!d.extension_enabled;distanceSensorReady=!!d.sensor_ready;distanceCalibrationState=d.calibration_state||'idle';
        $('distanceRange').textContent=d.reading_valid?`${d.range_mm} mm · ${d.age_ms} ms`:d.state==='baseline_mismatch'?`${d.raw_mm} mm · ${d.age_ms} ms`:'—';
        $('distanceSensorState').textContent=!distanceSensorSupported?'Chưa có trong firmware':!distanceExtensionEnabled?'Đã tắt':d.sensor_ready?((d.reading_valid||d.state==='baseline_mismatch')?'Sẵn sàng':d.driver_error?'Lỗi đọc':d.range_status>0?'Mẫu bị loại':'Đang lấy mẫu'):'Chưa sẵn sàng';
        const stateNames={baseline_mismatch:'Lệch mốc bàn',confirming:'Đang xác nhận',clear:'Thông thoáng',obstacle:'Vật cản',table_edge:'Mép bàn',calibrating:'Đang hiệu chuẩn',calibration_required:'Cần hiệu chuẩn',reading_unavailable:'Mất số đo',sensor_unavailable:'Cảm biến lỗi',monitoring:'Đang theo dõi'};
        $('distanceSafetyState').textContent=!distanceSensorSupported?'Không hỗ trợ':!distanceExtensionEnabled?'Đã tắt hoàn toàn':d.enabled?(stateNames[d.state]||d.state):'Đang tắt';
        const failed=d.calibration_state==='failed', desk=d.mode==='desk';
        const info=[];
        if(desk && d.extension_enabled){
            if(d.calibrated && d.desk_baseline_mm>0){
                info.push(`Mốc bàn ${d.desk_baseline_mm} mm`,`Mép khi trên ${d.desk_baseline_mm+d.edge_margin_mm} mm`);
            }else info.push('Đặt robot trên bánh ở độ cao chạy thực tế rồi hiệu chuẩn.');
        }
        if(d.extension_enabled && d.age_ms>=0){
            if(d.driver_error)info.push(`Lỗi driver ${d.driver_error}`);
            else if(d.range_status>=0)info.push(`Mẫu gốc ${d.raw_mm} mm (RangeStatus ${d.range_status})`);
        }
        $('distanceDiagnostic').textContent=info.join(' · ');
        $('distanceMessage').textContent=d.message;
        $('distanceMessage').classList.toggle('good',d.enabled&&d.state==='clear');
        if(failed)say('distanceConfigStatus','Hiệu chuẩn thất bại. Kiểm tra tín hiệu, đặt robot đứng yên và thử lại.');
        else if(distanceCalibrationState==='running')say('distanceConfigStatus','Đang hiệu chuẩn mặt bàn…');
        else if(wasCalibrating)say('distanceConfigStatus',d.calibration_state==='success'?`Đã hiệu chuẩn tại ${d.desk_baseline_mm} mm.`:'',d.calibration_state==='success');
        updateDistanceControls();
    }
    async function refreshDistanceStatus(){
        const request=++distanceRequest;
        const d=await json('/api/distance');
        if(request===distanceRequest)showDistanceStatus(d);
    }
    function scheduleDistancePoll(){
        clearTimeout(distancePollTimer);
        if(distanceSensorSupported&&distanceExtensionEnabled&&!document.hidden)
            distancePollTimer=setTimeout(pollDistanceStatus,$('distanceRange').getClientRects().length?300:1500);
    }
    document.addEventListener('visibilitychange',scheduleDistancePoll);
    async function pollDistanceStatus(){
        distancePollTimer=null;
        try{await refreshDistanceStatus()}catch(e){
            $('distanceSensorState').textContent='Không kết nối';
            $('distanceRange').textContent=$('distanceSafetyState').textContent='—';
            $('distanceDiagnostic').textContent='';
            $('distanceMessage').classList.remove('good');
            $('distanceMessage').textContent=e.message;
        }finally{scheduleDistancePoll()}
    }
    async function loadDistanceSafety(){try{const d=await json('/api/distance');$('distanceEnabled').checked=!!d.enabled;$('distanceMode').value=d.mode||'forward';$('distanceObstacle').value=d.obstacle_threshold_mm??180;$('distanceEdgeMargin').value=d.edge_margin_mm??100;$('exploreSpeed').value=d.explore_speed_mm_s??80;$('wheelTrack').value=d.wheel_track_mm??100;$('edgeRetreatMin').value=d.edge_retreat_min_mm??180;$('edgeRetreatMax').value=d.edge_retreat_max_mm??300;$('edgeClearance').value=d.edge_clearance_ms??700;$('edgeTurnAngle').value=d.edge_turn_angle_degrees??240;showDistanceStatus(d);scheduleDistancePoll()}catch(e){say('distanceConfigStatus','Không tải được cấu hình cảm biến: '+e.message)}}
    async function saveDistanceSafety(){if(!distanceSensorSupported||!distanceExtensionEnabled){say('distanceConfigStatus','Hãy bật phần mở rộng VL53L0X trước.');return}for(const id of ['exploreSpeed','wheelTrack','edgeRetreatMin','edgeRetreatMax','edgeClearance','edgeTurnAngle'])if(!$(id).reportValidity())return;const desk=$('distanceMode').value==='desk',speed=Number($('exploreSpeed').value),min=Number($('edgeRetreatMin').value),max=Number($('edgeRetreatMax').value),clearance=Number($('edgeClearance').value);if(desk&&(max<min||max-min<Math.ceil(speed*clearance/1000))){say('distanceConfigStatus','Tăng giới hạn lùi tối đa để có đủ quãng lùi xác nhận mặt bàn theo tốc độ và thời gian đã chọn.');return}try{const d=await json('/api/distance',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({enabled:$('distanceEnabled').checked,mode:$('distanceMode').value,obstacle_threshold_mm:Number($('distanceObstacle').value),edge_margin_mm:Number($('distanceEdgeMargin').value),explore_speed_mm_s:speed,wheel_track_mm:Number($('wheelTrack').value),edge_retreat_min_mm:min,edge_retreat_max_mm:max,edge_clearance_ms:clearance,edge_turn_angle_degrees:Number($('edgeTurnAngle').value)})});say('distanceConfigStatus',d.result||'Đã lưu.',true);await refreshDistanceStatus()}catch(e){say('distanceConfigStatus',e.message)}}
    async function calibrateDesk(){
        if(!distanceSensorSupported||!distanceExtensionEnabled||distanceCalibrationState==='running')return;
        ++distanceRequest;
        clearTimeout(distancePollTimer);
        distanceCalibrationState='running';
        updateDistanceControls();
        try{
            await json('/api/distance',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({action:'calibrate'})});
            say('distanceConfigStatus','Đang hiệu chuẩn mặt bàn…');
        }catch(e){distanceCalibrationState='idle';say('distanceConfigStatus',e.message)}
        finally{updateDistanceControls();scheduleDistancePoll()}
    }
    $('distanceMode').addEventListener('change',updateDistanceControls);
    ['exploreSpeed','wheelTrack','edgeRetreatMin','edgeRetreatMax','edgeClearance','edgeTurnAngle'].forEach(id=>$(id).addEventListener('input',updateExploreMotionEstimate));
    function useOledWiring(){$('oled_sda').value=1;$('oled_scl').value=2;say('oledStatus','Đã chọn SDA GPIO1 / SCL GPIO2. Bấm Lưu cài đặt để áp dụng.')}
    function oledPayload(){return {addr:$('oled_addr').value.toUpperCase(),sda:Number($('oled_sda').value),scl:Number($('oled_scl').value),width:Number($('oled_width').value),height:Number($('oled_height').value),rotation:Number($('oled_rotation').value),mode:selectedMode,text:$('oled_text').value,speed:Number($('oled_speed').value),font_size:Number($('oled_font').value),contrast:Number($('oled_contrast').value),invert:$('oled_invert').checked}}
    function showOledConnection(d){if(d.enabled===undefined)return;if(!d.enabled){say('oledStatus','OLED đang tắt trong phần mở rộng.');return}if(d.available){say('oledStatus',Number(d.mode)===3?'OLED đã kết nối; chế độ hiển thị đang tắt.':'OLED đã kết nối và sẵn sàng.',true);return}const address='0x'+d.addr+', SDA '+d.sda+', SCL '+d.scl;if(d.last_error==='ESP_OK')say('oledStatus','OLED đang khởi tạo hoặc chưa sẵn sàng ('+address+').');else say('oledStatus','OLED chưa phản hồi ('+address+'). Lỗi: '+d.last_error+'. Kiểm tra nguồn, dây SDA/SCL và điện trở kéo lên.')}
    async function refreshOledStatus(){try{showOledConnection(await json('/api/oled_config'))}catch(e){say('oledStatus','Không đọc được trạng thái OLED: '+e.message)}}
    async function saveOled(){try{const d=await json('/api/oled_config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(oledPayload())});say('oledStatus',d.result||'Đã lưu OLED, đang khởi tạo lại',true);setTimeout(refreshOledStatus,800)}catch(e){say('oledStatus',e.message)}}
    async function sendOledMessage(){try{const d=await json('/api/oled_message',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({text:$('oled_text').value,speed:Number($('oled_speed').value),font_size:Number($('oled_font').value)})});chooseMode(1);say('oledStatus',d.result||'Đã chạy chữ',true)}catch(e){say('oledStatus',e.message)}}
    async function clearOled(){try{const d=await json('/api/oled_clear',{method:'POST'});chooseMode(3);say('oledStatus',d.result||'Đã xóa OLED',true)}catch(e){say('oledStatus',e.message)}}
    async function testOled(){try{const d=await json('/api/oled_test',{method:'POST'});say('oledStatus',d.result||'Đã yêu cầu khởi tạo lại',true);setTimeout(refreshOledStatus,800)}catch(e){say('oledStatus',e.message)}}
    function updateTftBrightnessValue(value){$('tftBrightnessValue').textContent=Number(value)+'%'}
    async function saveTft(){const body={rotation:Number($('tft_rotation').value)};if(!$('tft_brightness').disabled)body.brightness=Number($('tft_brightness').value);try{const d=await json('/api/tft_config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});say('tftStatus',d.result||'Đã áp dụng cấu hình TFT.',true)}catch(e){say('tftStatus',e.message)}}
    async function saveTftBrightness(){const slider=$('tft_brightness');if(slider.disabled)return;slider.disabled=true;try{const d=await json('/api/tft_config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({brightness:Number(slider.value)})});say('tftStatus',d.result||'Đã lưu độ sáng '+slider.value+'%.',true)}catch(e){say('tftStatus',e.message)}finally{slider.disabled=false}}
    function webPromptErrorMessage(code){const errors={prompt_pending:'Tin nhắn trước vẫn đang chờ MCP nhận. Chờ trạng thái cập nhật rồi gửi tiếp.',conversation_active:'Robot vẫn đang xử lý hoặc trả lời tin trước.',conversation_cancelled:'Lượt trả lời đã được dừng bằng thao tác chạm. Tin nhắn vẫn được giữ để gửi lại.',robot_busy:'Robot chưa ở trạng thái sẵn sàng. Chờ robot về trạng thái nghỉ rồi gửi lại.',service_unavailable:'Không thể mở phiên chat. Kiểm tra kết nối robot rồi thử lại.',invalid_prompt:'Nội dung tin nhắn không hợp lệ.',session_start_failed:'Không mở được phiên chat. Tin nhắn vẫn còn trong ô nhập.',conversation_failed:'Phiên chat bị ngắt trước khi robot trả lời xong.',prompt_not_consumed:'Robot đã phát phản hồi nhưng MCP chưa nhận được tin nhắn. Nội dung vẫn còn để thử lại.',assistant_timeout:'Robot đã nhận tin nhưng chưa bắt đầu trả lời kịp thời.',response_timeout:'Robot đã bắt đầu trả lời nhưng lượt nói quá lâu hoặc bị gián đoạn.',mcp_timeout:'MCP chưa lấy được tin nhắn trong thời gian chờ.',request_superseded:'Trạng thái thuộc một phiên chat cũ.'};return errors[code]||'Phiên chat gặp lỗi. Nội dung vẫn được giữ để gửi lại.'}
    const chat = $('chatSheet'), thread = $('thread'), draft = $('prompt');
    $('chatOpen').onclick = () => {
        if (joystickPointer !== null) releaseJoystick('Đã dừng lái.');
        chat.showModal();
        thread.scrollTop = thread.scrollHeight;
        draft.focus();
    };
    $('chatClose').onclick = () => chat.close();
    chat.onclick = e => { if (e.target === chat) chat.close() };
    draft.onkeydown = e => {
        if (e.key === 'Enter' && !e.shiftKey && !e.isComposing) {
            e.preventDefault();
            sendPrompt();
        }
    };
    function bubble(role, value) {
        $('chatEmpty')?.remove();
        const item = document.createElement('div');
        item.className = role;
        item.textContent = value;
        thread.append(item);
        while (thread.children.length > 60) thread.firstElementChild.remove();
        thread.scrollTop = thread.scrollHeight;
        return item;
    }
    async function sendPrompt() {
        const text = draft.value.trim(), button = $('sendPromptButton');
        if (button.disabled || !text) return;
        if (new TextEncoder().encode(text).length > 1000)
            return sayError('promptStatus','Tin nhắn quá dài. Hãy rút gọn rồi gửi lại.');
        button.disabled = true;
        say('promptStatus','Đang gửi…');
        let answer;
        let requestId = 0;
        try {
            const accepted = await json('/api/prompt',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({prompt:text})});
            if (!accepted.request_id) throw new Error('Robot chưa xác nhận tin nhắn.');
            requestId = accepted.request_id;
            bubble('outgoing', text);
            if (draft.value.trim() === text) draft.value = '';
            const deadline = Date.now()+Number(accepted.consume_timeout_ms||30000)+Number(accepted.response_timeout_ms||120000)+10000;
            while (Date.now() < deadline) {
                const d = await json('/api/prompt_status?request_id='+accepted.request_id,{cache:'no-store'});
                if (typeof d.reply === 'string' && d.reply && answer?.textContent !== d.reply) {
                    answer ??= bubble('incoming','');
                    const follow = thread.scrollHeight-thread.scrollTop-thread.clientHeight < 60;
                    answer.textContent = d.reply;
                    if (follow) thread.scrollTop = thread.scrollHeight;
                }
                if (d.status === 'completed') {
                    say('promptStatus',answer ? 'Đã trả lời' : 'Đã kết thúc lượt trả lời.',true);
                    return;
                }
                if (['failed','timeout','superseded'].includes(d.status)) throw new Error(webPromptErrorMessage(d.error));
                say('promptStatus',answer ? 'Đang trả lời…' : 'Đang suy nghĩ…');
                await new Promise(resolve => setTimeout(resolve,850));
            }
            throw new Error('Hết thời gian chờ phản hồi.');
        } catch (e) {
            if (!draft.value) draft.value = text;
            const message = e.message || 'Không gửi được tin nhắn.';
            sayError('promptStatus',requestId ? message+' · Mã yêu cầu '+requestId : message);
        } finally { button.disabled = false }
    }
    async function saveBoot(){try{const d=await json('/api/boot_config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({enabled:$('boot_enabled').checked,volume:Number($('boot_volume').value)})});say('bootStatus',d.result||'Boot sequence saved',true)}catch(e){say('bootStatus',e.message)}}
    function qrInput(checkText=true){const payload=$('qr_payload').value;const caption=$('qr_caption').value;const duration_ms=Number($('qr_duration').value)*1000;if(checkText&&(new TextEncoder().encode(payload).length>256||new TextEncoder().encode(caption).length>96))throw new Error('Nội dung/chú thích vượt giới hạn byte UTF-8');if(!Number.isInteger(duration_ms)||duration_ms<5000||duration_ms>120000)throw new Error('Thời gian phải từ 5 đến 120 giây');return {payload,caption,duration_ms}}
    async function saveQr(){try{const {payload,caption}=qrInput();await json('/api/qr_config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({payload,caption})});say('qrStatus','Đã lưu. Hãy quét kiểm tra đúng người nhận trước khi sử dụng.',true)}catch(e){say('qrStatus',e.message)}}
    async function showQr(type){try{const input=qrInput(type==='custom');if(type==='custom'&&!input.payload)throw new Error('Nhập nội dung QR để xem thử');const body={type,duration_ms:input.duration_ms};if(type==='custom')Object.assign(body,{payload:input.payload,caption:input.caption});await json('/api/qr/show',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});say('qrStatus','Đã xếp lịch hiển thị QR trong '+input.duration_ms/1000+' giây.',true)}catch(e){say('qrStatus',e.message)}}
    async function loadVolume(){try{const d=await json('/api/volume');$('speakerVolume').value=d.volume;$('speakerVolumeValue').textContent=d.volume;say('volumeStatus','Đã đọc âm lượng hiện tại.',true)}catch(e){say('volumeStatus',e.message)}}
    async function saveVolume(){try{const volume=Number($('speakerVolume').value);await json('/api/volume',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({volume})});say('volumeStatus','Đã gửi mức âm lượng '+volume+'%.',true)}catch(e){say('volumeStatus',e.message)}}
    function changeVolume(delta){$('speakerVolume').value=Math.max(0,Math.min(100,Number($('speakerVolume').value)+delta));$('speakerVolumeValue').textContent=$('speakerVolume').value;saveVolume()}
    const panels = [
        ['movement','Di chuyển','#147ced','M12 2v20M2 12h20M8 6l4-4 4 4M8 18l4 4 4-4M6 8l-4 4 4 4m12-8 4 4-4 4'],
        ['expressions','Biểu cảm','#f58220','M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0M8 9v1m8-1v1m-8 4q4 5 8 0'],
        ['display','Màn hình','#8053ed','M3 4h18v13H3zM12 17v3m-5 0h10'],
        ['sound','Âm thanh','#f33966','M3 9h4l5-5v16l-5-5H3zM16 9q3 3 0 6m3-9q6 6 0 12'],
        ['extensions','Mở rộng','#06a77d','M5 5h14v14H5zM9 9h6v6H9zM9 2v3m6-3v3M9 19v3m6-3v3M2 9h3m-3 6h3M19 9h3m-3 6h3'],
        ['diagnostics','Hệ thống','#56718e','M2 12h5l3-8 4 16 3-8h5'],
        ['/bluetooth','Bluetooth','#098ac7','M6 6l12 12-6 4V2l6 4L6 18']
    ];
    const panelNav = document.querySelector('.section-nav');
    for (const [id,label,color,path] of panels) {
        const icon = '<i aria-hidden="true" style="--tile:'+color+'"><svg viewBox="0 0 24 24"><path d="'+path+'"/></svg></i>';
        const link = document.createElement('a');
        link.href = id.startsWith('/') ? id : '#'+id;
        link.innerHTML = icon + label;
        panelNav.append(link);
        $(id)?.querySelectorAll('.card h2').forEach(h => {
            const symbols = [
                [/motor/i,'M4 7h16v12H4zM8 7V4h8v3M8 12v2m8-2v2'],
                [/khoảng cách/,'M12 2l8 4v6q0 6-8 10-8-4-8-10V6zM8 12l3 3 5-6'],
                [/QR/,'M3 3h7v7H3zM14 3h7v7h-7zM3 14h7v7H3zM15 14v3h6v4h-6'],
                [/khởi động/,'M12 2v10M7 5a9 9 0 1 0 10 0'],
                [/Console/,'M4 5l7 7-7 7M13 19h7'],
                [/chạm/,'M8 13V6a2 2 0 0 1 4 0v5q8-2 8 4l-2 6H9l-6-7q0-3 5-1']
            ];
            const symbol = symbols.find(([pattern]) => pattern.test(h.textContent));
            h.insertAdjacentHTML('afterbegin',symbol ? icon.replace(path,symbol[1]) : icon);
        });
    }
    function selectPanel() {
        const target = $(location.hash.slice(1))?.closest('.feature-group') || $('movement');
        if (joystickPointer !== null) releaseJoystick('Đã dừng lái.');
        document.querySelectorAll('.feature-group').forEach(el => el.hidden = el !== target);
        for (const link of panelNav.children) {
            if (link.hash === '#'+target.id) link.setAttribute('aria-current','page');
            else link.removeAttribute('aria-current');
        }
    }
    panelNav.onclick = event => {
        const link = event.target.closest('a');
        if (!link?.hash || event.ctrlKey || event.metaKey) return;
        event.preventDefault();
        history.pushState(null,'',link.hash);
        selectPanel();
    };
    window.addEventListener('hashchange',selectPanel);
    selectPanel();
    load();
)WEBUI" ROBOT_FACE_THEME_SCRIPT R"WEBUI(
    let touchSounds = [];
    function releaseTouchSoundPreview(item) {
        if (item.audio) item.audio.pause();
        if (item.previewUrl) {
            URL.revokeObjectURL(item.previewUrl);
            item.previewUrl = '';
        }
    }

    function reviewTouchSounds() {
        const counts = new Map();
        for (const item of touchSounds)
            counts.set(item.key, (counts.get(item.key) || 0) + 1);
        const conflicts = touchSounds.filter(item => !item.key || counts.get(item.key) > 1);
        for (const item of touchSounds) {
            const invalid = !item.key || counts.get(item.key) > 1;
            item.issue.textContent = !item.key ? 'Chưa gán' :
                counts.get(item.key) > 1 ? 'Trùng biểu cảm' : 'Đã gán';
            item.issue.className = 'touch-sound-badge ' + (invalid ? 'is-warn' : 'is-ok');
            item.select.setAttribute('aria-invalid', String(invalid));
        }
        $('saveTouchSounds').disabled = !touchSounds.length || conflicts.length > 0;
    }

    function renderTouchSounds() {
        const host = $('touchSoundMappings');
        for (const item of touchSounds)
            if (item.audio) item.audio.pause();
        host.replaceChildren();
        if (!touchSounds.length) {
            const empty = document.createElement('div');
            empty.className = 'touch-sound-empty';
            empty.textContent = 'Chọn file MP3 để nghe thử và gán biểu cảm.';
            host.append(empty);
            reviewTouchSounds();
            return;
        }
        const table = document.createElement('table');
        table.className = 'touch-sound-table';
        const head = document.createElement('thead');
        const header = document.createElement('tr');
        for (const label of ['Tệp âm thanh', 'Nghe thử', 'Biểu cảm', 'Mapping', 'Thao tác']) {
            const cell = document.createElement('th');
            cell.scope = 'col';
            cell.textContent = label;
            header.append(cell);
        }
        head.append(header);
        const body = document.createElement('tbody');
        for (const item of touchSounds) {
            const row = document.createElement('tr');
            const fileCell = document.createElement('td');
            const name = document.createElement('span');
            name.className = 'touch-sound-file';
            name.textContent = item.file.name;
            name.title = item.file.name;
            const size = document.createElement('span');
            size.className = 'touch-sound-meta';
            size.textContent = Math.max(1, Math.round(item.file.size / 1024)) + ' KiB';
            fileCell.append(name, size);

            const audioCell = document.createElement('td');
            item.audio = document.createElement('audio');
            item.audio.className = 'touch-sound-audio';
            item.audio.controls = true;
            item.audio.preload = 'none';
            item.audio.setAttribute('aria-label', 'Nghe thử ' + item.file.name);
            if (!item.previewUrl) item.previewUrl = URL.createObjectURL(item.file);
            item.audio.src = item.previewUrl;
            item.audio.addEventListener('play', () => {
                for (const other of touchSounds)
                    if (other !== item && other.audio) other.audio.pause();
            });
            audioCell.append(item.audio);

            const expressionCell = document.createElement('td');
            item.select = document.createElement('select');
            item.select.className = 'touch-sound-select';
            item.select.setAttribute('aria-label', 'Biểu cảm cho ' + item.file.name);
            item.select.add(new Option('Chọn biểu cảm', ''));
            for (const [key, label] of faceThemeExpressions)
                item.select.add(new Option(label + ' (' + key + ')', key));
            item.select.value = item.key;
            item.select.onchange = () => {
                item.key = item.select.value;
                reviewTouchSounds();
            };
            expressionCell.append(item.select);

            const statusCell = document.createElement('td');
            item.issue = document.createElement('span');
            item.issue.setAttribute('role', 'status');
            statusCell.append(item.issue);

            const actionCell = document.createElement('td');
            const remove = document.createElement('button');
            remove.type = 'button';
            remove.className = 'ghost touch-sound-remove';
            remove.textContent = 'Bỏ file';
            remove.setAttribute('aria-label', 'Bỏ file ' + item.file.name);
            remove.onclick = () => {
                releaseTouchSoundPreview(item);
                touchSounds = touchSounds.filter(entry => entry !== item);
                renderTouchSounds();
            };
            actionCell.append(remove);
            row.append(fileCell, audioCell, expressionCell, statusCell, actionCell);
            body.append(row);
        }
        table.append(head, body);
        host.append(table);
        reviewTouchSounds();
    }

    $('touchSoundFiles').addEventListener('change', event => {
        for (const item of touchSounds) releaseTouchSoundPreview(item);
        touchSounds = Array.from(event.target.files, file => ({
            file, key: faceGifKeyFromFilename(file.name) || ''
        }));
        renderTouchSounds();
        say('touchSoundStatus', touchSounds.length ? 'Kiểm tra mapping rồi bấm Lưu.' : '');
    });

    $('saveTouchSounds').addEventListener('click', async () => {
        for (const {file} of touchSounds) {
            if (!/\.mp3$/i.test(file.name) || file.size === 0 || file.size > 1048576) {
                say('touchSoundStatus', file.name + ': cần file MP3 từ 1 byte đến 1 MiB.');
                return;
            }
        }
        const controls = $('touchSoundControls');
        const root = '/robot/sounds/touch';
        const storageUrl = (op, path) => '/api/storage?' + new URLSearchParams({op, path});
        controls.disabled = true;
        let saved = 0;
        let activePath = '';
        try {
            for (const path of ['/robot', '/robot/sounds', root]) {
                const response = await fetch(storageUrl('mkdir', path), {method:'POST'});
                if (!response.ok && response.status !== 409)
                    throw Error((await response.json()).error || 'Không tạo được thư mục âm báo.');
            }
            for (const {file, key} of touchSounds) {
                activePath = root + '/' + key + '.mp3';
                say('touchSoundStatus', 'Đang lưu ' + (saved + 1) + '/' + touchSounds.length + ': ' + file.name);
                const query = new URLSearchParams({path:activePath, offset:0, total:file.size, replace:'touch_sound'});
                await json('/api/storage/upload?' + query, {
                    method:'POST', headers:{'Content-Type':'application/octet-stream'}, body:file
                });
                activePath = '';
                saved++;
            }
            for (const item of touchSounds) releaseTouchSoundPreview(item);
            touchSounds = [];
            $('touchSoundFiles').value = '';
            renderTouchSounds();
            say('touchSoundStatus', 'Đã lưu ' + saved + ' âm báo.', true);
        } catch (error) {
            if (activePath) {
                try { await fetch(storageUrl('abort_upload', activePath), {method:'POST'}); }
                catch (_) {}
            }
            say('touchSoundStatus', 'Đã lưu ' + saved + ' file. ' + error.message);
        } finally {
            controls.disabled = false;
        }
    });


    window.addEventListener('beforeunload',()=>{if(logSocket)logSocket.close();for(const item of touchSounds)releaseTouchSoundPreview(item)});
</script>
</body>
</html>)WEBUI";

}  // namespace kynangso::web_ui

#endif  // KYNANGSO_ROBOT_WEB_UI_H_
