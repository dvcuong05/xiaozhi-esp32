#pragma once

#include "web/ui/web_navigation.h"

inline constexpr char kRobotTimePage[] =
    R"TIME(<!doctype html>
<html lang="vi">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="theme-color" content="#0a1020">
  <title>Nhịp sống · Kỹ Năng Số</title>
  <style>
    :root {
      color-scheme: dark;
      font-family: Inter, ui-sans-serif, system-ui, -apple-system, BlinkMacSystemFont, "Segoe UI", sans-serif;
      color: #edf2ff;
      background: #0a1020;
      font-synthesis: none;
      --muted: #97a6c2;
      --line: rgba(154, 174, 216, .14);
      --panel: rgba(18, 28, 49, .88);
      --panel-light: rgba(25, 38, 64, .82);
      --purple: #b7a1ff;
      --cyan: #72d9ed;
      --amber: #ffcc7a;
      --green: #75dfb1;
      --red: #ff8f9e;
    }
    * { box-sizing: border-box; }
    body {
      min-width: 320px;
      max-width: 1180px;
      margin: 0 auto;
      padding: 24px 22px 42px;
      background: radial-gradient(ellipse at 78% -12%, rgba(95, 77, 170, .22), transparent 40%),
                  radial-gradient(ellipse at 0 25%, rgba(27, 119, 145, .11), transparent 32%), #0a1020;
    }
    a { color: inherit; text-decoration: none; }
    button, input { font: inherit; }
    button { color: inherit; }
    .live-pill, .section-heading, .event-top, .event-actions,
    .button-row, .session-controls, .filters, .days, .clock-heading { display: flex; align-items: center; }




    .live-pill { gap: 8px; padding: 8px 12px; border: 1px solid var(--line); border-radius: 999px; background: rgba(17, 29, 49, .8); color: #b7c5de; font-size: 12px; }
    .live-dot { width: 8px; height: 8px; border-radius: 50%; background: var(--green); box-shadow: 0 0 12px rgba(117,223,177,.62); }
    .live-pill.offline .live-dot { background: var(--amber); box-shadow: 0 0 12px rgba(255,204,122,.45); }
    .page-head { display: grid; grid-template-columns: minmax(0, 1fr) minmax(270px, 350px); align-items: end; gap: 28px; margin-bottom: 24px; }
    .eyebrow { margin: 0 0 9px; color: var(--purple); font-size: 11px; font-weight: 800; letter-spacing: .18em; text-transform: uppercase; }
    h1 { margin: 0; font-size: clamp(32px, 5vw, 48px); line-height: 1.08; letter-spacing: -.045em; }
    .intro { max-width: 600px; margin: 13px 0 0; color: var(--muted); font-size: 15px; line-height: 1.65; }
    .clock-card { padding: 17px 19px; border: 1px solid rgba(136, 154, 197, .2); border-radius: 19px; background: linear-gradient(145deg, rgba(29,42,70,.94), rgba(16,26,45,.93)); box-shadow: 0 18px 50px rgba(0,0,0,.17); }
    .clock-heading { justify-content: space-between; gap: 12px; color: #9dacc8; font-size: 10px; font-weight: 800; letter-spacing: .12em; }
    #clock { margin-top: 8px; font-size: clamp(18px, 2.3vw, 24px); font-weight: 750; font-variant-numeric: tabular-nums; letter-spacing: -.03em; }
    .timezone { display: block; margin-top: 5px; color: #8090ad; font-size: 11px; }
    .lunar-date { display: flex; align-items: center; gap: 8px; width: fit-content; margin-top: 12px; padding: 7px 10px; border: 1px solid rgba(183,161,255,.2); border-radius: 999px; background: rgba(183,161,255,.08); color: #d8ceff; font-size: 12px; line-height: 1.35; }
    .lunar-date[hidden] { display: none; }
    .lunar-mark { display: grid; width: 19px; height: 19px; flex: 0 0 19px; place-items: center; border-radius: 50%; background: rgba(183,161,255,.15); color: #c5aeff; font-size: 14px; }
    .lunar-preview { display: block; margin: 8px 0 0; padding: 9px 12px; border: 1px solid rgba(183,161,255,.2); border-radius: 12px; background: linear-gradient(100deg, rgba(124,92,213,.12), rgba(69,119,177,.08)); color: #d8ceff; line-height: 1.45; }
    .lunar-preview[hidden] { display: none; }
    .lunar-preview.pending { color: #9ca9c2; }
    .lunar-preview.error { border-color: rgba(255,130,150,.24); color: #ff9aaa; }
    #msg { min-height: 20px; margin: 0 0 10px; color: var(--green); font-size: 13px; }
    .panel { border: 1px solid var(--line); border-radius: 22px; background: linear-gradient(145deg, var(--panel-light), var(--panel)); box-shadow: 0 20px 55px rgba(0,0,0,.14); }
    #alert { margin-bottom: 18px; padding: 18px 20px; border-color: rgba(255,204,122,.45); background: linear-gradient(110deg, rgba(92,58,27,.9), rgba(35,31,39,.95)); }
    #alert[hidden] { display: none; }
    .alert-content { display: flex; align-items: center; justify-content: space-between; gap: 18px; }
    .alert-copy strong { display: block; margin-bottom: 4px; color: #ffe0a7; font-size: 16px; }
    .alert-copy p { margin: 0; color: #e8c99d; }
    .session { position: relative; overflow: hidden; margin-bottom: 22px; padding: 26px; background: radial-gradient(ellipse at 50% -20%, rgba(132,95,218,.35), transparent 58%), linear-gradient(125deg, #1a2441, #111c31 65%, #102331); }
    .session::after { position: absolute; top: -88px; right: -52px; width: 230px; height: 230px; border: 1px solid rgba(183,161,255,.12); border-radius: 50%; box-shadow: 0 0 0 24px rgba(183,161,255,.025), 0 0 0 48px rgba(183,161,255,.02); content: ""; pointer-events: none; }
    .session-inner { position: relative; z-index: 1; display: grid; grid-template-columns: minmax(0, 1fr) auto; align-items: center; gap: 20px; }
    .session-kicker { color: #b9a5ff; font-size: 10px; font-weight: 850; letter-spacing: .17em; }
    #mode { display: inline-flex; align-items: center; gap: 8px; }
    #mode::before { width: 7px; height: 7px; border-radius: 50%; background: currentColor; box-shadow: 0 0 12px currentColor; content: ""; }
    #digits { margin: 8px 0 5px; font-size: clamp(48px, 8vw, 76px); font-weight: 750; line-height: 1; letter-spacing: -.055em; font-variant-numeric: tabular-nums; }
    #task { color: #dbe4f7; font-size: 15px; font-weight: 650; }
    #phase { margin: 7px 0 0; color: #93a4c2; font-size: 12px; }
    .session-controls { flex-wrap: wrap; justify-content: flex-end; gap: 8px; max-width: 340px; }
    .section { padding: 22px; }
    .focus-card { margin-bottom:20px; background:radial-gradient(ellipse at top left,#242548,transparent 60%),#131c2e; }
    .focus-heading-main { display:flex; align-items:center; gap:12px; min-width:0; }
    .focus-card .section-icon { color:#d3baff; background:#30294f; }
    .focus-summary, .focus-fields { display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); gap:12px; }
    .focus-summary { margin-bottom:12px; }
    .focus-card [hidden] { display:none; }
    .focus-card .field textarea { display:block; width:100%; min-height:100px; margin-top:8px; padding:12px; resize:vertical; border:1px solid rgba(145,165,207,.2); border-radius:12px; background:#0d1525; color:#f0f4ff; font:inherit; font-size:14px; line-height:1.5; }
    .focus-card textarea::placeholder { color:#8393af; }
    .focus-card textarea:focus { outline:2px solid var(--purple); outline-offset:2px; }
    #focusStatus { margin:10px 0 0; }
    #focusStatus:empty,#focusUpdated:empty { display:none; }
    .focus-summary article { min-width:0; padding:14px; border:1px solid var(--line); border-radius:14px; background:rgba(255,255,255,.025); }
    .focus-summary h3 { margin:0 0 7px; color:var(--muted); font-size:12px; font-weight:600; }
    .focus-summary p { margin:0; white-space:pre-wrap; overflow-wrap:anywhere; }
    .focus-empty { color:var(--muted); }
    .focus-updated { margin:0 0 12px; color:var(--muted); font-size:12px; }
    @media(max-width:640px) { .focus-summary,.focus-fields { grid-template-columns:1fr; gap:4px; } .focus-card .section-heading { flex-wrap:wrap; } }
    .section-heading { justify-content: space-between; gap: 16px; margin-bottom: 18px; }
    .section-heading h2 { margin: 0; font-size: 18px; letter-spacing: -.02em; }
    .section-heading p { margin: 5px 0 0; color: var(--muted); font-size: 12px; }
    .section-icon { display: grid; width: 38px; height: 38px; flex: 0 0 38px; place-items: center; border: 1px solid var(--line); border-radius: 13px; background: rgba(255,255,255,.04); font-size: 17px; }
    .form-grid { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 14px; margin-bottom: 22px; }
    .form-card { min-width: 0; padding: 20px; }
    .lunar-converter { margin-bottom: 16px; }
    .lunar-picker { margin: 12px 0; max-width: 440px; }
    .lunar-picker summary { display: flex; align-items: center; justify-content: space-between; list-style: none; min-height: 44px; padding: 10px 12px; border: 1px solid rgba(145,165,207,.2); border-radius: 12px; background: rgba(7,14,27,.68); cursor: pointer; }
    .lunar-picker summary::-webkit-details-marker { display: none; }
    .lunar-picker summary::after { content: '▾'; color: var(--purple); }
    .lunar-picker[open] summary::after { content: '▴'; }
    .lunar-picker-body { margin-top: 8px; padding: 12px; border: 1px solid rgba(145,165,207,.2); border-radius: 12px; background: #10192b; }
    .lunar-picker select { display: block; width: 100%; margin-top: 6px; padding: 8px; border: 1px solid rgba(145,165,207,.2); border-radius: 8px; background: #0d1525; color: #f0f4ff; }
    .lunar-days { display: grid; grid-template-columns: repeat(7,minmax(0,1fr)); gap: 4px; }
    .lunar-days button { min-width: 0; padding: 7px 0; border-radius: 8px; }
    .lunar-days button[aria-pressed="true"] { background: var(--purple); color: #161022; }
    #lunarConvertResult { margin: 12px 0 0; }
    .form-card.alarm { --form-accent: var(--amber); }
    .form-card.reminder { --form-accent: var(--cyan); }
    .form-card.pomodoro { --form-accent: var(--purple); }
    .form-card.countdown { --form-accent: #83b7ff; }
    .media-scheduler { --form-accent: #56d9c1; margin-bottom: 18px; padding: 22px; background: radial-gradient(ellipse at top right, rgba(35,190,174,.12), transparent 44%), linear-gradient(145deg, #14243a, #101a2c); }
    .media-scheduler .section-icon { color: var(--form-accent); }
    .media-scheduler .field-row { align-items: flex-end; }
    .media-scheduler .media-search { display: flex; gap: 8px; align-items: flex-end; flex: 1.5; }
    .media-scheduler .media-search .field { flex: 1; }
    .media-scheduler .days { margin-top: 8px; }
    .lottery-scheduler { --form-accent: #f3c86a; margin-bottom: 18px; padding: 22px; background: radial-gradient(ellipse at top right, rgba(243,200,106,.12), transparent 44%), linear-gradient(145deg, #18263b, #101a2c); }
    .lottery-scheduler .section-icon { color: var(--form-accent); }
    .lottery-scheduler .field-row { align-items: flex-end; }
    .lottery-scheduler .days { margin-top: 8px; }
    #lotteryScheduleStatus { min-height: 18px; margin: 4px 0 8px; color: #8fa3bf; font-size: 11px; }
    #lotteryScheduleStatus.error { color: #ff9aaa; }
    #mediaCatalogStatus { min-height: 18px; margin: 4px 0 8px; color: #8fa3bf; font-size: 11px; }
    #mediaCatalogStatus.error { color: #ff9aaa; }
    .form-card .section-icon { color: var(--form-accent); }
    .form-card h2 { font-size: 16px; }
    .form-card .section-heading { justify-content: flex-start; margin-bottom: 15px; }
    label.field { display: block; min-width: 0; margin: 12px 0; color: #b8c5dc; font-size: 12px; font-weight: 650; }
    .field input, .field select { display: block; width: 100%; min-height: 44px; margin-top: 7px; padding: 10px 12px; border: 1px solid rgba(145,165,207,.2); border-radius: 12px; outline: none; background: rgba(7,14,27,.68); color: #f0f4ff; }
    .field input:focus, .field select:focus { border-color: var(--form-accent, var(--purple)); box-shadow: 0 0 0 3px color-mix(in srgb, var(--form-accent, var(--purple)) 17%, transparent); }
    .field input::placeholder { color: #667692; }
    .field-row { display: flex; gap: 12px; }
    .field-row > .field { flex: 1; }
    .days { flex-wrap: wrap; gap: 7px; margin: 13px 0 8px; }
    .day-option { position: relative; cursor: pointer; }
    .day-option input { position: absolute; width: 1px; height: 1px; opacity: 0; }
    .day-option span { display: grid; min-width: 39px; height: 34px; place-items: center; padding: 0 8px; border: 1px solid rgba(145,165,207,.18); border-radius: 10px; background: rgba(7,14,27,.52); color: #9caac4; font-size: 11px; font-weight: 750; transition: .16s ease; }
    .day-option input:checked + span { border-color: color-mix(in srgb, var(--form-accent, var(--purple)) 65%, transparent); background: color-mix(in srgb, var(--form-accent, var(--purple)) 18%, #111a2d); color: var(--form-accent, var(--purple)); }
    .day-option input:focus-visible + span { outline: 2px solid var(--form-accent, var(--purple)); outline-offset: 2px; }
    .hint { display: block; margin: 9px 0 13px; color: #8190aa; font-size: 11px; line-height: 1.55; }
    .button-row { flex-wrap: wrap; gap: 8px; }
    button { min-height: 38px; padding: 9px 13px; border: 1px solid rgba(150,170,212,.18); border-radius: 11px; background: rgba(50,67,103,.65); color: #e5ecfa; font-size: 12px; font-weight: 700; cursor: pointer; transition: transform .15s ease, background .15s ease, border-color .15s ease; }
    button:hover:not(:disabled) { transform: translateY(-1px); border-color: rgba(174,192,232,.38); background: rgba(66,86,129,.82); }
    button:focus-visible { outline: 2px solid #b7a1ff; outline-offset: 2px; }
    button:disabled { opacity: .45; cursor: wait; }
    button.primary { border-color: transparent; background: linear-gradient(120deg, #9675f1, #7c67dd); color: #fff; box-shadow: 0 6px 18px rgba(117,88,213,.22); }
    button.primary:hover:not(:disabled) { background: linear-gradient(120deg, #a385ff, #8b75ec); }
    button.subtle { background: rgba(255,255,255,.035); }
    button.danger { color: #ffb1ba; }
    button.compact { min-height: 34px; padding: 7px 10px; font-size: 11px; }
    .schedules { padding: 22px; }
    .schedule-head { align-items: flex-start; margin-bottom: 16px; }
    .schedule-title { display: flex; align-items: center; gap: 12px; }
    .schedule-title .section-icon { color: var(--green); }
    .schedule-count { padding: 5px 9px; border: 1px solid var(--line); border-radius: 999px; color: #a8b7d1; font-size: 10px; font-weight: 750; }
    .filters { flex-wrap: wrap; gap: 7px; margin: 0 0 14px; }
    .filter { min-height: 32px; padding: 6px 11px; border-radius: 999px; color: #9fadc5; font-size: 11px; }
    .filter[aria-pressed="true"] { border-color: rgba(183,161,255,.42); background: rgba(145,116,232,.16); color: #d5c9ff; }
    #list { display: grid; gap: 10px; }
    .event-card { display: grid; grid-template-columns: minmax(0, 1fr) auto; gap: 12px 18px; padding: 16px; border: 1px solid rgba(145,165,207,.13); border-radius: 16px; background: rgba(9,16,30,.43); transition: border-color .16s ease, background .16s ease; }
    .event-card:hover { border-color: rgba(145,165,207,.27); background: rgba(14,23,41,.74); }
    .event-card.next { border-color: rgba(117,223,177,.34); background: linear-gradient(100deg, rgba(35,80,73,.18), rgba(9,16,30,.48)); }
    .event-card.disabled { opacity: .63; }
    .event-top { min-width: 0; align-items: flex-start; gap: 12px; }
    .event-icon { display: grid; width: 38px; height: 38px; flex: 0 0 38px; place-items: center; border-radius: 12px; background: rgba(255,204,122,.12); color: var(--amber); font-size: 17px; }
    .event-card.reminder .event-icon { background: rgba(114,217,237,.12); color: var(--cyan); }
    .event-card.media .event-icon { background: rgba(86,217,193,.12); color: #67e4ca; }
    .event-card.lottery .event-icon { background: rgba(243,200,106,.14); color: #f3c86a; }
    .event-main { min-width: 0; }
    .event-title-line { display: flex; flex-wrap: wrap; align-items: center; gap: 8px; }
    .event-title { overflow-wrap: anywhere; color: #eef3ff; font-size: 14px; font-weight: 760; }
    .event-kind { color: #8d9bb5; font-size: 10px; }
    .event-date { margin-top: 9px; color: #9dabc5; font-size: 11px; }
    .event-time { margin-top: 5px; color: #f0f4ff; font-size: 23px; font-weight: 780; letter-spacing: -.04em; font-variant-numeric: tabular-nums; }
    .event-meta { display: flex; flex-wrap: wrap; gap: 6px; margin-top: 10px; }
    .chip { display: inline-flex; align-items: center; min-height: 23px; padding: 4px 8px; border: 1px solid rgba(145,165,207,.12); border-radius: 999px; background: rgba(255,255,255,.035); color: #a9b6ce; font-size: 10px; }
    .chip.status-on { border-color: rgba(117,223,177,.2); background: rgba(117,223,177,.08); color: #8ce4bd; }
    .chip.status-off { border-color: rgba(255,204,122,.17); background: rgba(255,204,122,.06); color: #edc67e; }
    .chip.next-chip { border-color: rgba(117,223,177,.3); color: #9aebc8; }
    .event-actions { flex-wrap: wrap; justify-content: flex-end; align-content: center; gap: 6px; }
    .empty-state { padding: 34px 18px; border: 1px dashed rgba(145,165,207,.2); border-radius: 15px; color: #9aa8c1; text-align: center; }
    .empty-icon { display: block; margin-bottom: 9px; color: #a897f0; font-size: 24px; }
    footer { padding: 18px 4px 0; color: #70809c; font-size: 11px; text-align: center; }
    @media (max-width: 760px) {
      body { padding: 18px 14px 30px; }
      .page-head { grid-template-columns: 1fr; gap: 17px; }
      .clock-card { max-width: none; }
      .session-inner { grid-template-columns: 1fr; }
      .session-controls { justify-content: flex-start; max-width: none; }
      .form-grid { gap: 11px; }
    }
    @media (max-width: 560px) {

      .live-pill { max-width: 52%; font-size: 10px; }
      .form-grid { grid-template-columns: 1fr; }
      .section, .schedules, .session { padding: 18px; }
      .event-card { grid-template-columns: 1fr; }
      .event-actions { justify-content: flex-start; padding-left: 50px; }
      .alert-content { align-items: flex-start; flex-direction: column; }
      .alert-content .button-row { width: 100%; }
      .alert-content button { flex: 1; }
      .field-row { gap: 8px; }
      .schedule-head { align-items: flex-start; flex-direction: column; }
      .media-scheduler .field-row { flex-direction: column; align-items: stretch; gap: 0; }
      .lottery-scheduler .field-row { flex-direction: column; align-items: stretch; gap: 0; }
      .media-scheduler .media-search { width: 100%; }
    }
    @media (prefers-reduced-motion: reduce) { *, *::before, *::after { scroll-behavior: auto !important; transition-duration: .01ms !important; } }
  )TIME" ROBOT_WEB_NAV_STYLE
    R"TIME(</style>
</head>
<body>
  )TIME" ROBOT_WEB_NAV(
        "", "", ROBOT_WEB_NAV_CURRENT, "", "Lịch cá nhân", "time",
        "<div id=\"connectionPill\" class=\"live-pill\"><span class=\"live-dot\" "
        "aria-hidden=\"true\"></span><span id=\"connection\">Đang kết nối robot…</span></div>")
        R"TIME(

  <header class="page-head">
    <div>
      <p class="eyebrow">KYNANGSO · DAILY COMPANION</p>
      <h1>Nhịp sống của bạn</h1>
      <p class="intro">Báo thức, nhắc việc và phiên tập trung được gom vào một nơi. Lên lịch nhanh, xem việc sắp tới và quản lý ngay trên robot.</p>
    </div>
    <div class="clock-card">
      <div class="clock-heading"><span>GIỜ TRÊN ROBOT</span><span id="clockState">ĐANG ĐỒNG BỘ</span></div>
      <div id="clock">Đang kết nối…</div>
      <small class="timezone">Múi giờ thiết bị · Asia/Ho_Chi_Minh (UTC+7)</small>
      <div class="lunar-date" id="lunarDate" hidden><span class="lunar-mark" aria-hidden="true">☾</span><span></span></div>
    </div>
  </header>

  <p id="msg" role="status" aria-live="polite"></p>

  <section id="alert" class="panel" hidden aria-live="assertive">
    <div class="alert-content">
      <div class="alert-copy"><strong>Đến giờ rồi</strong><p id="alertText"></p></div>
      <div class="button-row"><button class="primary" data-op="dismiss">Đã xong</button><button class="subtle" data-op="snooze" data-minutes="5">Nhắc lại 5 phút</button><button class="subtle" data-op="snooze" data-minutes="10">10 phút</button><button class="subtle" data-op="snooze" data-minutes="15">15 phút</button></div>
    </div>
  </section>

  <section class="panel session" aria-label="Phiên hiện tại">
    <div class="session-inner">
      <div>
        <div class="session-kicker"><span id="mode">SẴN SÀNG</span></div>
        <div id="digits">00:00</div>
        <div id="task">Chọn một việc để bắt đầu</div>
        <p id="phase"></p>
      </div>
      <div class="session-controls">
        <button class="subtle" data-op="pause">Tạm dừng</button>
        <button class="subtle" data-op="resume">Tiếp tục</button>
        <button class="subtle" data-op="stop">Kết thúc</button>
        <button class="primary" id="visibility" data-op="hide">Ẩn trên TFT</button>
      </div>
    </div>
  </section>

  <section class="panel section focus-card" aria-labelledby="focusHeading">
    <div class="section-heading">
      <div class="focus-heading-main"><span class="section-icon" aria-hidden="true">✎</span><div><h2 id="focusHeading">Ghi chú tiến độ</h2><p>Ghi lại phần đã làm và việc bạn muốn làm tiếp.</p></div></div>
      <span class="schedule-count" id="focusState">Đang tải…</span>
    </div>
    <div id="focusSummary" class="focus-summary" hidden>
      <article><h3>Đã làm đến đâu</h3><p id="focusProgress" class="focus-empty">Chưa có ghi chú</p></article>
      <article><h3>Bước tiếp theo</h3><p id="focusNext" class="focus-empty">Chưa xác định</p></article>
    </div>
    <p id="focusUpdated" class="focus-updated"></p>
    <form id="focusForm">
      <div class="field-row">
        <label class="field">Tên việc hoặc dự án<input name="title" maxlength="80" placeholder="Ví dụ: Hoàn thiện robot"></label>
      </div>
      <div class="focus-fields">
        <label class="field">Đã làm đến đâu<textarea name="progress" maxlength="160" rows="2" placeholder="Tóm tắt phần đã hoàn thành"></textarea></label>
        <label class="field">Bước tiếp theo<textarea name="next_step" maxlength="120" rows="2" placeholder="Một hành động cụ thể để tiếp tục"></textarea></label>
      </div>
      <div class="button-row">
        <button type="submit" class="primary">Lưu tiến độ</button>
        <button type="button" class="subtle" id="focusClose" hidden>Xóa ghi chú</button>
      </div>
    </form>
    <p id="focusStatus" role="status"></p>
  </section>

  <section class="panel form-card lunar-converter">
    <div class="section-heading">
      <span class="section-icon" aria-hidden="true">☀</span>
      <div><h2>Hôm nay của tôi</h2><p>Lịch còn lại, thời tiết và việc cần chuẩn bị.</p></div>
    </div>
    <button class="primary" id="showDailyBriefing" type="button">Xem tóm tắt trên robot</button>
    <div id="dailyBriefingResult" role="status" style="white-space:pre-line;margin-top:12px"></div>
  </section>

  <section class="panel form-card lunar-converter">
    <div class="section-heading">
      <span class="section-icon" aria-hidden="true">◷</span>
      <div><h2>Hẹn giờ nhanh</h2><p id="quickTimerHelp">Chọn thời lượng để bắt đầu ngay.</p></div>
    </div>
    <div class="button-row">
      <button class="subtle" type="button" data-quick-timer="180" disabled>3 phút</button>
      <button class="subtle" type="button" data-quick-timer="300" disabled>5 phút</button>
      <button class="subtle" type="button" data-quick-timer="600" disabled>10 phút</button>
      <button class="primary" type="button" data-quick-timer="focus" disabled>Tập trung 25 phút</button>
    </div>
  </section>

  <section class="panel form-card lunar-converter">
    <div class="section-heading">
      <span class="section-icon" aria-hidden="true">☾</span>
      <div><h2>Đổi ngày âm</h2><p>Chọn ngày âm để tra ngày dương hoặc điền vào nhắc việc.</p></div>
    </div>
    <form id="lunarConvertForm">
      <details class="lunar-picker" id="lunarPicker">
        <summary id="lunarPickerSummary"><span id="lunarPickedDate">Chọn ngày âm lịch</span></summary>
        <div class="lunar-picker-body">
          <div class="field-row">
            <label class="field">Tháng<select id="lunarPickMonth" name="month"></select></label>
            <label class="field">Năm<select id="lunarPickYear" name="year"></select></label>
          </div>
          <div class="lunar-days" id="lunarDays" role="group" aria-label="Ngày trong tháng âm"></div>
          <input type="hidden" name="day">
        </div>
      </details>
      <div class="button-row">
        <button class="subtle" id="convertLunarDate" type="submit" disabled>Đổi sang ngày dương</button>
        <button class="primary" type="button" id="useLunarResult" disabled>Dùng cho nhắc việc</button>
      </div>
      <p class="lunar-preview" id="lunarConvertResult" role="status" hidden></p>
      <div class="button-row" id="lunarDateChoices"></div>
    </form>
  </section>

  <section class="panel form-card lunar-converter">
    <div class="section-heading">
      <span class="section-icon" aria-hidden="true">◷</span>
      <div><h2>Kịp giờ</h2><p>Tính giờ chuẩn bị và xuất phát từ giờ cần có mặt.</p></div>
    </div>
    <form id="arrivalForm">
      <label class="field">Việc cần đến<input name="title" required maxlength="72" placeholder="Họp ở trường"></label>
      <label class="field">Cần có mặt lúc · giờ Việt Nam<input name="at" type="datetime-local" required></label>
      <div class="field-row">
        <label class="field">Chuẩn bị (phút)<input name="prepare" type="number" min="1" max="720" value="15" required></label>
        <label class="field">Di chuyển (phút)<input name="travel" type="number" min="1" max="720" value="25" required></label>
        <label class="field">Dự phòng (phút)<input name="buffer" type="number" min="0" max="180" value="10" required></label>
      </div>
      <div class="button-row">
        <button type="submit" class="subtle">Xem trước</button>
        <button type="button" class="primary" id="saveArrival" disabled>Lưu kế hoạch</button>
      </div>
    </form>
    <div id="arrivalResult" role="status" style="white-space:pre-line;margin:12px 0"></div>
    <div id="arrivalActions" hidden>
      <p id="arrivalActive"></p>
      <div class="button-row">
        <button type="button" class="subtle" data-arrival-stage="1">Đã chuẩn bị</button>
        <button type="button" class="subtle" data-arrival-stage="2">Đã xuất phát</button>
        <button type="button" class="subtle" id="cancelArrival">Hủy kế hoạch</button>
      </div>
    </div>
  </section>

  <div class="form-grid">
    <section class="panel form-card alarm">
      <div class="section-heading"><span class="section-icon" aria-hidden="true">◷</span><div><h2>Báo thức</h2><p>Đặt giờ thức dậy hoặc nhắc theo tuần.</p></div></div>
      <form id="alarmForm">
        <label class="field">Tên báo thức<input name="title" maxlength="60" placeholder="Chào buổi sáng"></label>
        <label class="field">Giờ Việt Nam<input name="time" type="time" value="07:00" required></label>
        <div class="days" id="days" aria-label="Ngày lặp báo thức"></div>
        <small class="hint">Không chọn ngày để báo một lần vào giờ kế tiếp.</small>
        <button class="primary" type="submit">Tạo báo thức</button>
      </form>
    </section>

    <section class="panel form-card reminder">
      <div class="section-heading"><span class="section-icon" aria-hidden="true">✓</span><div><h2>Nhắc việc</h2><p>Ghi nhớ việc cần làm vào đúng thời điểm.</p></div></div>
      <form id="reminderForm">
        <label class="field">Việc cần nhớ<input name="title" maxlength="60" placeholder="Uống nước, gọi điện…" required></label>
        <label class="field">Ngày giờ bắt đầu · Việt Nam<input name="at" type="datetime-local" required></label>
        <small class="lunar-preview" id="reminderLunarPreview" aria-live="polite" hidden></small>
        <div class="days" id="reminderDays" aria-label="Ngày lặp nhắc việc"></div>
        <small class="hint">Không chọn ngày để nhắc một lần. Chọn ngày để lặp hằng tuần.</small>
        <button class="primary" type="submit">Tạo nhắc việc</button>
      </form>
    </section>

    <section class="panel form-card pomodoro">
      <div class="section-heading"><span class="section-icon" aria-hidden="true">◎</span><div><h2>Pomodoro</h2><p>Chia công việc thành các phiên tập trung.</p></div></div>
      <form id="pomoForm">
        <label class="field">Việc cần tập trung<input name="title" maxlength="60" placeholder="Hoàn thành công việc"></label>
        <div class="field-row">
          <label class="field">Tập trung · phút<input name="focus_minutes" type="number" min="1" max="180" value="25" required></label>
          <label class="field">Nghỉ ngắn · phút<input name="break_minutes" type="number" min="1" max="60" value="5" required></label>
        </div>
        <div class="field-row">
          <label class="field">Nghỉ dài · phút<input name="long_break_minutes" type="number" min="1" max="120" value="15" required></label>
          <label class="field">Số vòng<input name="rounds" type="number" min="1" max="12" value="4" required></label>
        </div>
        <small class="hint">Bắt đầu phiên tập trung mới theo cấu hình trên.</small>
        <label><input type="checkbox" name="silent"> Im lặng · báo chuyển phiên bằng đèn Edison</label>
        <button class="primary" type="submit">Bắt đầu tập trung</button>
      </form>
    </section>

    <section class="panel form-card countdown">
      <div class="section-heading"><span class="section-icon" aria-hidden="true">⌛</span><div><h2>Đếm ngược</h2><p>Hẹn giờ nhanh cho một công việc ngắn.</p></div></div>
      <form id="timerForm">
        <label class="field">Nội dung<input name="title" maxlength="60" placeholder="Pha trà, nghỉ giải lao…"></label>
        <div class="field-row">
          <label class="field">Phút<input name="minutes" type="number" min="0" max="1440" value="5" required></label>
          <label class="field">Giây<input name="seconds" type="number" min="0" max="59" value="0" required></label>
        </div>
        <small class="hint">Đếm ngược tạm dừng khi robot mất nguồn; lịch vẫn được lưu riêng.</small>
        <button class="primary" type="submit">Bắt đầu đếm</button>
      </form>
    </section>
  </div>

  <section class="panel media-scheduler" aria-labelledby="mediaScheduleHeading">
    <div class="section-heading">
      <span class="section-icon" aria-hidden="true">♫</span>
      <div><h2 id="mediaScheduleHeading">Hẹn giờ phát Radio & Live TV</h2><p>Lịch nằm trong bộ nhớ robot, dùng chung worker lịch hiện có.</p></div>
    </div>
    <p class="hint">Robot cần đồng bộ giờ và có kết nối WSS khi đến giờ. Lịch phát lỡ do mất điện/mạng sẽ không phát bù. Lịch Radio tạo ở MyRobot là hệ thống riêng; đừng đặt cùng một nội dung ở cả hai nơi để tránh phát hai lần.</p>
    <form id="mediaScheduleForm">
      <div class="field-row">
        <label class="field">Nội dung phát<select name="kind"><option value="radio">Radio đã lưu</option><option value="tv">Kênh Live TV</option></select></label>
        <div class="media-search"><label class="field">Tìm đài hoặc kênh<input id="mediaSearch" type="search" maxlength="80" placeholder="Tên đài / kênh"></label><button class="subtle" id="loadMediaCatalog" type="button">Tải danh sách</button></div>
      </div>
      <label class="field">Chọn nội dung<select name="media_id" id="mediaSelect" required disabled><option value="">Đang tải danh sách…</option></select></label>
      <p id="mediaCatalogStatus" role="status" aria-live="polite">Đang tải danh sách đài đã lưu…</p>
      <label class="field">Ngày giờ bắt đầu · giờ Việt Nam<input name="at" type="datetime-local" required></label>
      <div class="days" id="mediaDays" aria-label="Ngày lặp hằng tuần"></div>
      <small class="hint">Không chọn thứ để phát một lần. Nếu chọn thứ, robot lặp hằng tuần từ lần đã chọn trở đi.</small>
      <button class="primary" type="submit" disabled>Lưu lịch phát</button>
    </form>
  </section>

  <section class="panel lottery-scheduler" aria-labelledby="lotteryScheduleHeading">
    <div class="section-heading">
      <span class="section-icon" aria-hidden="true">🎟</span>
      <div><h2 id="lotteryScheduleHeading">Hẹn giờ xem kết quả xổ số</h2><p>Khi đến giờ, robot tra cứu và mở bảng kết quả trên TFT.</p></div>
    </div>
    <p class="hint">Chọn miền hoặc Vietlott Mega/Power, giờ và ít nhất một thứ trong tuần. Robot tra kết quả của từng lượt chạy; nếu chưa có kết quả, robot thử lại tối đa 3 lần, mỗi lần cách nhau 10 phút.</p>
    <form id="lotteryScheduleForm">
      <div class="field-row">
        <label class="field">Loại kết quả<select name="media_id" required>
          <option value="mb">Xổ số Miền Bắc</option>
          <option value="mt">Xổ số Miền Trung</option>
          <option value="mn">Xổ số Miền Nam</option>
          <option value="mega645">Vietlott Mega 6/45</option>
          <option value="power655">Vietlott Power 6/55</option>
        </select></label>
        <label class="field">Giờ tra cứu · giờ Việt Nam<input name="time" type="time" required></label>
      </div>
      <div class="days" id="lotteryDays" aria-label="Ngày lặp hằng tuần"></div>
      <small class="hint">Lịch xổ số luôn lặp theo thứ đã chọn. Không cần chọn ngày dương lịch; robot tự xác định ngày của từng lượt tra cứu.</small>
      <p id="lotteryScheduleStatus" role="status" aria-live="polite"></p>
      <button class="primary" type="submit">Lưu lịch xổ số</button>
    </form>
  </section>

  <section class="panel schedules service-schedules">
    <div class="section-heading schedule-head">
      <div class="schedule-title"><span class="section-icon" aria-hidden="true">◷</span><div><h2>Lịch dịch vụ</h2><p>Radio, Live TV và xổ số chạy theo lịch riêng; không đưa vào todo/calendar.</p></div></div>
      <span class="schedule-count" id="serviceScheduleCount">0 lịch</span>
    </div>
    <div class="filters" role="group" aria-label="Lọc lịch dịch vụ">
      <button class="filter" type="button" data-service-filter="all" aria-pressed="true">Tất cả</button>
      <button class="filter" type="button" data-service-filter="radio" aria-pressed="false">Radio</button>
      <button class="filter" type="button" data-service-filter="tv" aria-pressed="false">Live TV</button>
      <button class="filter" type="button" data-service-filter="lottery" aria-pressed="false">Xổ số</button>
      <button class="filter" type="button" data-service-filter="disabled" aria-pressed="false">Đã tắt</button>
    </div>
    <div id="serviceList" aria-live="polite"></div>
  </section>

  <section class="panel schedules">
    <div class="section-heading schedule-head">
      <div class="schedule-title"><span class="section-icon" aria-hidden="true">▦</span><div><h2>Todo & lịch cá nhân</h2><p>Báo thức và nhắc việc cá nhân.</p></div></div>
      <span class="schedule-count" id="scheduleCount">0 / 8 lịch</span>
    </div>
    <div class="filters" role="group" aria-label="Lọc lịch">
      <button class="filter" type="button" data-filter="all" aria-pressed="true">Tất cả</button>
      <button class="filter" type="button" data-filter="alarm" aria-pressed="false">Báo thức</button>
      <button class="filter" type="button" data-filter="reminder" aria-pressed="false">Nhắc việc</button>
      <button class="filter" type="button" data-filter="disabled" aria-pressed="false">Đã tắt</button>
    </div>
    <div id="list" aria-live="polite"></div>
  </section>

  <footer>Giờ robot theo múi giờ Việt Nam · Chạm robot để xác nhận báo thức · Âm báo dùng âm lượng loa hiện tại</footer>

  <script>
    const focusForm = document.getElementById('focusForm');
    const focusStatus = document.getElementById('focusStatus');
    let focusBusy = false;
    function renderFocus(data) {
      document.getElementById('focusState').textContent = data.active ? 'Đã lưu' : 'Chưa lưu';
      document.getElementById('focusSummary').hidden = !data.active;
      document.getElementById('focusClose').hidden = !data.active;
      focusForm.elements.title.value = data.title || '';
      focusForm.elements.progress.value = data.progress || '';
      focusForm.elements.next_step.value = data.next_step || '';
      document.getElementById('focusProgress').textContent = data.progress || 'Chưa có ghi chú';
      document.getElementById('focusProgress').classList.toggle('focus-empty', !data.progress);
      document.getElementById('focusNext').textContent = data.next_step || 'Chưa xác định';
      document.getElementById('focusNext').classList.toggle('focus-empty', !data.next_step);
      const updatedAt = document.getElementById('focusUpdated');
      updatedAt.textContent = data.updated_at
        ? 'Cập nhật ' + new Intl.DateTimeFormat('vi-VN', {
            timeZone:'Asia/Ho_Chi_Minh', dateStyle:'medium', timeStyle:'short'
          }).format(new Date(data.updated_at * 1000))
        : '';
    }
    async function updateFocus(op) {
      if (focusBusy) return;
      focusBusy = true;
      focusStatus.textContent = '';
      focusForm.querySelectorAll('button').forEach(button => button.disabled = true);
      try {
        const body = {op};
        if (op === 'focus_save') {
          body.title = focusForm.elements.title.value.trim();
          body.progress = focusForm.elements.progress.value.trim();
          body.next_step = focusForm.elements.next_step.value.trim();
          if (!body.title) throw new Error('Nhập tên dự án trước khi lưu.');
          if (!body.progress && !body.next_step) throw new Error('Nhập tiến độ hoặc bước tiếp theo.');
        }
        if (op === 'focus_close' && !confirm('Xóa ghi nhớ tiến độ dự án này?')) return;
        const response = await fetch('/api/time', {
          method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(body)
        });
        const data = await response.json();
        if (!response.ok || !data.ok) throw new Error(data.error || 'Không lưu được tiến độ.');
        renderFocus(data);
        if (op !== 'focus_status') focusStatus.textContent = op === 'focus_close' ? 'Đã kết thúc dự án.' : 'Đã lưu tiến độ.';
      } catch (error) {
        focusStatus.textContent = error.message;
      } finally {
        focusForm.querySelectorAll('button').forEach(button => button.disabled = false);
        focusBusy = false;
      }
    }
    focusForm.addEventListener('submit', event => { event.preventDefault(); updateFocus('focus_save'); });
    document.getElementById('focusClose').onclick = () => updateFocus('focus_close');
    updateFocus('focus_status');
    const $ = selector => document.querySelector(selector);
    const dayNames = ['CN', 'T2', 'T3', 'T4', 'T5', 'T6', 'T7'];
    let busy = false;
    let polling = false;
    let currentFilter = 'all';
    let serviceFilter = 'all';
    let latestState = null;
    let mediaCatalogBusy = false;

    function addWeekdays(selector) {
      dayNames.forEach((name, index) => {
        const label = document.createElement('label');
        const input = document.createElement('input');
        const text = document.createElement('span');
        label.className = 'day-option';
        input.type = 'checkbox';
        input.value = 1 << index;
        text.textContent = name;
        label.append(input, text);
        $(selector).append(label);
      });
    }
    addWeekdays('#days');
    addWeekdays('#reminderDays');
    addWeekdays('#mediaDays');
    addWeekdays('#lotteryDays');

    function setText(selector, value) { $(selector).textContent = value; }
    function makeChip(text, className) {
      const chip = document.createElement('span');
      chip.className = 'chip' + (className ? ' ' + className : '');
      chip.textContent = text;
      return chip;
    }
    function sendAction(button, data, confirmText) {
      button.onclick = () => {
        if (!confirmText || confirm(confirmText)) send(data);
      };
    }
    function formatTime(timestamp) {
      return new Intl.DateTimeFormat('vi-VN', {
        timeZone: 'Asia/Ho_Chi_Minh', hour: '2-digit', minute: '2-digit', hour12: false
      }).format(new Date(timestamp * 1000));
    }
    function formatDate(timestamp) {
      return new Intl.DateTimeFormat('vi-VN', {
        timeZone: 'Asia/Ho_Chi_Minh', weekday: 'long', day: '2-digit', month: 'long', year: 'numeric'
      }).format(new Date(timestamp * 1000));
    }
    function formatDays(mask) {
      return dayNames.filter((_, index) => Number(mask) & (1 << index)).join(' · ');
    }
    function renderSchedule(entries, listSelector = '#list', activeFilter = currentFilter, filterSelector = '[data-filter]') {
      const list = $(listSelector);
      list.replaceChildren();
      const enabled = entries.filter(entry => entry.enabled);
      const next = enabled.reduce((best, entry) => !best || Number(entry.due) < Number(best.due) ? entry : best, null);
      const visible = entries.filter(entry => {
        if (['alarm', 'reminder', 'radio', 'tv', 'lottery'].includes(activeFilter)) return entry.kind === activeFilter;
        if (activeFilter === 'disabled') return !entry.enabled;
        return true;
      });
      document.querySelectorAll(filterSelector).forEach(button => {
        const buttonFilter = button.dataset.filter ?? button.dataset.serviceFilter;
        button.setAttribute('aria-pressed', String(buttonFilter === activeFilter));
      });

      if (!visible.length) {
        const empty = document.createElement('div');
        empty.className = 'empty-state';
        const icon = document.createElement('span');
        icon.className = 'empty-icon';
        icon.textContent = activeFilter === 'all' ? '✦' : '⌕';
        const message = document.createElement('div');
        message.textContent = listSelector === '#serviceList'
          ? (activeFilter === 'all' ? 'Chưa có lịch dịch vụ. Tạo lịch Radio, Live TV hoặc xổ số ở phía trên.' : 'Không có mục dịch vụ nào trong bộ lọc này.')
          : (activeFilter === 'all' ? 'Chưa có lịch nào. Tạo báo thức hoặc nhắc việc cá nhân ở phía trên nhé.' : 'Không có mục nào trong bộ lọc này.');
        empty.append(icon, message);
        list.append(empty);
        return;
      }

      visible.forEach(entry => {
        const recurring = Number(entry.days) !== 0;
        const isNext = Boolean(next && Number(next.id) === Number(entry.id));
        const card = document.createElement('article');
        const left = document.createElement('div');
        const top = document.createElement('div');
        const icon = document.createElement('span');
        const main = document.createElement('div');
        const titleLine = document.createElement('div');
        const title = document.createElement('strong');
        const kind = document.createElement('span');
        const date = document.createElement('div');
        const time = document.createElement('div');
        const meta = document.createElement('div');
        const actions = document.createElement('div');
        const toggle = document.createElement('button');
        const remove = document.createElement('button');
        const timestamp = Number(entry.due) || 0;

        card.className = 'event-card ' + (['alarm', 'reminder', 'lottery'].includes(entry.kind) ? entry.kind : 'media') + (entry.enabled ? '' : ' disabled') + (isNext ? ' next' : '');
        top.className = 'event-top';
        icon.className = 'event-icon';
        icon.setAttribute('aria-hidden', 'true');
        icon.textContent = entry.kind === 'alarm' ? '◷' : entry.kind === 'reminder' ? '✓' : entry.kind === 'radio' ? '♫' : entry.kind === 'lottery' ? '🎟' : '▣';
        main.className = 'event-main';
        titleLine.className = 'event-title-line';
        title.className = 'event-title';
        title.textContent = entry.title;
        kind.className = 'event-kind';
        kind.textContent = ({alarm:'BÁO THỨC', reminder:'NHẮC VIỆC', radio:'RADIO', tv:'LIVE TV', lottery:'XỔ SỐ'})[entry.kind] || 'LỊCH';
        date.className = 'event-date';
        date.textContent = formatDate(timestamp);
        time.className = 'event-time';
        time.textContent = formatTime(timestamp);
        meta.className = 'event-meta';
        meta.append(makeChip(entry.enabled ? 'Đang bật' : 'Đã tắt', entry.enabled ? 'status-on' : 'status-off'));
        meta.append(makeChip(recurring ? 'Lặp · ' + formatDays(entry.days) : 'Một lần'));
        if (isNext) meta.append(makeChip('Sắp tới', 'next-chip'));
        if (entry.kind === 'lottery' && Number(entry.retry_count) > 0 && entry.enabled)
          meta.append(makeChip('Chờ kết quả · lần ' + (Number(entry.retry_count) + 1) + '/4'));

        titleLine.append(title, kind);
        main.append(titleLine, date, time, meta);
        top.append(icon, main);
        left.append(top);
        actions.className = 'event-actions';
        toggle.type = 'button';
        toggle.className = 'compact subtle';
        toggle.textContent = entry.enabled ? 'Tắt lịch' : 'Bật lại';
        sendAction(toggle, { op: entry.enabled ? 'disable' : 'enable', id: entry.id });
        remove.type = 'button';
        remove.className = 'compact subtle danger';
        remove.textContent = 'Xóa';
        sendAction(remove, { op: 'delete', id: entry.id }, 'Xóa lịch “' + entry.title + '”?');
        if (entry.arrival_stage) {
          actions.textContent = 'Quản lý trong Kịp giờ';
          card.append(left, actions);
          list.append(card);
          return;
        }
        actions.append(toggle);
        if (entry.enabled && recurring) {
          const skip = document.createElement('button');
          skip.type = 'button';
          skip.className = 'compact';
          skip.textContent = 'Bỏ lần tới';
          sendAction(skip, { op: 'skip', id: entry.id }, 'Bỏ qua lần tới của “' + entry.title + '”?');
          actions.append(skip);
        }
        actions.append(remove);
        card.append(left, actions);
        list.append(card);
      });
    }

    const quickTimers = document.querySelectorAll('[data-quick-timer]');
    function updateQuickTimers() {
      const running = Boolean(latestState?.running);
      quickTimers.forEach(button => button.disabled = busy || !latestState?.available || running);
      setText('#quickTimerHelp', running ? 'Kết thúc phiên hiện tại để bắt đầu phiên mới.' :
        'Chọn thời lượng để bắt đầu ngay.');
    }
    function updateMediaScheduler() {
      const available = Boolean(latestState?.available && latestState?.clock_ready && latestState?.media_schedule_available);
      const kind = $('#mediaScheduleForm [name="kind"]');
      const media = $('#mediaSelect');
      kind.disabled = busy || !available;
      $('#mediaSearch').disabled = busy || !available;
      $('#loadMediaCatalog').disabled = busy || mediaCatalogBusy || !available;
      media.disabled = busy || !available || media.options.length <= 1;
      $('#mediaScheduleForm button[type="submit"]').disabled = busy || !available || !media.value;
      if (!latestState?.clock_ready)
        setText('#mediaCatalogStatus', 'Đang chờ đồng bộ giờ mạng trước khi tạo lịch.');
      else if (!latestState?.media_schedule_available)
        setText('#mediaCatalogStatus', 'Lịch phát cần worker PSRAM; lịch báo thức và nhắc việc vẫn hoạt động.');
    }
    function updateLotteryScheduler() {
      const available = Boolean(latestState?.available && latestState?.clock_ready && latestState?.media_schedule_available);
      const form = $('#lotteryScheduleForm');
      const hasDays = selectedDays('#lotteryDays') !== 0;
      form.elements.media_id.disabled = busy || !available;
      form.elements.time.disabled = busy || !available;
      $('#lotteryDays').querySelectorAll('input').forEach(input => input.disabled = busy || !available);
      form.querySelector('button[type="submit"]').disabled = busy || !available || !hasDays;
      const status = $('#lotteryScheduleStatus');
      status.classList.toggle('error', (!latestState?.media_schedule_available && Boolean(latestState?.available)) || !hasDays);
      status.textContent = !latestState?.clock_ready ? 'Đang chờ đồng bộ giờ mạng trước khi tạo lịch.'
        : !latestState?.media_schedule_available ? 'Lịch xổ số cần worker PSRAM; báo thức và nhắc việc vẫn hoạt động.'
        : !hasDays ? 'Chọn ít nhất một thứ trong tuần để lặp lịch xổ số.' : '';
    }
    $('#lotteryDays').addEventListener('change', updateLotteryScheduler);

    function render(state) {
      latestState = state;
      updateQuickTimers();
      updateMediaScheduler();
      updateLotteryScheduler();
      const connected = Boolean(state.available);
      $('#connection').textContent = connected ? 'Đã kết nối robot' : 'Lịch chưa sẵn sàng';
      $('#connectionPill').classList.toggle('offline', !connected);
      $('#clockState').textContent = !state.available ? 'LỊCH CHƯA SẴN SÀNG' :
        !state.storage_ok ? 'LỖI LƯU LỊCH' : state.clock_ready ? 'ĐỒNG BỘ' : 'CHỜ ĐỒNG BỘ';
      setText('#clock', state.clock_ready ? state.now : 'Đang chờ đồng bộ giờ mạng');
      const lunarDate = $('#lunarDate');
      const lunarLabel = state.lunar && state.lunar.available ? state.lunar.label : '';
      lunarDate.hidden = !lunarLabel;
      if (lunarLabel) lunarDate.lastElementChild.textContent = lunarLabel;
      $('#alert').hidden = !state.alert;
      setText('#alertText', state.alert || '');

      const remaining = Math.max(0, Number(state.remaining) || 0);
      setText('#digits', (remaining >= 3600 ? String(Math.floor(remaining / 3600)).padStart(2, '0') + ':' : '') +
        String(Math.floor(remaining / 60) % 60).padStart(2, '0') + ':' + String(remaining % 60).padStart(2, '0'));
      setText('#mode', state.running ? ({ focus: 'TẬP TRUNG', break: 'NGHỈ NGƠI', countdown: 'ĐẾM NGƯỢC' }[state.mode] || 'ĐANG CHẠY') : 'SẴN SÀNG');
      setText('#task', state.running ? state.title : 'Chọn một việc để bắt đầu');
      setText('#phase', state.running ? (state.paused ? 'Đang tạm dừng' : state.mode === 'countdown' ? 'Đang đếm ngược' : 'Vòng ' + state.round + ' / ' + state.rounds) : '');
      $('#visibility').dataset.op = state.visible ? 'hide' : 'show';
      setText('#visibility', state.visible ? 'Ẩn trên TFT' : 'Hiện trên TFT');

      const entries = Array.isArray(state.entries) ? state.entries : [];
      setText('#scheduleCount', entries.length + ' / 8 lịch');
      const serviceEntries = entries.filter(entry => ['radio', 'tv', 'lottery'].includes(entry.kind));
      const personalEntries = entries.filter(entry => !['radio', 'tv', 'lottery'].includes(entry.kind));
      setText('#serviceScheduleCount', serviceEntries.length + ' lịch');
      renderSchedule(serviceEntries, '#serviceList', serviceFilter, '[data-service-filter]');
      renderSchedule(personalEntries);
      renderArrival(entries);
    }

    async function send(data) {
      if (busy) return;
      busy = true;
      const enabledButtons = Array.from(document.querySelectorAll('button:enabled'));
      enabledButtons.forEach(button => button.disabled = true);
      setText('#msg', 'Đang cập nhật…');
      try {
        const response = await fetch('/api/time', {
          method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(data)
        });
        const state = await response.json();
        if (!response.ok || !state.ok) throw new Error(state.error || 'Không thực hiện được thao tác.');
        render(state);
        setText('#msg', 'Đã cập nhật lịch trên robot.');
      } catch (error) {
        setText('#msg', error.message || 'Robot chưa phản hồi.');
      } finally {
        busy = false;
        enabledButtons.forEach(button => button.disabled = false);
        updateQuickTimers();
        updateMediaScheduler();
        updateLotteryScheduler();
        $('#convertLunarDate').disabled = !$('#lunarConvertForm').elements.day.value;
        $('#useLunarResult').disabled = !convertedDate;
        $('#saveArrival').disabled = !arrivalDraft;
      }
    }

    document.querySelectorAll('[data-op]').forEach(button => {
      button.onclick = () => send(button.dataset.minutes
        ? { op: button.dataset.op, minutes: Number(button.dataset.minutes) }
        : { op: button.dataset.op });
    });
    quickTimers.forEach(button => {
      button.onclick = () => send(button.dataset.quickTimer === 'focus'
        ? { op:'pomodoro', title:'Tập trung', focus_minutes:25, break_minutes:5, rounds:1 }
        : { op:'countdown', seconds:Number(button.dataset.quickTimer) });
    });
    document.querySelectorAll('[data-filter]').forEach(button => {
      button.onclick = () => {
        currentFilter = button.dataset.filter;
        if (latestState) renderSchedule(Array.isArray(latestState.entries) ? latestState.entries : []);
      };
    });
    document.querySelectorAll('[data-service-filter]').forEach(button => {
      button.onclick = () => {
        serviceFilter = button.dataset.serviceFilter;
        if (latestState) {
          const entries = Array.isArray(latestState.entries) ? latestState.entries : [];
          renderSchedule(entries.filter(entry => ['radio', 'tv', 'lottery'].includes(entry.kind)),
            '#serviceList', serviceFilter, '[data-service-filter]');
        }
      };
    });

    function form(selector, convert) {
      $(selector).onsubmit = event => {
        event.preventDefault();
        const values = Object.fromEntries(new FormData(event.target));
        send(convert(values));
      };
    }
    function selectedDays(selector) {
      return [...$(selector).querySelectorAll('input:checked')].reduce((mask, input) => mask + Number(input.value), 0);
    }
    let mediaCatalogItems = [], mediaCatalogKind = '';
    function renderMediaCatalog(items, kind, query = '') {
      const normalized = query.trim().toLocaleLowerCase('vi');
      const visible = items.filter(item => item.enabled !== false &&
        (!normalized || kind !== 'radio' || String(item.name || '').toLocaleLowerCase('vi').includes(normalized)));
      const select = $('#mediaSelect');
      select.replaceChildren(new Option(kind === 'tv' && !normalized ? 'Tìm kênh theo tên hoặc tải trang khác' : 'Chọn nội dung phát', ''));
      visible.forEach(item => select.add(new Option(item.name || item.id, item.id)));
      const status = $('#mediaCatalogStatus');
      status.classList.remove('error');
      if (visible.length) {
        status.textContent = kind === 'tv' && !normalized
          ? 'Hiển thị ' + visible.length + ' kênh đầu. Nhập tên kênh rồi bấm Tải danh sách để tìm tiếp.'
          : 'Có ' + visible.length + (kind === 'radio' ? ' đài đã lưu.' : ' kết quả kênh.');
      } else {
        status.textContent = kind === 'radio' ? 'Chưa có đài radio phù hợp đã lưu trên robot.' : 'Không tìm thấy kênh phù hợp.';
      }
      updateMediaScheduler();
    }
    async function loadMediaCatalog() {
      if (mediaCatalogBusy || busy) return;
      mediaCatalogBusy = true;
      const kind = $('#mediaScheduleForm [name="kind"]').value;
      const query = $('#mediaSearch').value.trim();
      const status = $('#mediaCatalogStatus');
      status.classList.remove('error');
      status.textContent = 'Đang tải danh sách qua kết nối robot…';
      updateMediaScheduler();
      try {
        const url = kind === 'radio'
          ? '/api/radio/favorites'
          : '/api/tv/channels?query=' + encodeURIComponent(query) + '&page=0';
        const response = await fetch(url, {cache:'no-store'});
        const data = await response.json();
        if (!response.ok || data.ok === false) throw new Error(data.error || 'Chưa lấy được danh sách.');
        mediaCatalogKind = kind;
        mediaCatalogItems = Array.isArray(data.items) ? data.items : [];
        renderMediaCatalog(mediaCatalogItems, kind, query);
      } catch (error) {
        status.classList.add('error');
        status.textContent = error.message || 'Robot chưa lấy được danh sách nội dung.';
        $('#mediaSelect').replaceChildren(new Option('Không tải được danh sách', ''));
      } finally {
        mediaCatalogBusy = false;
        updateMediaScheduler();
      }
    }
    $('#mediaScheduleForm [name="kind"]').addEventListener('change', () => {
      $('#mediaSearch').value = '';
      $('#mediaSelect').replaceChildren(new Option('Đang tải danh sách…', ''));
      loadMediaCatalog();
    });
    $('#loadMediaCatalog').addEventListener('click', loadMediaCatalog);
    $('#mediaSearch').addEventListener('input', () => {
      if (mediaCatalogKind === 'radio')
        renderMediaCatalog(mediaCatalogItems, 'radio', $('#mediaSearch').value);
    });
    $('#mediaSelect').addEventListener('change', updateMediaScheduler);
    $('#mediaScheduleForm').addEventListener('submit', event => {
      event.preventDefault();
      const values = new FormData(event.currentTarget);
      const selected = $('#mediaSelect').selectedOptions[0];
      if (!values.get('media_id') || !selected) return;
      send({op:'add', kind:values.get('kind'), media_id:values.get('media_id'),
        title:selected.textContent, at:values.get('at'), days:selectedDays('#mediaDays')});
    });
    $('#lotteryScheduleForm').addEventListener('submit', event => {
      event.preventDefault();
      const values = new FormData(event.currentTarget);
      const selection = String(values.get('media_id'));
      const [hour, minute] = String(values.get('time') || '').split(':').map(Number);
      const days = selectedDays('#lotteryDays');
      if (days === 0 || !Number.isInteger(hour) || !Number.isInteger(minute)) return;
      const title = event.currentTarget.elements.media_id.selectedOptions[0]?.textContent || 'Kết quả xổ số';
      send({op:'add', kind:'lottery', media_id:selection, title,
        hour, minute, days});
    });
    loadMediaCatalog();
    let lunarPreviewRequest = 0;
    let lunarPreviewTimer = 0;
    async function updateReminderLunarPreview() {
      const output = $('#reminderLunarPreview');
      const solarDate = $('#reminderForm [name="at"]').value.slice(0, 10);
      const requestId = ++lunarPreviewRequest;
      if (!solarDate) {
        output.hidden = true;
        return;
      }
      const [year, month, day] = solarDate.split('-').map(Number);
      output.hidden = false;
      output.className = 'lunar-preview pending';
      output.textContent = '☾ Đang tính ngày âm…';
      try {
        const response = await fetch('/api/time', {
          method: 'POST', headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ op: 'lunar_date', day, month, year })
        });
        const result = await response.json();
        if (requestId !== lunarPreviewRequest) return;
        if (!response.ok || !result.ok || !result.lunar?.available)
          throw new Error(result.error || 'Không xác định được ngày âm cho ngày đã chọn.');
        output.className = 'lunar-preview';
        output.textContent = '☾ ' + result.lunar.label;
      } catch (error) {
        if (requestId !== lunarPreviewRequest) return;
        output.className = 'lunar-preview error';
        output.textContent = error.message || 'Chưa tính được ngày âm.';
      }
    }
    const arrivalForm = $('#arrivalForm');
    const arrivalOutput = $('#arrivalResult');
    let arrivalDraft = null, arrivalRevision = 0, arrivalPending = false;
    let arrivalFormEdited = false;
    function renderArrival(entries) {
      const target = entries.find(entry => entry.arrival_stage === 3);
      $('#arrivalActions').hidden = !target;
      if (!target) return;
      $('#arrivalActive').textContent = target.title + ' · ' + target.due_local.slice(0, 16);
      document.querySelectorAll('[data-arrival-stage]').forEach(button => {
        button.hidden = !entries.some(entry => entry.arrival_stage === Number(button.dataset.arrivalStage));
      });
      if (!arrivalFormEdited) {
        arrivalForm.elements.title.value = target.title.replace(/^Có mặt: /, '');
        arrivalForm.elements.at.value = target.due_local.slice(0, 16).replace(' ', 'T');
        for (const key of ['travel','prepare','buffer'])
          arrivalForm.elements[key].value = target[key];
      }
    }
    arrivalForm.addEventListener('input', () => {
      arrivalFormEdited = true;
      ++arrivalRevision;
      arrivalDraft = null;
      $('#saveArrival').disabled = true;
      arrivalOutput.textContent = '';
    });
    async function requestArrival(payload) {
      if (arrivalPending) return;
      arrivalPending = true;
      const revision = ++arrivalRevision;
      $('#saveArrival').disabled = true;
      try {
        const response = await fetch('/api/time', {
          method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(payload)
        });
        const data = await response.json();
        if (revision !== arrivalRevision) return;
        if (!response.ok || !data.ok) throw Error(data.error || 'Chưa xử lý được kế hoạch.');
        if (payload.op === 'arrival_preview') {
          arrivalDraft = payload;
          arrivalOutput.textContent = data.milestones.map(item =>
            item.label + ' · ' + item.local.slice(0, 16) + (item.past ? ' (đã qua)' : '')).join('\n');
        } else {
          arrivalDraft = null;
          arrivalOutput.textContent = {
            arrival_save:'Đã lưu các mốc còn lại.', arrival_cancel:'Đã hủy kế hoạch.',
            arrival_done:'Đã xác nhận mốc.'
          }[payload.op];
          if (Array.isArray(data.entries)) render(data);
        }
      } catch (error) {
        if (revision === arrivalRevision) arrivalOutput.textContent = error.message;
      } finally {
        arrivalPending = false;
        $('#saveArrival').disabled = !arrivalDraft;
      }
    }
    arrivalForm.addEventListener('submit', event => {
      event.preventDefault();
      if (arrivalPending) return;
      const values = new FormData(arrivalForm);
      arrivalDraft = null;
      requestArrival({op:'arrival_preview', title:String(values.get('title')).trim(),
        at:values.get('at'), prepare:Number(values.get('prepare')),
        travel:Number(values.get('travel')), buffer:Number(values.get('buffer'))});
    });
    $('#saveArrival').addEventListener('click', () => {
      if (arrivalDraft && ($('#arrivalActions').hidden || confirm('Thay kế hoạch Kịp giờ đang lưu?')))
        requestArrival({...arrivalDraft, op:'arrival_save'});
    });
    $('#cancelArrival').addEventListener('click', () => {
      if (confirm('Hủy các mốc trong kế hoạch Kịp giờ?')) requestArrival({op:'arrival_cancel'});
    });
    document.querySelectorAll('[data-arrival-stage]').forEach(button => {
      button.addEventListener('click', () =>
        requestArrival({op:'arrival_done', stage:Number(button.dataset.arrivalStage)}));
    });

    $('#showDailyBriefing').addEventListener('click', async event => {
      const button = event.currentTarget;
      const result = $('#dailyBriefingResult');
      button.disabled = true;
      result.textContent = 'Đang lấy tóm tắt…';
      try {
        const response = await fetch('/api/time', {
          method:'POST', headers:{'Content-Type':'application/json'},
          body:JSON.stringify({op:'daily_briefing'})
        });
        const data = await response.json();
        if (!response.ok || !data.ok) throw Error(data.error || 'Chưa lấy được tóm tắt.');
        const lines = data.entries.map(entry => entry.time + ' · ' + entry.title);
        if (!lines.length)
          lines.push(data.clock_ready ? 'Hôm nay không còn lịch.' : 'Robot chưa đồng bộ giờ.');
        lines.push(data.weather || 'Chưa có dữ liệu thời tiết gần đây.');
        if (data.preparation)
          lines.push('Chuẩn bị lúc ' + data.preparation.at.slice(11) + ' · ' + data.preparation.title);
        if (!data.display_queued) lines.push('TFT chưa sẵn sàng.');
        result.textContent = lines.join('\n');
      } catch (error) {
        result.textContent = error.message;
      } finally {
        button.disabled = false;
      }
    });

    const lunarConvertForm = $('#lunarConvertForm');
    const lunarConvertResult = $('#lunarConvertResult');
    const useLunarResult = $('#useLunarResult');
    const lunarDateChoices = $('#lunarDateChoices');
    let convertedDate = '';
    let conversionRevision = 0;
    const lunarFields = lunarConvertForm.elements;
    const lunarPicker = $('#lunarPicker');
    const pickedDate = $('#lunarPickedDate');
    const currentYear = new Date().getFullYear();
    for (let year = 1900; year <= 2100; ++year)
      lunarFields.year.add(new Option(year, year, false, year === currentYear));
    for (let month = 1; month <= 12; ++month)
      lunarFields.month.add(new Option(month, month));

    function resetLunarConversion() {
      ++conversionRevision;
      convertedDate = '';
      useLunarResult.disabled = true;
      lunarConvertResult.hidden = true;
      lunarDateChoices.replaceChildren();
    }

    const lunarDays = $('#lunarDays');
    for (let day = 1; day <= 30; ++day) {
      const button = document.createElement('button');
      button.type = 'button';
      button.className = 'subtle';
      button.textContent = day;
      button.setAttribute('aria-pressed', 'false');
      button.addEventListener('click', () => {
        lunarDays.querySelector('[aria-pressed="true"]')?.setAttribute('aria-pressed', 'false');
        button.setAttribute('aria-pressed', 'true');
        lunarFields.day.value = day;
        pickedDate.textContent = day + '/' + lunarFields.month.value + '/' + lunarFields.year.value;
        resetLunarConversion();
        $('#convertLunarDate').disabled = false;
        lunarPicker.open = false;
        $('#lunarPickerSummary').focus();
      });
      lunarDays.append(button);
    }
    lunarConvertForm.addEventListener('change', () => {
      lunarFields.day.value = '';
      lunarDays.querySelector('[aria-pressed="true"]')?.setAttribute('aria-pressed', 'false');
      pickedDate.textContent = 'Chọn ngày âm lịch';
      $('#convertLunarDate').disabled = true;
      resetLunarConversion();
    });
    lunarConvertForm.addEventListener('submit', async event => {
      event.preventDefault();
      resetLunarConversion();
      const revision = conversionRevision;
      const data = new FormData(lunarConvertForm);
      useLunarResult.disabled = true;
      if (!data.get('day')) return;
      lunarConvertResult.hidden = false;
      lunarConvertResult.className = 'lunar-preview pending';
      lunarConvertResult.textContent = 'Đang đổi ngày…';
      try {
        const response = await fetch('/api/time', {
          method: 'POST', headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({
            op: 'lunar_to_solar', day: Number(data.get('day')),
            month: Number(data.get('month')), year: Number(data.get('year'))
          })
        });
        const result = await response.json();
        if (revision !== conversionRevision) return;
        if (!response.ok || !result.ok)
          throw new Error(result.error || 'Chưa đổi được ngày âm.');
        lunarConvertResult.className = 'lunar-preview';
        const format = date => date.split('-').reverse().join('/');
        const chooseDate = (date, label = '') => {
          convertedDate = date;
          lunarConvertResult.textContent = 'Ngày dương · ' + format(date) + label;
          useLunarResult.disabled = false;
        };
        if (result.solar_date) {
          chooseDate(result.solar_date, result.leap_date ? ' · Tháng âm nhuận' : '');
        } else {
          lunarConvertResult.textContent = 'Ngày âm này có hai kết quả. Chọn ngày dương bạn muốn dùng.';
          for (const [label, date] of [['Tháng thường', result.regular_date], ['Tháng nhuận', result.leap_date]]) {
            const button = document.createElement('button');
            button.type = 'button';
            button.className = 'subtle';
            button.textContent = label + ' · ' + format(date);
            button.onclick = () => chooseDate(date, ' · ' + label);
            lunarDateChoices.append(button);
          }
        }
      } catch (error) {
        if (revision === conversionRevision) {
          lunarConvertResult.className = 'lunar-preview error';
          lunarConvertResult.textContent = error.message;
        }
      }
    });
    useLunarResult.addEventListener('click', () => {
      if (!convertedDate) return;
      const time = reminderDateInput.value.slice(11) || '09:00';
      reminderDateInput.value = convertedDate + 'T' + time;
      reminderDateInput.dispatchEvent(new Event('change', {bubbles: true}));
      reminderDateInput.focus();
    });

    const reminderDateInput = $('#reminderForm [name="at"]');
    const scheduleLunarPreview = () => {
      clearTimeout(lunarPreviewTimer);
      lunarPreviewTimer = setTimeout(updateReminderLunarPreview, 160);
    };
    reminderDateInput.addEventListener('input', scheduleLunarPreview);
    reminderDateInput.addEventListener('change', scheduleLunarPreview);
    form('#alarmForm', values => ({
      op: 'add', kind: 'alarm', title: values.title,
      hour: Number(values.time.split(':')[0]), minute: Number(values.time.split(':')[1]), days: selectedDays('#days')
    }));
    form('#reminderForm', values => ({
      op: 'add', kind: 'reminder', title: values.title, at: values.at, days: selectedDays('#reminderDays')
    }));
    form('#timerForm', values => ({
      op: 'countdown', title: values.title, seconds: Number(values.minutes) * 60 + Number(values.seconds)
    }));
    form('#pomoForm', values => ({
      op: 'pomodoro', title: values.title, focus_minutes: Number(values.focus_minutes),
      break_minutes: Number(values.break_minutes), long_break_minutes: Number(values.long_break_minutes),
      rounds: Number(values.rounds), silent: values.silent === 'on'
    }));

    async function poll() {
      if (polling || busy || document.hidden) return;
      polling = true;
      try {
        const response = await fetch('/api/time', { cache: 'no-store' });
        if (!response.ok) throw new Error('Robot chưa phản hồi.');
        render(await response.json());
      } catch (error) {
        $('#connection').textContent = 'Mất kết nối · đang thử lại';
        $('#connectionPill').classList.add('offline');
        setText('#clockState', 'MẤT KẾT NỐI');
      } finally {
        polling = false;
      }
    }
    poll();
    setInterval(poll, 2500);
  </script>
</body>
</html>)TIME";
