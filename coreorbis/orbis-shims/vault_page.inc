R"HTML(<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#080d16">
<title>PS5 Vault</title>
<style>
:root{
  --bg:#070b13; --bg2:#0b111d; --panel:#101828; --panel2:#151f31; --panel3:#1b273c;
  --line:rgba(160,185,225,.14); --line2:rgba(160,185,225,.24);
  --ink:#eef4ff; --muted:#91a1ba; --dim:#67768f;
  --blue:#6ca8ff; --blue2:#4b83ff; --cyan:#5bd6e8; --gold:#ffbf5a;
  --green:#3ed6a1; --red:#ff6473; --violet:#a58cff;
  --safe-b:env(safe-area-inset-bottom,0px);
  --shadow:0 18px 50px rgba(0,0,0,.42);
  --r:16px;
}
*{box-sizing:border-box}
html{background:var(--bg);}
body{
  margin:0; color:var(--ink); background:
    radial-gradient(1000px 600px at 8% -10%, rgba(72,120,255,.19), transparent 60%),
    radial-gradient(900px 540px at 100% 0%, rgba(84,210,220,.10), transparent 58%),
    radial-gradient(900px 700px at 50% 110%, rgba(130,86,255,.10), transparent 60%),
    var(--bg);
  font-family:-apple-system,BlinkMacSystemFont,"Segoe UI","Noto Sans SC","PingFang SC","Microsoft YaHei",sans-serif;
  font-size:15px; line-height:1.55; min-height:100vh; -webkit-font-smoothing:antialiased;
}
button,input,select,textarea{font:inherit;color:inherit}
button{cursor:pointer}
button:disabled{opacity:.5;cursor:not-allowed}
a{color:var(--blue)}
::selection{background:rgba(108,168,255,.35)}
.wrap{width:100%;max-width:1280px;margin:0 auto;padding:0 22px}
.hidden{display:none !important}
svg.i{width:1.1em;height:1.1em;flex:0 0 auto;fill:none;stroke:currentColor;stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round}
.muted{color:var(--muted)}
.dim{color:var(--dim)}

/* top bar */
.top{position:sticky;top:0;z-index:30;background:rgba(7,11,19,.82);backdrop-filter:blur(18px);-webkit-backdrop-filter:blur(18px);border-bottom:1px solid var(--line)}
.top-inner{display:flex;align-items:center;gap:18px;height:68px}
.brand{display:flex;align-items:center;gap:11px;text-decoration:none;color:inherit;flex:0 0 auto}
.logo{width:38px;height:38px;border-radius:12px;display:grid;place-items:center;background:linear-gradient(145deg,#2c5cff,#1ab6d8 60%,#7a4dff);box-shadow:0 8px 24px rgba(62,112,255,.36),inset 0 1px 0 rgba(255,255,255,.28)}
.logo svg{width:22px;height:22px}
.brand strong{display:block;font-size:17px;letter-spacing:.2px;line-height:1.2}
.brand span{display:block;font-size:11px;color:var(--muted);letter-spacing:.6px}
.top-stats{display:flex;gap:8px;margin-left:auto;align-items:center;flex-wrap:nowrap}
.stat{display:flex;align-items:center;gap:7px;padding:6px 11px;border:1px solid var(--line);border-radius:999px;background:rgba(16,24,40,.64);font-size:12.5px;color:var(--muted);white-space:nowrap}
.stat b{color:var(--ink);font-weight:650;font-variant-numeric:tabular-nums}
.stat .dot{width:6px;height:6px;border-radius:50%;background:var(--green);box-shadow:0 0 9px var(--green)}
.stat.offline .dot{background:var(--red);box-shadow:none}
.icon-btn{width:36px;height:36px;display:grid;place-items:center;border:1px solid var(--line);border-radius:11px;background:rgba(16,24,40,.64);color:var(--muted);transition:.18s}
.icon-btn:hover{color:var(--ink);border-color:var(--line2);background:var(--panel2)}
.icon-btn.spin svg{animation:spin 1s linear infinite}
@keyframes spin{to{transform:rotate(360deg)}}
.tabs{display:flex;gap:6px;padding:0 0 11px;overflow-x:auto;scrollbar-width:none}
.tabs::-webkit-scrollbar{display:none}
.tab{display:flex;align-items:center;gap:7px;padding:8px 15px;border:1px solid transparent;border-radius:10px;background:transparent;color:var(--muted);font-size:13.5px;font-weight:560;white-space:nowrap;transition:.16s}
.tab:hover{color:var(--ink);background:rgba(255,255,255,.04)}
.tab.active{color:#fff;background:linear-gradient(180deg,rgba(108,168,255,.22),rgba(108,168,255,.09));border-color:rgba(108,168,255,.38);box-shadow:inset 0 1px 0 rgba(255,255,255,.06)}
.view{padding:26px 0 120px;animation:fadeUp .22s ease both}
@keyframes fadeUp{from{opacity:0;transform:translateY(5px)}to{opacity:1;transform:none}}
.hero{display:flex;align-items:flex-end;justify-content:space-between;gap:20px;margin-bottom:20px;flex-wrap:wrap}
.eyebrow{font-size:11px;letter-spacing:2.1px;color:var(--blue);font-weight:700;margin-bottom:5px}
h1{margin:0;font-size:clamp(25px,4vw,36px);letter-spacing:-.6px;line-height:1.15;font-weight:720}
.hero p{margin:8px 0 0;color:var(--muted);max-width:650px;font-size:13.5px}
.hero-actions{display:flex;gap:9px;flex-wrap:wrap;align-items:center}
.btn{display:inline-flex;align-items:center;justify-content:center;gap:7px;border:1px solid var(--line);border-radius:11px;padding:9px 15px;background:var(--panel2);color:var(--ink);font-size:13.5px;font-weight:600;text-decoration:none;white-space:nowrap;transition:border-color .16s,background .16s,transform .1s,box-shadow .16s}
.btn:hover{border-color:var(--line2);background:var(--panel3)}
.btn:active{transform:translateY(1px)}
.btn.primary{border-color:rgba(108,168,255,.48);background:linear-gradient(180deg,#5f9cff,#3d76f2);box-shadow:0 10px 26px rgba(55,104,240,.29),inset 0 1px 0 rgba(255,255,255,.2)}
.btn.primary:hover{background:linear-gradient(180deg,#70a9ff,#4a80f5)}
.btn.tg{border-color:rgba(91,214,232,.4);background:linear-gradient(180deg,#2d9cb6,#1b7d99);box-shadow:0 10px 24px rgba(27,125,153,.24)}
.btn.tg:hover{background:linear-gradient(180deg,#38a8c2,#2287a3)}
.btn.danger{border-color:rgba(255,100,115,.38);background:rgba(255,100,115,.12);color:#ff9ba5}
.btn.danger:hover{background:rgba(255,100,115,.2);border-color:rgba(255,100,115,.55)}
.btn.small{padding:7px 11px;font-size:12.5px;border-radius:9px}
.btn.ghost{background:rgba(255,255,255,.035)}
.btn.busy{pointer-events:none;opacity:.65}
.btn.busy svg{animation:spin 1s linear infinite}
.grid-stats{display:flex;gap:10px;flex-wrap:wrap;margin:0 0 22px}
.gs{display:flex;gap:10px;align-items:center;padding:10px 14px;border:1px solid var(--line);border-radius:13px;background:rgba(16,24,40,.5);min-width:128px}
.gs .ic{width:30px;height:30px;border-radius:9px;display:grid;place-items:center;background:rgba(108,168,255,.12);color:var(--blue)}
.gs b{display:block;font-size:18px;line-height:1.1;font-variant-numeric:tabular-nums}
.gs span{display:block;font-size:11px;color:var(--muted);margin-top:3px}

/* game rail */
.section-head{display:flex;align-items:center;justify-content:space-between;gap:12px;margin:0 0 10px}
.section-head h2{font-size:15px;margin:0;font-weight:650;letter-spacing:.1px}
.section-head .hint{font-size:12px;color:var(--dim)}
.game-rail{display:flex;gap:11px;overflow-x:auto;padding:3px 3px 14px;margin:0 -3px 6px;scrollbar-width:thin;scrollbar-color:var(--line2) transparent;scroll-snap-type:x proximity}
.game-card{position:relative;flex:0 0 178px;min-height:90px;display:flex;align-items:center;gap:11px;padding:12px 12px;border:1px solid var(--line);border-radius:15px;background:linear-gradient(155deg,rgba(27,39,60,.9),rgba(14,22,36,.88));text-align:left;color:var(--ink);scroll-snap-align:start;transition:.16s;overflow:hidden}
.game-card::after{content:"";position:absolute;right:-28px;bottom:-34px;width:90px;height:90px;border-radius:50%;background:radial-gradient(circle,rgba(108,168,255,.18),transparent 70%);pointer-events:none}
.game-card:hover{border-color:var(--line2);transform:translateY(-1px)}
.game-card.active{border-color:rgba(108,168,255,.7);background:linear-gradient(155deg,rgba(47,79,138,.62),rgba(18,29,48,.94));box-shadow:0 0 0 1px rgba(108,168,255,.18),0 10px 26px rgba(0,0,0,.22)}
.game-card.all{background:linear-gradient(155deg,rgba(56,75,160,.72),rgba(17,45,67,.95))}
.game-text{min-width:0;position:relative;z-index:1}
.game-name{font-size:13px;font-weight:640;display:-webkit-box;-webkit-line-clamp:2;-webkit-box-orient:vertical;overflow:hidden;line-height:1.35}
.game-sub{font-size:11px;color:var(--muted);margin-top:5px;white-space:nowrap}
.game-pill{display:inline-block;margin-left:4px;padding:1px 5px;border-radius:5px;background:rgba(255,255,255,.07);font-size:10px;color:var(--muted)}
.gicon-wrap{position:relative;flex:0 0 auto;width:56px;height:56px;border-radius:13px;overflow:hidden;background:linear-gradient(145deg,#25324a,#121b2b);display:block;box-shadow:inset 0 0 0 1px rgba(255,255,255,.08)}
.gicon-wrap img{position:absolute;inset:0;width:100%;height:100%;object-fit:cover;z-index:1}
.gicon-fallback{position:absolute;inset:0;display:flex;align-items:center;justify-content:center;font-weight:700;font-size:22px;color:#d7e6ff;background:linear-gradient(145deg,#3c5c9e,#253459 55%,#4f3a86);letter-spacing:-1px}
.game-card .gicon-wrap{width:54px;height:54px}
.game-card.all .gicon-fallback{background:linear-gradient(145deg,#3c7bff,#1ba5c5 60%,#7356ff)}
.game-card.all .gicon-fallback svg{width:28px;height:28px;color:#fff;stroke-width:1.7}
.chips{display:flex;gap:7px;flex-wrap:wrap;align-items:center}
.chip{padding:6px 12px;border-radius:999px;border:1px solid var(--line);background:rgba(255,255,255,.025);color:var(--muted);font-size:12.5px;font-weight:550;transition:.15s}
.chip:hover{color:var(--ink);border-color:var(--line2)}
.chip.active{color:#dceaff;border-color:rgba(108,168,255,.52);background:rgba(108,168,255,.14)}
.filter-row{display:flex;gap:10px;flex-wrap:wrap;align-items:center;justify-content:space-between;margin:6px 0 16px}
.search{position:relative;flex:1 1 220px;max-width:330px}
.search svg{position:absolute;left:11px;top:50%;transform:translateY(-50%);width:15px;height:15px;color:var(--dim)}
.search input{width:100%;border:1px solid var(--line);border-radius:10px;background:rgba(10,16,27,.72);padding:8px 12px 8px 33px;font-size:13px;outline:none;transition:border-color .15s,box-shadow .15s}
.search input:focus{border-color:rgba(108,168,255,.55);box-shadow:0 0 0 3px rgba(108,168,255,.11)}
.filter-meta{font-size:12px;color:var(--dim);display:flex;align-items:center;gap:10px;flex-wrap:wrap}

/* gallery */
.date-group{margin-bottom:24px}
.date-head{display:flex;align-items:center;gap:9px;margin-bottom:10px}
.date-head h3{margin:0;font-size:13px;font-weight:600;color:#c6d2e5;letter-spacing:.15px}
.date-head .count{font-size:11px;color:var(--dim)}
.date-head::after{content:"";flex:1;height:1px;background:linear-gradient(90deg,var(--line),transparent)}
.media-grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(215px,1fr));gap:12px}
.tile{position:relative;border:1px solid rgba(160,185,225,.12);border-radius:14px;background:var(--panel);overflow:hidden;cursor:pointer;transition:border-color .16s,transform .16s,box-shadow .16s;outline:none}
.tile:hover{border-color:rgba(160,185,225,.32);transform:translateY(-2px);box-shadow:0 14px 26px rgba(0,0,0,.3)}
.tile:focus-visible{box-shadow:0 0 0 3px rgba(108,168,255,.4)}
.tile.sel{border-color:var(--blue);box-shadow:0 0 0 1px var(--blue),0 0 24px rgba(64,126,255,.2)}
.thumb{position:relative;aspect-ratio:16/9;background:linear-gradient(140deg,#1c2a42,#0e1726 55%,#201b37);overflow:hidden}
.thumb .ph{position:absolute;inset:0;display:flex;align-items:center;justify-content:center;color:rgba(200,220,255,.35)}
.thumb .ph svg{width:38px;height:38px;stroke-width:1.4}
.thumb img{position:absolute;inset:0;width:100%;height:100%;object-fit:cover;display:block;transition:transform .3s}
.tile:hover .thumb img{transform:scale(1.025)}
.thumb::after{content:"";position:absolute;inset:0;background:linear-gradient(180deg,transparent 55%,rgba(4,8,15,.7));pointer-events:none}
.badge{position:absolute;z-index:2;top:8px;right:8px;display:inline-flex;align-items:center;gap:4px;padding:3px 7px;border-radius:7px;background:rgba(6,11,19,.72);backdrop-filter:blur(8px);font-size:10.5px;color:#dbe7fb;border:1px solid rgba(255,255,255,.12);line-height:1.25}
.badge svg{width:11px;height:11px}
.tile-check{position:absolute;z-index:4;top:8px;left:8px;width:26px;height:26px;border-radius:8px;border:1.5px solid rgba(255,255,255,.6);background:rgba(5,10,19,.55);backdrop-filter:blur(8px);display:grid;place-items:center;color:transparent;padding:0;opacity:0;pointer-events:none;transition:.15s}
.tile-check svg{width:15px;height:15px;stroke-width:2.6}
body.selecting-media .tile-check,.tile.sel .tile-check{opacity:1;pointer-events:auto}
.tile.sel .tile-check{background:var(--blue2);border-color:var(--blue);color:#fff}
.tile-meta{position:relative;z-index:2;padding:9px 11px 10px;display:flex;align-items:center;gap:7px;justify-content:space-between}
.tile-name{min-width:0;font-size:11.5px;color:#d2dcec;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.tile-sub{font-size:10.5px;color:var(--dim);white-space:nowrap}
.play{position:absolute;z-index:3;width:42px;height:42px;left:50%;top:50%;transform:translate(-50%,-50%);border-radius:50%;display:grid;place-items:center;background:rgba(7,13,24,.58);border:1px solid rgba(255,255,255,.37);backdrop-filter:blur(7px);box-shadow:0 8px 24px rgba(0,0,0,.25);pointer-events:none}
.play svg{width:18px;height:18px;fill:#fff;stroke:none;margin-left:2px}
.loadmore{display:flex;justify-content:center;margin:8px 0 0}
.empty{padding:54px 20px;text-align:center;border:1px dashed var(--line2);border-radius:16px;color:var(--muted);background:rgba(16,24,40,.35)}
.empty .big{width:56px;height:56px;margin:0 auto 12px;border-radius:16px;background:rgba(108,168,255,.09);border:1px solid var(--line);display:grid;place-items:center;color:var(--blue)}
.empty .big svg{width:27px;height:27px;stroke-width:1.5}
.empty h3{margin:0 0 5px;color:#cbd7ea;font-size:15px;font-weight:600}
.empty p{margin:0 auto;max-width:420px;font-size:12.5px}
.loading{padding:46px 0;text-align:center;color:var(--muted);font-size:13px}
.skeleton-grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(215px,1fr));gap:12px}
.sk{aspect-ratio:16/9;border-radius:14px;background:linear-gradient(100deg,var(--panel) 30%,var(--panel2) 50%,var(--panel) 70%);background-size:200% 100%;animation:sk 1.4s infinite}
@keyframes sk{to{background-position:-200% 0}}

/* saves */
.saves-list{display:flex;flex-direction:column;gap:9px}
.save-card{position:relative;display:flex;align-items:center;gap:13px;padding:12px 14px;border:1px solid var(--line);border-radius:14px;background:rgba(16,24,40,.62);cursor:pointer;transition:.15s}
.save-card:hover{border-color:var(--line2);background:rgba(21,32,51,.8)}
.save-card.sel{border-color:rgba(108,168,255,.72);background:rgba(33,56,94,.48);box-shadow:0 0 0 1px rgba(108,168,255,.12)}
.save-card .gicon-wrap{width:46px;height:46px;border-radius:11px}
.save-check{width:24px;height:24px;flex:0 0 auto;border-radius:8px;border:1.5px solid rgba(190,210,240,.35);display:grid;place-items:center;color:transparent;background:rgba(7,12,21,.45);padding:0;transition:.15s}
.save-check svg{width:14px;height:14px;stroke-width:2.6}
.save-card.sel .save-check{background:var(--blue2);border-color:var(--blue);color:#fff}
.save-main{flex:1;min-width:0}
.save-title{display:flex;align-items:center;gap:8px;flex-wrap:wrap}
.save-title strong{font-size:13.5px;font-weight:620;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;max-width:100%}
.kind{font-size:10px;padding:2px 6px;border-radius:5px;border:1px solid var(--line);color:var(--muted);background:rgba(255,255,255,.03);white-space:nowrap}
.kind.ps5{color:#a9ccff;border-color:rgba(108,168,255,.32);background:rgba(108,168,255,.1)}
.save-meta{font-size:11.5px;color:var(--dim);margin-top:4px;display:flex;gap:10px;flex-wrap:wrap}
.save-right{text-align:right;flex:0 0 auto;font-size:11.5px;color:var(--muted)}
.save-right b{display:block;color:#dbe7fb;font-size:12.5px;font-weight:600;font-variant-numeric:tabular-nums}

/* job card */
.job{margin:0 0 18px;border:1px solid rgba(108,168,255,.30);border-radius:15px;background:linear-gradient(150deg,rgba(28,46,79,.82),rgba(13,21,35,.9));overflow:hidden;box-shadow:0 12px 34px rgba(0,0,0,.22)}
.job-top{display:flex;gap:12px;align-items:center;padding:12px 14px}
.job-ic{width:34px;height:34px;flex:0 0 auto;border-radius:10px;display:grid;place-items:center;background:rgba(108,168,255,.16);color:var(--blue)}
.job-ic.run svg{animation:spin 1.2s linear infinite}
.job-ic.ok{background:rgba(62,214,161,.13);color:var(--green)}
.job-ic.warn{background:rgba(255,191,90,.13);color:var(--gold)}
.job-ic.err{background:rgba(255,100,115,.13);color:var(--red)}
.job-main{flex:1;min-width:0}
.job-title{display:flex;align-items:center;gap:8px;font-size:13px;font-weight:620;flex-wrap:wrap}
.job-state{font-size:10.5px;font-weight:550;padding:2px 7px;border-radius:6px;background:rgba(255,255,255,.07);color:var(--muted)}
.job-msg{font-size:11.5px;color:var(--muted);margin-top:3px;overflow-wrap:anywhere}
.job-progress{height:4px;border-radius:999px;background:rgba(255,255,255,.08);overflow:hidden;margin-top:8px}
.job-progress i{display:block;height:100%;width:0;border-radius:inherit;background:linear-gradient(90deg,var(--blue),var(--cyan));transition:width .35s}
.job-progress.indet i{width:35%;animation:indet 1.25s ease-in-out infinite}
@keyframes indet{0%{margin-left:-35%}100%{margin-left:100%}}
.job-numbers{display:flex;gap:12px;flex-wrap:wrap;font-size:11px;color:var(--muted);margin-top:7px}
.job-numbers b{color:var(--ink);font-weight:600}
.job-logbtn{border:1px solid var(--line);background:rgba(255,255,255,.03);border-radius:8px;padding:5px 8px;font-size:11.5px;color:var(--muted)}
.job-logbtn:hover{color:var(--ink);border-color:var(--line2)}
.job-logs{display:none;max-height:180px;overflow:auto;margin:0;padding:0 14px 12px 60px;font-family:ui-monospace,SFMono-Regular,Consolas,monospace;font-size:11px;color:#9fb1ca;white-space:pre-wrap;overflow-wrap:anywhere}
.job.open .job-logs{display:block}
.job-logs div{padding:2px 0;border-bottom:1px solid rgba(255,255,255,.035)}

/* settings */
.settings-grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:16px}
.set-card{border:1px solid var(--line);border-radius:16px;background:rgba(16,24,40,.62);padding:18px;min-width:0}
.set-card.wide{grid-column:1/-1}
.set-head{display:flex;align-items:flex-start;gap:10px;margin-bottom:14px}
.set-ic{width:34px;height:34px;flex:0 0 auto;border-radius:10px;display:grid;place-items:center;background:rgba(108,168,255,.12);color:var(--blue)}
.set-head h2{font-size:14.5px;margin:0;font-weight:650}
.set-head p{margin:3px 0 0;font-size:11.5px;color:var(--muted);line-height:1.5}
.fields{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:12px}
.field{min-width:0}
.field.full{grid-column:1/-1}
.field label{display:block;font-size:11.5px;color:#adbcd2;margin-bottom:5px;font-weight:550}
.field .tip{font-size:10.5px;color:var(--dim);margin-top:4px;line-height:1.45}
.inp{width:100%;border:1px solid var(--line);border-radius:9px;background:rgba(7,12,21,.66);padding:9px 11px;font-size:13px;outline:none;transition:border-color .15s,box-shadow .15s;min-width:0}
.inp:focus{border-color:rgba(108,168,255,.58);box-shadow:0 0 0 3px rgba(108,168,255,.10)}
.inp::placeholder{color:#58677e}
.check{display:flex;align-items:center;gap:8px;font-size:12px;color:var(--muted);cursor:pointer;margin-top:6px}
.check input{width:15px;height:15px;accent-color:var(--blue2)}
.set-actions{display:flex;gap:9px;align-items:center;flex-wrap:wrap;margin-top:14px}
.set-msg{font-size:11.5px;color:var(--muted);min-width:0;overflow-wrap:anywhere}
.set-msg.ok{color:var(--green)}
.set-msg.bad{color:#ff929d}
.pw-state{font-size:10.5px;color:var(--dim);margin-left:5px}
.alert{display:flex;gap:10px;align-items:flex-start;padding:11px 13px;border-radius:11px;background:rgba(255,191,90,.07);border:1px solid rgba(255,191,90,.2);color:#dcc08e;font-size:11.5px;line-height:1.55;margin-bottom:14px}
.alert svg{width:16px;height:16px;margin-top:2px;color:var(--gold)}
.footer{padding:8px 0 24px;color:var(--dim);font-size:11px;display:flex;justify-content:space-between;gap:12px;flex-wrap:wrap}

/* selection dock */
.dock{position:fixed;left:0;right:0;bottom:0;z-index:35;padding:10px 0 calc(10px + var(--safe-b));background:rgba(8,13,22,.9);backdrop-filter:blur(18px);-webkit-backdrop-filter:blur(18px);border-top:1px solid var(--line2);box-shadow:0 -18px 42px rgba(0,0,0,.34)}
.dock-inner{display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap}
.sel-info{display:flex;align-items:center;gap:10px;font-size:13px;color:var(--muted);white-space:nowrap}
.sel-info b{color:#fff;font-size:17px;font-variant-numeric:tabular-nums}
.sel-info button{border:0;background:none;color:var(--blue);padding:3px 0;font-size:12px;text-decoration:underline;text-underline-offset:3px}
.dock-actions{display:flex;gap:8px;flex-wrap:wrap;align-items:center}

/* lightbox */
.modal{position:fixed;inset:0;z-index:60;display:flex;align-items:center;justify-content:center;background:rgba(2,5,10,.88);backdrop-filter:blur(10px);-webkit-backdrop-filter:blur(10px);padding:24px}
.modal.hidden{display:none}
.lb-box{width:min(1120px,100%);max-height:100%;display:flex;flex-direction:column;gap:12px}
.lb-top{display:flex;align-items:center;gap:12px;min-width:0}
.lb-info{min-width:0;flex:1}
.lb-info strong{display:block;font-size:13.5px;font-weight:620;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.lb-info span{display:block;font-size:11.5px;color:var(--muted);margin-top:2px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.lb-actions{display:flex;gap:8px;align-items:center;flex:0 0 auto}
.lb-stage{position:relative;min-height:120px;display:flex;align-items:center;justify-content:center;border-radius:16px;overflow:hidden;background:#050912;border:1px solid var(--line);box-shadow:var(--shadow)}
.lb-stage img,.lb-stage video{display:block;width:100%;max-height:76vh;object-fit:contain;background:#03060c}
.lb-nav{position:absolute;top:50%;transform:translateY(-50%);width:42px;height:42px;border-radius:50%;border:1px solid rgba(255,255,255,.2);background:rgba(6,12,22,.62);display:grid;place-items:center;color:#fff;z-index:3;backdrop-filter:blur(8px)}
.lb-nav:hover{background:rgba(20,34,58,.85)}
.lb-prev{left:12px}.lb-next{right:12px}
.lb-count{text-align:center;font-size:11.5px;color:var(--muted)}

/* toast */
#toasts{position:fixed;z-index:80;right:16px;top:80px;display:flex;flex-direction:column;gap:8px;align-items:flex-end;pointer-events:none;max-width:min(420px,calc(100vw - 32px))}
.toast{padding:10px 13px;border:1px solid var(--line2);border-radius:11px;background:rgba(19,30,48,.96);box-shadow:0 12px 34px rgba(0,0,0,.4);font-size:12.5px;color:#e7eefc;animation:toastIn .2s ease both;pointer-events:auto;display:flex;gap:8px;align-items:flex-start;overflow-wrap:anywhere}
.toast.ok{border-color:rgba(62,214,161,.35)}
.toast.bad{border-color:rgba(255,100,115,.45)}
.toast .ti{flex:0 0 auto;margin-top:2px;color:var(--green)}
.toast.bad .ti{color:var(--red)}
.toast .ti svg{width:15px;height:15px}
@keyframes toastIn{from{opacity:0;transform:translateY(-6px)}to{opacity:1;transform:none}}

@media (max-width:960px){
  .settings-grid{grid-template-columns:1fr}
  .top-stats .stat.opt{display:none}
}
@media (max-width:700px){
  .wrap{padding:0 14px}
  .top-inner{height:58px;gap:10px}
  .brand span{display:none}
  .brand strong{font-size:15.5px}
  .logo{width:34px;height:34px;border-radius:10px}
  .top-stats{gap:5px}
  .top-stats .stat{display:none}
  .top-stats .stat.net{display:flex;padding:5px 8px}
  .tabs{gap:3px;padding-bottom:9px}
  .tab{padding:7px 11px;font-size:12.5px}
  .view{padding-top:18px;padding-bottom:150px}
  .hero{align-items:flex-start}
  .hero-actions{width:100%}
  .hero-actions .btn{flex:1 1 auto}
  .media-grid{grid-template-columns:repeat(2,minmax(0,1fr));gap:9px}
  .skeleton-grid{grid-template-columns:repeat(2,minmax(0,1fr));gap:9px}
  .tile-meta{padding:7px 8px 8px;display:block}
  .tile-sub{margin-top:2px}
  .game-card{flex-basis:154px;padding:10px;gap:9px;min-height:80px}
  .game-card .gicon-wrap{width:46px;height:46px;border-radius:11px}
  .game-name{font-size:12px}
  .game-sub{font-size:10px}
  .play{width:34px;height:34px}
  .filter-row{gap:9px}
  .search{max-width:none;flex-basis:100%}
  .dock-inner{gap:8px}
  .dock-actions{width:100%}
  .dock-actions .btn{flex:1 1 auto;padding:9px 10px;font-size:12.5px}
  .sel-info{font-size:12px}
  .fields{grid-template-columns:1fr}
  .save-card{padding:10px 12px;gap:9px}
  .save-right{font-size:10.5px}
  .save-right b{font-size:11.5px}
  .modal{padding:10px}
  .lb-nav{width:36px;height:36px}
  .lb-prev{left:6px}.lb-next{right:6px}
  .lb-actions .btn.download-label{display:none}
  #toasts{top:68px;right:10px}
  .footer{padding-bottom:6px}
}
</style>
</head>
<body>
<svg width="0" height="0" style="position:absolute" aria-hidden="true">
  <symbol id="i-gamepad" viewBox="0 0 24 24"><path d="M6.5 7h11a4.5 4.5 0 0 1 4.4 5.4l-.9 4.1a2.8 2.8 0 0 1-4.9 1.3L15 16H9l-1.1 1.8a2.8 2.8 0 0 1-4.9-1.3l-.9-4.1A4.5 4.5 0 0 1 6.5 7Z"/><path d="M7.5 10v4M5.5 12h4M15.5 11.5h.01M17.8 13.5h.01"/></symbol>
  <symbol id="i-image" viewBox="0 0 24 24"><rect x="3" y="4" width="18" height="16" rx="3"/><circle cx="8.5" cy="9.5" r="1.5"/><path d="m21 15-5-4.5a2 2 0 0 0-2.6.1L4 19"/></symbol>
  <symbol id="i-video" viewBox="0 0 24 24"><rect x="3" y="5" width="13" height="14" rx="3"/><path d="m16 10 4.6-2.6a.8.8 0 0 1 1.2.7v7.8a.8.8 0 0 1-1.2.7L16 14"/></symbol>
  <symbol id="i-cloud" viewBox="0 0 24 24"><path d="M7 18a4.5 4.5 0 0 1-.7-8.95A6 6 0 0 1 18 8.5a4.7 4.7 0 0 1-.5 9.5H7Z"/><path d="M12 12v5M9.8 14.2 12 12l2.2 2.2"/></symbol>
  <symbol id="i-trash" viewBox="0 0 24 24"><path d="M4 7h16M9 7V4.8c0-.4.4-.8.8-.8h4.4c.4 0 .8.4.8.8V7M6.5 7l.8 12.2c.1.5.5.8 1 .8h7.4c.5 0 .9-.3 1-.8L17.5 7M10 11v5M14 11v5"/></symbol>
  <symbol id="i-send" viewBox="0 0 24 24"><path d="m21 3-9.2 18-2.2-7.6L2 11.2 21 3Z"/><path d="M9.6 13.4 21 3"/></symbol>
  <symbol id="i-download" viewBox="0 0 24 24"><path d="M12 3v12M7.5 10.5 12 15l4.5-4.5M4 20h16"/></symbol>
  <symbol id="i-refresh" viewBox="0 0 24 24"><path d="M20 7v5h-5M4 17v-5h5"/><path d="M6.1 9A7 7 0 0 1 19 12M17.9 15A7 7 0 0 1 5 12"/></symbol>
  <symbol id="i-check" viewBox="0 0 24 24"><path d="m4.5 12.5 5 5L19.5 6.5"/></symbol>
  <symbol id="i-select" viewBox="0 0 24 24"><rect x="4" y="4" width="16" height="16" rx="4"/><path d="m8 12.2 2.7 2.7L16 9"/></symbol>
  <symbol id="i-save" viewBox="0 0 24 24"><path d="M5 4h11l3 3v13H5V4Z"/><path d="M8 4v5h7V4M8 20v-6h8v6"/></symbol>
  <symbol id="i-settings" viewBox="0 0 24 24"><circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.7 1.7 0 0 0 .3 1.9l.1.1-2.8 2.8-.1-.1a1.7 1.7 0 0 0-1.9-.3 1.7 1.7 0 0 0-1 1.6v.2h-4V21a1.7 1.7 0 0 0-1-1.6 1.7 1.7 0 0 0-1.9.3l-.1.1L4.2 17l.1-.1a1.7 1.7 0 0 0 .3-1.9A1.7 1.7 0 0 0 3 14H2.8v-4H3a1.7 1.7 0 0 0 1.6-1 1.7 1.7 0 0 0-.3-1.9L4.2 7 7 4.2l.1.1a1.7 1.7 0 0 0 1.9.3A1.7 1.7 0 0 0 10 3v-.2h4V3a1.7 1.7 0 0 0 1 1.6 1.7 1.7 0 0 0 1.9-.3l.1-.1L19.8 7l-.1.1a1.7 1.7 0 0 0-.3 1.9 1.7 1.7 0 0 0 1.6 1h.2v4H21a1.7 1.7 0 0 0-1.6 1Z"/></symbol>
  <symbol id="i-close" viewBox="0 0 24 24"><path d="m6 6 12 12M18 6 6 18"/></symbol>
  <symbol id="i-prev" viewBox="0 0 24 24"><path d="m15 5-7 7 7 7"/></symbol>
  <symbol id="i-next" viewBox="0 0 24 24"><path d="m9 5 7 7-7 7"/></symbol>
  <symbol id="i-search" viewBox="0 0 24 24"><circle cx="11" cy="11" r="7"/><path d="m20 20-4-4"/></symbol>
  <symbol id="i-warn" viewBox="0 0 24 24"><path d="M12 3 2.8 19.5h18.4L12 3Z"/><path d="M12 9v5M12 17h.01"/></symbol>
  <symbol id="i-play" viewBox="0 0 24 24"><path d="M8 5v14l11-7L8 5Z"/></symbol>
  <symbol id="i-link" viewBox="0 0 24 24"><path d="M10 14a4 4 0 0 0 5.7 0l3-3a4 4 0 0 0-5.7-5.7l-1.2 1.2"/><path d="M14 10a4 4 0 0 0-5.7 0l-3 3a4 4 0 0 0 5.7 5.7l1.2-1.2"/></symbol>
  <symbol id="i-shield" viewBox="0 0 24 24"><path d="M12 3 5 6v5c0 4.6 2.9 8 7 10 4.1-2 7-5.4 7-10V6l-7-3Z"/><path d="m9 12 2.2 2.2L15.2 10"/></symbol>
  <symbol id="i-info" viewBox="0 0 24 24"><circle cx="12" cy="12" r="9"/><path d="M12 11v5M12 8h.01"/></symbol>
  <symbol id="i-loader" viewBox="0 0 24 24"><path d="M20 12a8 8 0 1 1-2.3-5.7"/></symbol>
</svg>

<header class="top">
  <div class="wrap top-inner">
    <div class="brand">
      <span class="logo"><svg class="i" viewBox="0 0 24 24" style="width:22px;height:22px;stroke-width:1.9"><path d="M7 4h10a3 3 0 0 1 3 3v10a3 3 0 0 1-3 3H7a3 3 0 0 1-3-3V7a3 3 0 0 1 3-3Z"/><path d="M9 8.5v4M7 10.5h4M15 10h.01M17.2 12.5h.01"/></svg></span>
      <div><strong>PS5 Vault</strong><span>截图 · 录像 · 存档管家</span></div>
    </div>
    <div class="top-stats">
      <span class="stat net" id="netStat"><span class="dot"></span><span id="netText">连接中</span></span>
      <span class="stat opt"><svg class="i" viewBox="0 0 24 24"><use href="#i-image"/></svg><b id="stPhotos">–</b> 截图</span>
      <span class="stat opt"><svg class="i" viewBox="0 0 24 24"><use href="#i-video"/></svg><b id="stVideos">–</b> 视频</span>
      <span class="stat opt"><svg class="i" viewBox="0 0 24 24"><use href="#i-save"/></svg><b id="stSaves">–</b> 存档</span>
      <span class="stat opt" title="通过 Telegram 发送的文件数"><svg class="i" viewBox="0 0 24 24"><use href="#i-send"/></svg><b id="stSent">–</b> 已发</span>
      <button class="icon-btn" id="refreshBtn" title="刷新" aria-label="刷新"><svg class="i" viewBox="0 0 24 24"><use href="#i-refresh"/></svg></button>
    </div>
  </div>
  <nav class="tabs wrap" role="tablist" aria-label="主导航">
    <button class="tab active" data-tab="media" role="tab" aria-selected="true"><svg class="i" viewBox="0 0 24 24"><use href="#i-image"/></svg>媒体库</button>
    <button class="tab" data-tab="saves" role="tab" aria-selected="false"><svg class="i" viewBox="0 0 24 24"><use href="#i-save"/></svg>游戏存档</button>
    <button class="tab" data-tab="settings" role="tab" aria-selected="false"><svg class="i" viewBox="0 0 24 24"><use href="#i-settings"/></svg>备份设置</button>
  </nav>
</header>

<main class="wrap">
  <section id="jobCard" class="job hidden" aria-live="polite">
    <div class="job-top">
      <div class="job-ic" id="jobIc"><svg class="i" viewBox="0 0 24 24"><use href="#i-loader"/></svg></div>
      <div class="job-main">
        <div class="job-title"><span id="jobName">后台任务</span><span class="job-state" id="jobState">准备中</span></div>
        <div class="job-msg" id="jobMsg">等待开始…</div>
        <div class="job-progress" id="jobProgressWrap"><i id="jobProgress"></i></div>
        <div class="job-numbers" id="jobNumbers"></div>
      </div>
      <button class="job-logbtn" id="jobLogBtn" type="button">日志</button>
    </div>
    <div class="job-logs" id="jobLogs"></div>
  </section>

  <section class="view" id="view-media">
    <div class="hero">
      <div>
        <div class="eyebrow">MEDIA LIBRARY</div>
        <h1>截图与视频</h1>
        <p>按游戏整理你的 PS5 截图和录像。照片按内容哈希保存与比对，网盘已有相同数据时直接跳过；视频按同名同大小跳过。</p>
      </div>
      <div class="hero-actions">
        <button class="btn primary" id="backupAllCaps" type="button"><svg class="i" viewBox="0 0 24 24"><use href="#i-cloud"/></svg>一键备份全部到网盘</button>
        <button class="btn ghost" id="selectCapsBtn" type="button"><svg class="i" viewBox="0 0 24 24"><use href="#i-select"/></svg>多选</button>
      </div>
    </div>
    <div class="grid-stats">
      <div class="gs"><span class="ic"><svg class="i" viewBox="0 0 24 24"><use href="#i-image"/></svg></span><div><b id="msPhotos">–</b><span>截图</span></div></div>
      <div class="gs"><span class="ic" style="color:var(--cyan);background:rgba(91,214,232,.11)"><svg class="i" viewBox="0 0 24 24"><use href="#i-video"/></svg></span><div><b id="msVideos">–</b><span>视频</span></div></div>
      <div class="gs"><span class="ic" style="color:var(--gold);background:rgba(255,191,90,.11)"><svg class="i" viewBox="0 0 24 24"><use href="#i-gamepad"/></svg></span><div><b id="msGames">–</b><span>游戏</span></div></div>
      <div class="gs"><span class="ic" style="color:var(--green);background:rgba(62,214,161,.11)"><svg class="i" viewBox="0 0 24 24"><use href="#i-cloud"/></svg></span><div><b id="msSize">–</b><span>占用空间</span></div></div>
    </div>
    <div class="section-head"><h2>按游戏管理</h2><span class="hint">点击游戏磁贴筛选 · 图标来自主机</span></div>
    <div class="game-rail" id="gameRail"><div class="loading">正在读取游戏…</div></div>
    <div class="filter-row">
      <div class="chips" id="typeChips">
        <button class="chip active" data-type="all" type="button">全部</button>
        <button class="chip" data-type="p" type="button"><svg class="i" viewBox="0 0 24 24" style="width:13px;height:13px;vertical-align:-2px"><use href="#i-image"/></svg> 截图</button>
        <button class="chip" data-type="v" type="button"><svg class="i" viewBox="0 0 24 24" style="width:13px;height:13px;vertical-align:-2px"><use href="#i-video"/></svg> 视频</button>
      </div>
      <div class="search"><svg class="i" viewBox="0 0 24 24"><use href="#i-search"/></svg><input id="mediaSearch" type="search" placeholder="搜索游戏名或文件名…" autocomplete="off" aria-label="搜索媒体"></div>
      <div class="filter-meta" id="filterMeta"></div>
    </div>
    <div id="gallery"><div class="loading">正在读取媒体库…</div></div>
  </section>

  <section class="view hidden" id="view-saves">
    <div class="hero">
      <div>
        <div class="eyebrow">SAVE DATA</div>
        <h1>游戏存档</h1>
        <p>选择主机上的游戏存档，打包成不加密的 ZIP 压缩包（DEFLATE）上传到 WebDAV 的 <code>saves/</code> 目录。压缩包名带内容哈希与时间，网盘已有相同内容时会直接跳过，无需下载比对。</p>
      </div>
      <div class="hero-actions">
        <button class="btn primary" id="backupAllSaves" type="button"><svg class="i" viewBox="0 0 24 24"><use href="#i-cloud"/></svg>一键备份全部存档</button>
        <button class="btn ghost" id="selectAllSavesBtn" type="button"><svg class="i" viewBox="0 0 24 24"><use href="#i-select"/></svg>全选</button>
      </div>
    </div>
    <div class="grid-stats">
      <div class="gs"><span class="ic" style="color:var(--gold);background:rgba(255,191,90,.11)"><svg class="i" viewBox="0 0 24 24"><use href="#i-save"/></svg></span><div><b id="svCount">–</b><span>存档</span></div></div>
      <div class="gs"><span class="ic" style="color:var(--blue);background:rgba(108,168,255,.11)"><svg class="i" viewBox="0 0 24 24"><use href="#i-gamepad"/></svg></span><div><b id="svGames">–</b><span>游戏</span></div></div>
      <div class="gs"><span class="ic" style="color:var(--green);background:rgba(62,214,161,.11)"><svg class="i" viewBox="0 0 24 24"><use href="#i-cloud"/></svg></span><div><b id="svSize">–</b><span>总大小</span></div></div>
    </div>
    <div class="filter-row" style="margin-top:0">
      <div class="filter-meta" style="flex:1;justify-content:space-between"><span>点击存档卡片即可多选</span><span id="savesHint"></span></div>
    </div>
    <div id="savesList"><div class="loading">正在读取存档…</div></div>
  </section>

  <section class="view hidden" id="view-settings">
    <div class="hero">
      <div>
        <div class="eyebrow">BACKUP &amp; ACCESS</div>
        <h1>备份设置</h1>
        <p>连接 OpenList 的 WebDAV 与 Telegram 机器人。设置保存在 PS5 的 <code>/data/ps5vault/</code> 中，密码与令牌不会显示在网页上。</p>
      </div>
      <div class="hero-actions">
        <button class="btn primary" id="saveTopBtn" type="button"><svg class="i" viewBox="0 0 24 24"><use href="#i-check"/></svg>保存设置</button>
      </div>
    </div>
    <div class="settings-grid">
      <div class="set-card wide">
        <div class="set-head">
          <span class="set-ic"><svg class="i" viewBox="0 0 24 24"><use href="#i-cloud"/></svg></span>
          <div><h2>WebDAV 网盘（OpenList / AList）</h2><p>填写 OpenList 的 WebDAV 完整地址（通常为 <code>http://主机:5244/dav</code>）。请确认所用 OpenList 账号已开启 WebDAV 读取和写入权限。</p></div>
        </div>
        <div class="fields">
          <div class="field full"><label for="wdUrl">WebDAV 地址</label><input class="inp" id="wdUrl" type="url" inputmode="url" placeholder="http://192.168.1.10:5244/dav" autocomplete="off" spellcheck="false"></div>
          <div class="field"><label for="wdDir">网盘根目录</label><input class="inp" id="wdDir" type="text" placeholder="PS5Vault" autocomplete="off" spellcheck="false"><div class="tip">截图/视频按游戏名存到 &lt;目录&gt;/&lt;游戏名&gt;/（JXR 自动转为 JPG），存档存到 &lt;目录&gt;/saves/…</div></div>
          <div class="field"><label for="wdUser">用户名</label><input class="inp" id="wdUser" type="text" autocomplete="username" spellcheck="false"></div>
          <div class="field"><label for="wdPass">密码 <span class="pw-state" id="wdPassState"></span></label><input class="inp" id="wdPass" type="password" placeholder="留空表示不修改" autocomplete="new-password"><label class="check"><input id="wdClear" type="checkbox"> 清除已保存的 WebDAV 密码</label></div>
          <div class="field full" style="grid-column:1/-1"><div class="set-actions" style="margin-top:0"><button class="btn" id="testWdBtn" type="button"><svg class="i" viewBox="0 0 24 24"><use href="#i-link"/></svg>保存并测试 WebDAV</button><span class="set-msg" id="wdTestMsg"></span></div></div>
        </div>
      </div>

      <div class="set-card wide">
        <div class="set-head">
          <span class="set-ic" style="color:var(--blue);background:rgba(108,168,255,.11)"><svg class="i" viewBox="0 0 24 24"><use href="#i-save"/></svg></span>
          <div><h2>存档压缩与保留</h2><p>存档按游戏打包为 ZIP（DEFLATE 压缩，不加密），文件名带内容哈希与上传时间。内容哈希放在文件名中，检测网盘是否已有相同数据时只需要读取目录列表，不需要下载旧存档。</p></div>
        </div>
        <div class="fields">
          <div class="field"><label for="saveKeep">每个存档最多保留份数</label><input class="inp" id="saveKeep" type="number" min="0" max="100" step="1" inputmode="numeric" placeholder="5"><div class="tip">默认 5；填 0 表示不限制，也永不自动删除旧存档。</div></div>
          <div class="field"><label>超出限制时</label><label class="check" style="margin-top:7px"><input id="savePrompt" type="checkbox"> 删除最早的存档前弹出确认提示</label><div class="tip">开启时：选择“确定”才会删除最早的旧存档；选择“取消”则保留全部旧存档，并正常上传新存档。关闭时：上传成功后自动清理最早的旧存档。</div></div>
        </div>
      </div>

      <div class="set-card">
        <div class="set-head">
          <span class="set-ic" style="color:var(--cyan);background:rgba(91,214,232,.11)"><svg class="i" viewBox="0 0 24 24"><use href="#i-send"/></svg></span>
          <div><h2>Telegram 机器人</h2><p>通过 Bot API 发送文件。手机不方便连接网盘时，可以把选中的截图或视频直接发到聊天。</p></div>
        </div>
        <div class="fields">
          <div class="field full"><label for="tgToken">Bot Token <span class="pw-state" id="tgTokenState"></span></label><input class="inp" id="tgToken" type="password" placeholder="从 @BotFather 获取，留空表示不修改" autocomplete="off" spellcheck="false"><label class="check"><input id="tgClear" type="checkbox"> 清除已保存的 Bot Token</label></div>
          <div class="field full"><label for="tgChat">Chat ID</label><input class="inp" id="tgChat" type="text" placeholder="例如 123456789 或 -1001234567890" autocomplete="off" spellcheck="false"><div class="tip">私聊可在机器人 API 的 getUpdates 中查看数字 chat.id；群组需要先把机器人拉入群。</div></div>
          <div class="field"><label for="tgApi">API 地址（高级）</label><input class="inp" id="tgApi" type="url" placeholder="https://api.telegram.org" autocomplete="off" spellcheck="false"></div>
          <div class="field"><label for="tgProxy">代理（可选）</label><input class="inp" id="tgProxy" type="text" placeholder="http://192.168.1.2:7890 或 socks5://…" autocomplete="off" spellcheck="false"></div>
        </div>
        <div class="set-actions"><button class="btn" id="testTgBtn" type="button"><svg class="i" viewBox="0 0 24 24"><use href="#i-link"/></svg>保存并测试 Telegram</button><span class="set-msg" id="tgTestMsg"></span></div>
      </div>

      <div class="set-card">
        <div class="set-head">
          <span class="set-ic" style="color:var(--green);background:rgba(62,214,161,.11)"><svg class="i" viewBox="0 0 24 24"><use href="#i-shield"/></svg></span>
          <div><h2>网页访问保护与 HTTPS</h2><p>不在家时，建议给管理器加一层登录保护；如果 OpenList 使用自签名 HTTPS，证书可能无法通过校验。</p></div>
        </div>
        <div class="fields">
          <div class="field"><label for="auUser">登录用户名</label><input class="inp" id="auUser" type="text" placeholder="admin" autocomplete="username" spellcheck="false"></div>
          <div class="field"><label for="auPass">登录密码 <span class="pw-state" id="auPassState"></span></label><input class="inp" id="auPass" type="password" placeholder="留空表示不启用或保持原密码" autocomplete="new-password"><label class="check"><input id="auClear" type="checkbox"> 清除登录密码（关闭访问保护）</label></div>
        </div>
        <label class="check" style="margin-top:12px"><input id="insecureTls" type="checkbox"> 忽略 TLS 证书校验（仅对受信任局域网中的自签名 HTTPS 使用）</label>
        <div class="alert" style="margin:14px 0 0"><svg class="i" viewBox="0 0 24 24"><use href="#i-warn"/></svg><div id="secNote">当前未启用网页密码。设置登录密码后，请刷新本页并用新账号登录；请避免把 8090 端口直接暴露到公网。</div></div>
      </div>

      <div class="set-card wide">
        <div class="set-head">
          <span class="set-ic" style="color:var(--gold);background:rgba(255,191,90,.11)"><svg class="i" viewBox="0 0 24 24"><use href="#i-info"/></svg></span>
          <div><h2>运行信息</h2><p>PS5 Vault 的服务在后台持续运行；即使关闭电视上的磁贴应用，手机仍可继续访问管理器，直到 PS5 关机或重启。</p></div>
        </div>
        <div class="grid-stats" style="margin:0">
          <div class="gs"><span class="ic"><svg class="i" viewBox="0 0 24 24"><use href="#i-gamepad"/></svg></span><div><b id="infoVersion">–</b><span>版本</span></div></div>
          <div class="gs"><span class="ic"><svg class="i" viewBox="0 0 24 24"><use href="#i-cloud"/></svg></span><div><b id="infoWebdav">–</b><span>WebDAV 状态</span></div></div>
          <div class="gs"><span class="ic" style="color:var(--cyan);background:rgba(91,214,232,.11)"><svg class="i" viewBox="0 0 24 24"><use href="#i-link"/></svg></span><div><b id="infoUrl" style="font-size:12.5px;max-width:230px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap">–</b><span>管理地址</span></div></div>
        </div>
        <div class="set-actions"><button class="btn primary" id="saveBottomBtn" type="button"><svg class="i" viewBox="0 0 24 24"><use href="#i-check"/></svg>保存全部设置</button><span class="set-msg" id="saveMsg"></span></div>
      </div>
    </div>
  </section>

  <div class="footer"><span id="footLeft">PS5 Vault · 本地服务</span><span>仅在你的局域网内运行 · 数据不会上传到第三方（除非你主动配置备份）</span></div>
</main>

<div class="dock hidden" id="mediaDock">
  <div class="wrap dock-inner">
    <div class="sel-info"><span>已选择 <b id="capSelCount">0</b> 项</span><button id="capSelCancel" type="button">取消选择</button></div>
    <div class="dock-actions">
      <button class="btn small" id="capSelAll" type="button">全选当前列表</button>
      <button class="btn primary small" id="capSelBackup" type="button"><svg class="i" viewBox="0 0 24 24"><use href="#i-cloud"/></svg>备份到网盘</button>
      <button class="btn tg small" id="capSelTg" type="button"><svg class="i" viewBox="0 0 24 24"><use href="#i-send"/></svg>发送到 Telegram</button>
      <button class="btn danger small" id="capSelDelete" type="button"><svg class="i" viewBox="0 0 24 24"><use href="#i-trash"/></svg>删除</button>
      <button class="btn ghost small" id="capSelDone" type="button">完成</button>
    </div>
  </div>
</div>

<div class="dock hidden" id="savesDock">
  <div class="wrap dock-inner">
    <div class="sel-info"><span>已选择 <b id="saveSelCount">0</b> 份存档</span><button id="saveSelCancel" type="button">取消选择</button></div>
    <div class="dock-actions">
      <button class="btn primary small" id="saveSelBackup" type="button"><svg class="i" viewBox="0 0 24 24"><use href="#i-cloud"/></svg>备份所选存档</button>
    </div>
  </div>
</div>

<div class="modal hidden" id="lightbox" role="dialog" aria-modal="true" aria-label="媒体预览">
  <div class="lb-box">
    <div class="lb-top">
      <div class="lb-info"><strong id="lbTitle">–</strong><span id="lbSub">–</span></div>
      <div class="lb-actions">
        <button class="btn small" id="lbBackup" type="button"><svg class="i" viewBox="0 0 24 24"><use href="#i-cloud"/></svg><span class="download-label">备份</span></button>
        <button class="btn small" id="lbDownload" type="button"><svg class="i" viewBox="0 0 24 24"><use href="#i-download"/></svg><span class="download-label">下载</span></button>
        <button class="icon-btn" id="lbClose" type="button" aria-label="关闭"><svg class="i" viewBox="0 0 24 24"><use href="#i-close"/></svg></button>
      </div>
    </div>
    <div class="lb-stage" id="lbStage">
      <button class="lb-nav lb-prev" id="lbPrev" type="button" aria-label="上一个"><svg class="i" viewBox="0 0 24 24"><use href="#i-prev"/></svg></button>
      <div id="lbMedia" style="width:100%;display:flex;align-items:center;justify-content:center;min-height:160px"></div>
      <button class="lb-nav lb-next" id="lbNext" type="button" aria-label="下一个"><svg class="i" viewBox="0 0 24 24"><use href="#i-next"/></svg></button>
    </div>
    <div class="lb-count" id="lbCount">–</div>
  </div>
</div>

<div id="toasts" aria-live="polite"></div>

<script>
(function(){
"use strict";
const $ = id => document.getElementById(id);
const qs = (s, r=document) => r.querySelector(s);
const qsa = (s, r=document) => Array.from(r.querySelectorAll(s));
const enc = id => String(id).split('/').map(encodeURIComponent).join('/');
const esc = s => String(s==null?'':s).replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const icon = (name, cls='') => `<svg class="i ${cls}" viewBox="0 0 24 24"><use href="#i-${name}"/></svg>`;
const S = {
  status:null, caps:{items:[],games:[]}, saves:[], tab:'media',
  game:'all', type:'all', q:'', mediaLimit:120, filtered:[],
  capSelect:false, selCaps:new Set(), selSaves:new Set(),
  light:{items:[], idx:0}, settingsLoaded:false, jobOpen:false,
  jobTimer:null, lastJobRaw:'', lastJobRunning:false, lastJobState:'idle', lastJobKind:'none',
  loadingCaps:false, loadingSaves:false, lastConfirmId:null
};
const JOB_NAMES = {'backup-captures':'WebDAV 备份 · 截图/视频','backup-saves':'WebDAV 备份 · 存档','telegram':'发送到 Telegram'};
const JOB_STATES = {running:'进行中', confirm:'等待确认', done:'已完成', partial:'部分完成', error:'失败', idle:'空闲'};

function toast(msg, ok=true, ms=4200){
  const box = $('toasts'); if(!box) return;
  const el = document.createElement('div'); el.className = 'toast ' + (ok?'ok':'bad');
  el.innerHTML = `<span class="ti">${icon(ok?'check':'warn')}</span><span></span>`;
  el.lastChild.textContent = msg;
  box.appendChild(el);
  while(box.children.length > 4) box.removeChild(box.firstChild);
  setTimeout(()=>{ if(el.parentNode) el.parentNode.removeChild(el); }, ms);
}
function setNet(ok, txt){ const n=$('netStat'); n.classList.toggle('offline', !ok); $('netText').textContent = txt; }
async function apiGet(path){
  let r;
  try { r = await fetch(path, {credentials:'same-origin', cache:'no-store'}); }
  catch(e){ throw new Error('无法连接到 PS5 服务'); }
  if(r.status === 401) throw new Error('需要登录：请刷新页面并输入访问账号');
  let j; try { j = await r.json(); } catch(e){ throw new Error('服务返回了无效响应（HTTP '+r.status+'）'); }
  if(!r.ok || j.ok === false) throw new Error(j.error || ('请求失败（HTTP '+r.status+'）'));
  return j;
}
async function apiPost(path, fields){
  const body = new URLSearchParams();
  if(fields) for(const [k,v] of fields) body.append(k, v);
  let r;
  try {
    r = await fetch(path, {method:'POST', credentials:'same-origin', cache:'no-store', headers:{'X-Vault-Action':'1','Content-Type':'application/x-www-form-urlencoded;charset=UTF-8'}, body:body.toString()});
  } catch(e){ throw new Error('无法连接到 PS5 服务'); }
  if(r.status === 401) throw new Error('需要登录：请刷新页面并输入访问账号');
  let j; try { j = await r.json(); } catch(e){ throw new Error('服务返回了无效响应（HTTP '+r.status+'）'); }
  if(!r.ok) throw new Error(j.error || ('请求失败（HTTP '+r.status+'）'));
  return j;
}
function fmtSize(n){
  n = Number(n)||0; if(n < 1024) return n + ' B';
  const u = ['KB','MB','GB','TB']; let i = -1; do { n/=1024; i++; } while(n >= 1024 && i < u.length-1);
  return (n >= 100 ? n.toFixed(0) : n >= 10 ? n.toFixed(1) : n.toFixed(2)) + ' ' + u[i];
}
function fmtDate(sec){
  const d = new Date(Number(sec)*1000); if(isNaN(d.getTime())) return '未知日期';
  return d.getFullYear()+'年'+(d.getMonth()+1)+'月'+d.getDate()+'日';
}
function fmtDateTime(sec){
  const d = new Date(Number(sec)*1000); if(isNaN(d.getTime())) return '未知时间';
  const p = x => String(x).padStart(2,'0');
  return d.getFullYear()+'-'+p(d.getMonth()+1)+'-'+p(d.getDate())+' '+p(d.getHours())+':'+p(d.getMinutes());
}
function fmtClock(sec){ const d=new Date(Number(sec)*1000); if(isNaN(d.getTime())) return ''; const p=x=>String(x).padStart(2,'0'); return p(d.getHours())+':'+p(d.getMinutes()); }
function baseName(id){ const p = String(id).split('/'); return p[p.length-1] || String(id); }
function gameNameFor(gameId){ const g = S.caps.games.find(x => x.id === gameId); return g ? g.name : (gameId || '未识别游戏'); }
function iconMarkup(g, cls=''){
  let fallback = '🎮';
  if(g && g.id === '__all__') return `<span class="gicon-wrap ${cls}"><span class="gicon-fallback">${icon('gamepad')}</span></span>`;
  if(g && g.id && /^_/.test(g.id)) fallback = '✨';
  else if(g && g.name) fallback = esc(Array.from(g.name)[0] || '🎮');
  else if(g && g.id) fallback = esc(g.id.slice(0,2));
  const img = (g && g.icon) ? `<img src="/icon/${encodeURIComponent(g.id)}" alt="" loading="lazy" onerror="this.remove()">` : '';
  return `<span class="gicon-wrap ${cls}">${img}<span class="gicon-fallback">${fallback}</span></span>`;
}
function gamePill(g){
  if(!g || !g.id) return '<span class="game-pill">未知</span>';
  if(g.id.charAt(0) === '_') return '<span class="game-pill">编辑</span>';
  return `<span class="game-pill">${esc(g.id)}</span>`;
}

/* ---------- status / job ---------- */
async function loadStatus(){
  const st = await apiGet('/api/status');
  S.status = st;
  setNet(true, '已连接');
  $('stPhotos').textContent = st.photos; $('stVideos').textContent = st.videos;
  $('stSaves').textContent = st.saves; $('stSent').textContent = st.sent;
  $('msPhotos').textContent = st.photos; $('msVideos').textContent = st.videos;
  $('msGames').textContent = S.caps.games.length || '0';
  let totalSize = 0; for(const it of S.caps.items) totalSize += Number(it.s)||0;
  $('msSize').textContent = fmtSize(totalSize);
  $('svCount').textContent = st.saves; 
  $('infoVersion').textContent = 'v' + st.version;
  $('infoWebdav').textContent = st.webdav.url ? '已配置' : '未设置';
  $('infoUrl').textContent = st.url_base || '未联网';
  $('footLeft').textContent = 'PS5 Vault v' + st.version + ' · 本地服务';
  if(!S.settingsLoaded){ fillSettings(); S.settingsLoaded = true; }
  else { updatePassHints(); }
  const job = st.job || {running:false, state:'idle', kind:'none'};
  updateJobUi(job);
  if(job.state === 'confirm' && job.kind === 'backup-saves' && job.confirm && job.confirm.id){
    if(S.lastConfirmId !== job.confirm.id){
      S.lastConfirmId = job.confirm.id;
      const yes = window.confirm(job.confirm.message || job.message || '游戏存档即将超出保留限制，是否删除最早的旧存档？');
      try {
        const r = await apiPost('/api/job/confirm', [['id', job.confirm.id], ['answer', yes ? '1' : '0']]);
        if(r.ok === false) throw new Error(r.error || '发送确认失败');
        toast(r.message || (yes ? '将删除旧存档并继续上传' : '将保留旧存档并继续上传'), true, 3800);
      } catch(e){
        S.lastConfirmId = null;
        toast(e.message || '发送确认失败，稍后重试', false, 6000);
      }
    }
  } else if(job.state !== 'confirm'){
    S.lastConfirmId = null;
  }
  const doneNow = S.lastJobRunning && !job.running && S.lastJobState !== 'idle' && job.state !== 'idle';
  const changedKind = job.kind !== S.lastJobKind;
  S.lastJobRunning = !!job.running; S.lastJobState = job.state || 'idle'; S.lastJobKind = job.kind || 'none';
  if(doneNow){
    if(job.state === 'done') toast('后台任务已完成', true);
    else if(job.state === 'partial') toast(job.message || '后台任务部分完成，请查看日志', false, 6000);
    else if(job.state === 'error') toast(job.message || '后台任务失败', false, 6000);
    await reloadLists();
  } else if(changedKind && !job.running && job.state === 'idle') { /* no-op */ }
  return st;
}
function updateJobUi(job){
  const card = $('jobCard');
  if(!job || job.state === 'idle' || job.kind === 'none'){ card.classList.add('hidden'); S.lastJobRaw=''; return; }
  const raw = JSON.stringify(job);
  if(raw === S.lastJobRaw) return;
  S.lastJobRaw = raw;
  card.classList.remove('hidden');
  const running = !!job.running;
  $('jobName').textContent = JOB_NAMES[job.kind] || '后台任务';
  $('jobState').textContent = JOB_STATES[job.state] || job.state || '';
  const ic = $('jobIc');
  ic.className = 'job-ic ' + (running ? 'run' : job.state === 'done' ? 'ok' : job.state === 'partial' ? 'warn' : job.state === 'error' ? 'err' : '');
  ic.innerHTML = icon(running ? 'loader' : job.state === 'done' ? 'check' : job.state === 'error' ? 'warn' : 'cloud');
  $('jobMsg').textContent = job.message || (running ? (job.current ? '正在处理：' + job.current : '任务进行中…') : '');
  $('jobMsg').title = job.message || '';
  const total = Number(job.total)||0, done = Number(job.done)||0;
  const prog = total > 0 ? Math.max(0, Math.min(100, done / total * 100)) : 0;
  $('jobProgress').style.width = prog + '%';
  $('jobProgressWrap').classList.toggle('indet', running && total <= 0);
  const parts = [];
  if(running && Number(job.speed) > 0) parts.push(`速度 <b>${fmtSize(job.speed)}/s</b>`);
  if(total > 0) parts.push(`进度 <b>${done}/${total}</b>`);
  if(Number(job.uploaded) > 0) parts.push(`上传 <b>${job.uploaded}</b>`);
  if(Number(job.skipped) > 0) parts.push(`已存在跳过 <b>${job.skipped}</b>`);
  if(Number(job.failed) > 0) parts.push(`失败 <b>${job.failed}</b>`);
  if(Number(job.bytes) > 0) parts.push(`已传 <b>${fmtSize(job.bytes)}</b>`);
  if(running && job.current) parts.push(`当前 <b style="font-weight:500;max-width:420px;display:inline-block;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;vertical-align:bottom">${esc(baseName(job.current))}</b>`);
  $('jobNumbers').innerHTML = parts.join('');
  const logs = Array.isArray(job.logs) ? job.logs : [];
  const box = $('jobLogs');
  box.innerHTML = logs.length ? logs.map(l => `<div>${esc(l)}</div>`).join('') : '<div>暂无日志</div>';
  box.scrollTop = box.scrollHeight;
  card.classList.toggle('open', S.jobOpen);
  $('jobLogBtn').textContent = S.jobOpen ? '收起日志' : '日志';
}
function schedulePoll(){
  clearTimeout(S.jobTimer);
  const running = !!(S.status && S.status.job && S.status.job.running);
  S.jobTimer = setTimeout(async () => {
    try { await loadStatus(); } catch(e){ setNet(false, '连接中断'); }
    schedulePoll();
  }, running ? 1200 : 4000);
}

/* ---------- captures ---------- */
async function loadCaptures(){
  S.loadingCaps = true;
  try {
    const data = await apiGet('/api/captures');
    S.caps = {items: data.items || [], games: data.games || []};
    const valid = new Set(S.caps.items.map(x => x.id));
    for(const id of Array.from(S.selCaps)) if(!valid.has(id)) S.selCaps.delete(id);
    if(S.game !== 'all' && !S.caps.games.some(g => g.id === S.game)) S.game = 'all';
    renderGames(); renderMedia(); updateCapDock();
    if(S.status){ $('msGames').textContent = S.caps.games.length; let totalSize=0; for(const it of S.caps.items) totalSize += Number(it.s)||0; $('msSize').textContent = fmtSize(totalSize); }
  } finally { S.loadingCaps = false; }
}
function filteredItems(){
  const q = S.q.trim().toLowerCase();
  const out = [];
  for(const it of S.caps.items){
    if(S.game !== 'all' && it.g !== S.game) continue;
    if(S.type !== 'all' && it.t !== S.type) continue;
    if(q){
      const hay = (it.id + ' ' + (it.g||'') + ' ' + S.caps.games.filter(g => g.id === it.g).map(g => g.name).join(' ')).toLowerCase();
      if(!hay.includes(q)) continue;
    }
    out.push(it);
  }
  out.sort((a,b) => (Number(b.m)||0) - (Number(a.m)||0));
  return out;
}
function renderGames(){
  const rail = $('gameRail');
  const games = S.caps.games.slice().sort((a,b)=> (b.n||0)-(a.n||0));
  let html = `<button class="game-card all ${S.game==='all'?'active':''}" data-game="all" type="button">${iconMarkup({id:'__all__'})}<span class="game-text"><span class="game-name">全部游戏</span><span class="game-sub">${S.caps.items.length} 项 · ${games.length} 个游戏</span></span></button>`;
  for(const g of games){
    const subs = `${Number(g.p)||0} 截图` + ((Number(g.v)||0) ? ` · ${g.v} 视频` : '');
    html += `<button class="game-card ${S.game===g.id?'active':''}" data-game="${esc(g.id)}" type="button" title="${esc(g.name || g.id)}">${iconMarkup(g)}<span class="game-text"><span class="game-name">${esc(g.name || (g.id || '未识别游戏'))}</span><span class="game-sub">${subs}</span></span></button>`;
  }
  if(!games.length && !S.caps.items.length) html = `<div class="empty" style="flex:1;min-width:250px"><div class="big">${icon('gamepad')}</div><h3>还没有游戏截图</h3><p>在 PS5 上截图或录制视频后，回到这里刷新，游戏磁贴会自动出现。</p></div>`;
  rail.innerHTML = html;
}
function mediaTile(it, pos){
  const video = it.t === 'v';
  const src = (it.th || !video) ? `/t/${enc(it.id)}` : '';
  const selected = S.selCaps.has(it.id);
  const game = S.caps.games.find(g => g.id === it.g);
  const gname = game ? game.name : (it.g || '未识别游戏');
  return `<article class="tile ${selected?'sel':''}" data-pos="${pos}" tabindex="0" role="button" aria-label="${esc(baseName(it.id))}">
    <button class="tile-check" type="button" aria-label="选择" tabindex="-1">${icon('check')}</button>
    <div class="thumb">
      <div class="ph">${icon(video?'video':'image')}</div>
      ${src ? `<img src="${src}" alt="" loading="lazy" decoding="async" onerror="this.style.display='none'">` : ''}
      ${video ? `<span class="badge">${icon('video')}视频</span><span class="play">${icon('play')}</span>` : `<span class="badge">${icon('image')}截图</span>`}
    </div>
    <div class="tile-meta">
      <div class="tile-name" title="${esc(it.id)}">${esc(baseName(it.id))}</div>
      <div class="tile-sub">${fmtClock(it.m)}${S.game==='all' ? ' · ' + esc(gname) : ''}</div>
    </div>
  </article>`;
}
function renderMedia(){
  const list = filteredItems();
  S.filtered = list;
  const gallery = $('gallery');
  const game = S.caps.games.find(g => g.id === S.game);
  const scope = S.game === 'all' ? '全部游戏' : (game ? game.name : (S.game || '未识别游戏'));
  $('filterMeta').textContent = scope + ' · ' + list.length + ' 项';
  qsa('#typeChips .chip').forEach(c => c.classList.toggle('active', c.dataset.type === S.type));
  $('selectCapsBtn').innerHTML = S.capSelect ? icon('check') + '完成' : icon('select') + '多选';
  $('selectCapsBtn').classList.toggle('primary', S.capSelect);
  document.body.classList.toggle('selecting-media', S.capSelect);
  if(S.loadingCaps && !S.caps.items.length){ gallery.innerHTML = skeletonHtml(); return; }
  if(!list.length){
    if(S.caps.items.length || S.q || S.type !== 'all' || S.game !== 'all'){
      gallery.innerHTML = `<div class="empty"><div class="big">${icon('image')}</div><h3>这个分类下没有内容</h3><p>换一个游戏、切换“全部”，或清空搜索关键词。</p></div>`;
    } else {
      gallery.innerHTML = `<div class="empty"><div class="big">${icon('image')}</div><h3>媒体库是空的</h3><p>在 PS5 上截图或录制视频后，刷新本页即可看到。截图保存在主机 <code>/user/av_contents</code> 中。</p></div>`;
    }
    return;
  }
  const limit = Math.min(S.mediaLimit, list.length);
  let html = '', curDate = null, groupHtml = '', count = 0;
  const flush = () => { if(groupHtml){ html += `<div class="date-head"><h3>${esc(curDate)}</h3><span class="count">${count} 项</span></div><div class="media-grid">${groupHtml}</div></section>`; groupHtml=''; count=0; } };
  for(let i=0; i<limit; i++){
    const it = list[i]; const d = fmtDate(it.m);
    if(d !== curDate){ flush(); curDate = d; html += `<section class="date-group">`; }
    groupHtml += mediaTile(it, i); count++;
  }
  flush();
  if(limit < list.length) html += `<div class="loadmore"><button class="btn" id="loadMoreBtn" type="button">加载更多（还有 ${list.length - limit} 项）</button></div>`;
  gallery.innerHTML = html;
  const more = $('loadMoreBtn');
  if(more) more.addEventListener('click', ()=>{ S.mediaLimit += 120; renderMedia(); });
}
function skeletonHtml(){
  let s = '<div class="skeleton-grid">'; for(let i=0;i<10;i++) s += '<div class="sk"></div>'; return s+'</div>';
}
function updateCapDock(){
  const n = S.selCaps.size;
  $('capSelCount').textContent = n;
  $('mediaDock').classList.toggle('hidden', !(S.tab === 'media' && S.capSelect));
  $('capSelBackup').disabled = n === 0; $('capSelTg').disabled = n === 0; $('capSelDelete').disabled = n === 0;
  $('capSelBackup').classList.toggle('busy', false);
}
function syncTileSelection(){
  qsa('#gallery .tile').forEach(el => {
    const it = S.filtered[Number(el.dataset.pos)];
    if(it) el.classList.toggle('sel', S.selCaps.has(it.id));
  });
  updateCapDock();
}
function toggleCap(id){ if(S.selCaps.has(id)) S.selCaps.delete(id); else S.selCaps.add(id); syncTileSelection(); }
function openLightbox(pos){
  S.light.items = S.filtered.slice(); S.light.idx = pos;
  renderLightbox(); $('lightbox').classList.remove('hidden'); document.body.style.overflow = 'hidden';
}
function closeLightbox(){
  $('lightbox').classList.add('hidden'); $('lbMedia').innerHTML = ''; S.light.items = []; document.body.style.overflow = '';
}
function renderLightbox(){
  const L = S.light; if(!L.items.length) return;
  if(L.idx < 0) L.idx = L.items.length - 1; if(L.idx >= L.items.length) L.idx = 0;
  const it = L.items[L.idx]; const video = it.t === 'v';
  const media = $('lbMedia');
  if(video){
    media.innerHTML = `<video controls playsinline preload="metadata"></video>`;
    const v = media.firstElementChild;
    v.src = '/f/' + enc(it.id);
  } else {
    media.innerHTML = '';
    const img = document.createElement('img');
    img.alt = baseName(it.id);
    img.onerror = function(){
      const note = document.createElement('div');
      note.style.cssText = 'padding:48px 20px;color:#91a1ba;font-size:13px';
      note.textContent = '图片无法加载';
      media.replaceChildren(note);
    };
    // /v/ serves JPEG/PNG/WebP originals and decodes PS5's JPEG XR (HDR) screenshots to JPEG.
    img.src = '/v/' + enc(it.id);
    media.appendChild(img);
  }
  $('lbTitle').textContent = baseName(it.id);
  $('lbSub').textContent = gameNameFor(it.g) + ' · ' + fmtDateTime(it.m) + ' · ' + fmtSize(it.s);
  $('lbCount').textContent = (L.idx+1) + ' / ' + L.items.length;
  $('lbPrev').classList.toggle('hidden', L.items.length < 2); $('lbNext').classList.toggle('hidden', L.items.length < 2);
  $('lbBackup').style.display = S.tab === 'media' ? '' : 'none';
}
function jobRunning(){ return !!(S.status && S.status.job && S.status.job.running); }
function guardJob(){ if(jobRunning()){ toast('已有后台任务正在运行，请等待它完成', false); return true; } return false; }

/* ---------- saves ---------- */
async function loadSaves(){
  S.loadingSaves = true;
  try {
    const data = await apiGet('/api/saves');
    S.saves = data.items || [];
    const valid = new Set(S.saves.map(x => x.id));
    for(const id of Array.from(S.selSaves)) if(!valid.has(id)) S.selSaves.delete(id);
    renderSaves(); updateSaveDock();
    if(S.status){ $('svCount').textContent = S.saves.length; }
  } finally { S.loadingSaves = false; }
}
function saveCard(s, pos){
  const kindLabel = s.kind === 'savedata_prospero' ? 'PS5 存档' : '兼容存档';
  const kindCls = s.kind === 'savedata_prospero' ? 'ps5' : '';
  const g = {id:s.tid, name:s.name, icon:s.icon};
  const selected = S.selSaves.has(s.id);
  return `<div class="save-card ${selected?'sel':''}" data-pos="${pos}" tabindex="0" role="button" aria-pressed="${selected}" aria-label="选择存档 ${esc(s.name || s.tid)}">
    <button class="save-check" type="button" tabindex="-1" aria-label="选择">${icon('check')}</button>
    ${iconMarkup(g)}
    <div class="save-main">
      <div class="save-title"><strong title="${esc(s.name)}">${esc(s.name || s.tid)}</strong><span class="kind ${kindCls}">${kindLabel}</span></div>
      <div class="save-meta"><span>${esc(s.tid)}</span><span>${Number(s.n)||0} 个文件</span><span>用户 ${esc(s.uid || '–')}</span></div>
    </div>
    <div class="save-right"><b>${fmtSize(s.s)}</b><span>${fmtDateTime(s.m)}</span></div>
  </div>`;
}
function renderSaves(){
  const box = $('savesList');
  const list = S.saves;
  $('svCount').textContent = list.length;
  $('svGames').textContent = new Set(list.map(s => s.tid)).size;
  let total = 0; for(const s of list) total += Number(s.s)||0; $('svSize').textContent = fmtSize(total);
  $('savesHint').textContent = S.selSaves.size ? `已选 ${S.selSaves.size} 份` : '';
  $('selectAllSavesBtn').innerHTML = icon('select') + (list.length && S.selSaves.size === list.length ? '取消全选' : '全选');
  if(S.loadingSaves && !list.length){ box.innerHTML = '<div class="loading">正在读取存档…</div>'; return; }
  if(!list.length){
    box.innerHTML = `<div class="empty"><div class="big">${icon('save')}</div><h3>没有找到游戏存档</h3><p>PS5 存档通常位于 <code>/user/home/&lt;用户ID&gt;/savedata_prospero/</code>。开始游戏并保存一次后，刷新本页。</p></div>`;
    return;
  }
  box.innerHTML = `<div class="saves-list">${list.map((s,i)=>saveCard(s,i)).join('')}</div>`;
}
function updateSaveDock(){
  const n = S.selSaves.size;
  $('saveSelCount').textContent = n;
  $('savesDock').classList.toggle('hidden', !(S.tab === 'saves' && n > 0));
  $('saveSelBackup').disabled = n === 0;
  $('savesHint').textContent = n ? `已选 ${n} 份` : '';
  $('selectAllSavesBtn').innerHTML = icon('select') + (S.saves.length && n === S.saves.length ? '取消全选' : '全选');
}

/* ---------- actions ---------- */
async function reloadLists(){
  try { await Promise.all([loadCaptures(), loadSaves()]); }
  catch(e){ toast(e.message, false); }
}
async function startJob(path, ids, okMsg){
  if(guardJob()) return false;
  if(!ids.length){ toast('请先选择项目', false); return false; }
  try {
    const fields = ids.map(id => ['ids', id]);
    const res = await apiPost(path, fields);
    if(res.ok === false) throw new Error(res.error || '无法启动任务');
    toast(res.message || okMsg || '已开始', true);
    S.lastJobRunning = true; S.lastJobState = 'running'; S.lastJobRaw = '';
    S.lastJobKind = path === '/api/telegram' ? 'telegram' : path === '/api/backup/captures' ? 'backup-captures' : 'backup-saves';
    try { await loadStatus(); } catch(e){}
    schedulePoll();
    return true;
  } catch(e){ toast(e.message, false, 6000); return false; }
}
function selectedCapIds(){ return Array.from(S.selCaps); }
async function onBackupAllCaps(){
  const ids = S.caps.items.map(x => x.id);
  if(!ids.length){ toast('媒体库里还没有截图或视频', false); return; }
  if(guardJob()) return;
  await startJob('/api/backup/captures', ids, '已开始后台备份');
}
async function onBackupSelectedCaps(){ await startJob('/api/backup/captures', selectedCapIds(), '已开始后台备份'); }
async function onTelegramSelected(){ await startJob('/api/telegram', selectedCapIds(), '已开始发送到 Telegram'); }
async function onDeleteSelectedCaps(){
  const ids = selectedCapIds();
  if(!ids.length){ toast('请先选择要删除的文件', false); return; }
  if(guardJob()) return;
  if(!window.confirm(`确定从 PS5 主机上删除选中的 ${ids.length} 个文件吗？\n\n删除后无法恢复；已经备份到网盘或 Telegram 的副本不受影响。`)) return;
  try {
    const res = await apiPost('/api/delete', ids.map(id => ['ids', id]));
    const ok = res.ok !== false;
    let msg = res.message || (ok ? '删除完成' : '部分文件删除失败');
    if(Array.isArray(res.errors) && res.errors.length) msg += '：' + res.errors.slice(0,2).join('；');
    toast(msg, ok, ok ? 4000 : 7000);
    S.selCaps.clear(); 
    await loadCaptures();
    try { await loadStatus(); } catch(e){}
  } catch(e){ toast(e.message, false, 6000); }
}
async function onBackupAllSaves(){
  const ids = S.saves.map(x => x.id);
  if(!ids.length){ toast('没有可备份的存档', false); return; }
  await startJob('/api/backup/saves', ids, '已开始备份存档');
}
async function onBackupSelectedSaves(){ await startJob('/api/backup/saves', Array.from(S.selSaves), '已开始备份存档'); }

/* ---------- settings ---------- */
function setVal(id, v){ const el=$(id); if(el && document.activeElement !== el){ el.value = v == null ? '' : v; } }
function updatePassHints(){
  const st = S.status; if(!st) return;
  const txt = (set, has) => set ? (has ? '已保存（留空不修改）' : '未设置') : (has ? '已保存（留空不修改）' : '');
  $('wdPassState').textContent = txt(true, st.webdav.pass_set);
  $('tgTokenState').textContent = txt(true, st.telegram.token_set);
  $('auPassState').textContent = txt(true, st.auth.pass_set);
  $('secNote').textContent = st.auth.pass_set ? `网页登录保护已启用，当前账号：${st.auth.user}。修改账号或密码后需要刷新页面重新登录。` : '当前未启用网页密码。设置登录密码后，请刷新本页并用新账号登录；请避免把 8090 端口直接暴露到公网。';
}
function fillSettings(){
  const st = S.status; if(!st) return;
  setVal('wdUrl', st.webdav.url); setVal('wdDir', st.webdav.dir || 'PS5Vault'); setVal('wdUser', st.webdav.user);
  setVal('wdPass', ''); $('wdClear').checked = false;
  setVal('tgToken', ''); $('tgClear').checked = false; setVal('tgChat', st.telegram.chat);
  setVal('tgApi', st.telegram.api || 'https://api.telegram.org'); setVal('tgProxy', st.telegram.proxy);
  setVal('auUser', st.auth.user || 'admin'); setVal('auPass', ''); $('auClear').checked = false;
  $('insecureTls').checked = !!st.insecure_tls;
  const ss = st.save_settings || {};
  setVal('saveKeep', ss.keep == null ? '5' : ss.keep);
  $('savePrompt').checked = ss.prompt !== false;
  updatePassHints();
}
function collectSettings(){
  const f = [];
  f.push(['webdav_url', $('wdUrl').value.trim()]);
  f.push(['webdav_dir', $('wdDir').value.trim()]);
  f.push(['webdav_user', $('wdUser').value.trim()]);
  if($('wdPass').value) f.push(['webdav_pass', $('wdPass').value]);
  if($('wdClear').checked) f.push(['clear_webdav_pass', '1']);
  if($('tgToken').value.trim()) f.push(['tg_token', $('tgToken').value.trim()]);
  if($('tgClear').checked) f.push(['clear_tg_token', '1']);
  f.push(['tg_chat', $('tgChat').value.trim()]);
  f.push(['tg_api', $('tgApi').value.trim()]);
  f.push(['tg_proxy', $('tgProxy').value.trim()]);
  f.push(['auth_user', $('auUser').value.trim()]);
  if($('auPass').value) f.push(['auth_pass', $('auPass').value]);
  if($('auClear').checked) f.push(['clear_auth_pass', '1']);
  if($('insecureTls').checked) f.push(['insecure_tls', '1']);
  f.push(['save_keep', $('saveKeep').value.trim() === '' ? '5' : $('saveKeep').value.trim()]);
  f.push(['save_prompt', $('savePrompt').checked ? '1' : '0']);
  return f;
}
async function saveSettings(show=true){
  try {
    const r = await apiPost('/api/settings', collectSettings());
    if(r.ok === false) throw new Error(r.error || '保存失败');
    $('wdPass').value=''; $('tgToken').value=''; $('auPass').value='';
    $('wdClear').checked=false; $('tgClear').checked=false; $('auClear').checked=false;
    await loadStatus();
    if(show) toast(r.message || '设置已保存', true);
    return true;
  } catch(e){ if(show) toast(e.message || '保存失败', false, 6000); throw e; }
}
async function testWebDav(){
  const b=$('testWdBtn'), msg=$('wdTestMsg'); b.disabled = true; msg.className='set-msg'; msg.textContent='正在保存并连接…';
  try {
    await saveSettings(false);
    const r = await apiPost('/api/test/webdav', []);
    msg.textContent = r.message || (r.ok ? 'WebDAV 连接正常' : '连接失败'); msg.className = 'set-msg ' + (r.ok ? 'ok' : 'bad');
    toast(msg.textContent, !!r.ok, 5500);
  } catch(e){ msg.textContent = e.message || '测试失败'; msg.className='set-msg bad'; toast(msg.textContent, false, 6000); }
  finally { b.disabled = false; }
}
async function testTelegram(){
  const b=$('testTgBtn'), msg=$('tgTestMsg'); b.disabled = true; msg.className='set-msg'; msg.textContent='正在保存并连接…';
  try {
    await saveSettings(false);
    const r = await apiPost('/api/test/telegram', []);
    msg.textContent = r.message || (r.ok ? 'Telegram 连接正常' : '连接失败'); msg.className = 'set-msg ' + (r.ok ? 'ok' : 'bad');
    toast(msg.textContent, !!r.ok, 5500);
  } catch(e){ msg.textContent = e.message || '测试失败'; msg.className='set-msg bad'; toast(msg.textContent, false, 6000); }
  finally { b.disabled = false; }
}
async function saveFromButton(btn, msgEl){
  btn.disabled = true; if(msgEl){ msgEl.className='set-msg'; msgEl.textContent='正在保存…'; }
  try {
    await saveSettings(true);
    if(msgEl){ msgEl.textContent = '设置已保存'; msgEl.className='set-msg ok'; }
  } catch(e){ if(msgEl){ msgEl.textContent = e.message || '保存失败'; msgEl.className='set-msg bad'; } }
  finally { btn.disabled = false; }
}

/* ---------- navigation & events ---------- */
function setTab(tab){
  if(!['media','saves','settings'].includes(tab)) return;
  S.tab = tab;
  qsa('.tab').forEach(b => { const on = b.dataset.tab === tab; b.classList.toggle('active', on); b.setAttribute('aria-selected', on ? 'true' : 'false'); });
  ['media','saves','settings'].forEach(k => $('view-'+k).classList.toggle('hidden', k !== tab));
  $('mediaDock').classList.toggle('hidden', !(tab === 'media' && S.capSelect));
  $('savesDock').classList.toggle('hidden', !(tab === 'saves' && S.selSaves.size > 0));
  if(tab === 'settings' && S.status){ updatePassHints(); }
  window.scrollTo({top:0, behavior:'smooth'});
}
function bind(){
  qsa('.tab').forEach(b => b.addEventListener('click', ()=> setTab(b.dataset.tab)));
  $('refreshBtn').addEventListener('click', async ()=>{
    const b=$('refreshBtn'); b.classList.add('spin'); b.disabled = true;
    try { await loadStatus(); await reloadLists(); setNet(true,'已连接'); }
    catch(e){ setNet(false,'连接中断'); toast(e.message, false); }
    finally { b.classList.remove('spin'); b.disabled = false; }
  });
  $('gameRail').addEventListener('click', e => {
    const c = e.target.closest('.game-card'); if(!c) return;
    S.game = c.dataset.game || 'all'; S.mediaLimit = 120; renderGames(); renderMedia();
  });
  $('typeChips').addEventListener('click', e => {
    const c = e.target.closest('.chip'); if(!c) return;
    S.type = c.dataset.type; S.mediaLimit = 120; renderMedia();
  });
  let searchTimer = null;
  $('mediaSearch').addEventListener('input', e => {
    clearTimeout(searchTimer);
    searchTimer = setTimeout(()=>{ S.q = e.target.value; S.mediaLimit = 120; renderMedia(); }, 160);
  });
  $('gallery').addEventListener('click', e => {
    const tile = e.target.closest('.tile'); if(!tile) return;
    const pos = Number(tile.dataset.pos); const it = S.filtered[pos]; if(!it) return;
    if(e.target.closest('.tile-check') || S.capSelect){ toggleCap(it.id); return; }
    openLightbox(pos);
  });
  $('gallery').addEventListener('keydown', e => {
    if(e.key !== 'Enter' && e.key !== ' ') return;
    const tile = e.target.closest('.tile'); if(!tile) return; e.preventDefault();
    const pos = Number(tile.dataset.pos); const it = S.filtered[pos]; if(!it) return;
    if(S.capSelect) toggleCap(it.id); else openLightbox(pos);
  });
  $('selectCapsBtn').addEventListener('click', ()=>{
    S.capSelect = !S.capSelect;
    if(!S.capSelect) S.selCaps.clear();
    document.body.classList.toggle('selecting-media', S.capSelect);
    renderMedia(); updateCapDock();
    $('selectCapsBtn').innerHTML = S.capSelect ? icon('check') + '完成' : icon('select') + '多选';
    $('selectCapsBtn').classList.toggle('primary', S.capSelect);
  });
  $('capSelAll').addEventListener('click', ()=>{
    for(const it of S.filtered) S.selCaps.add(it.id);
    S.capSelect = true; document.body.classList.add('selecting-media'); syncTileSelection();
    $('selectCapsBtn').innerHTML = icon('check') + '完成'; $('selectCapsBtn').classList.add('primary');
  });
  $('capSelCancel').addEventListener('click', ()=>{ S.selCaps.clear(); syncTileSelection(); });
  $('capSelDone').addEventListener('click', ()=>{ S.capSelect = false; S.selCaps.clear(); document.body.classList.remove('selecting-media'); renderMedia(); updateCapDock(); });
  $('capSelBackup').addEventListener('click', onBackupSelectedCaps);
  $('capSelTg').addEventListener('click', onTelegramSelected);
  $('capSelDelete').addEventListener('click', onDeleteSelectedCaps);
  $('backupAllCaps').addEventListener('click', onBackupAllCaps);

  $('savesList').addEventListener('click', e => {
    const card = e.target.closest('.save-card'); if(!card) return;
    const s = S.saves[Number(card.dataset.pos)]; if(!s) return;
    if(S.selSaves.has(s.id)) S.selSaves.delete(s.id); else S.selSaves.add(s.id);
    card.classList.toggle('sel', S.selSaves.has(s.id));
    card.setAttribute('aria-pressed', S.selSaves.has(s.id) ? 'true' : 'false');
    updateSaveDock();
  });
  $('savesList').addEventListener('keydown', e => {
    if(e.key !== 'Enter' && e.key !== ' ') return; const card = e.target.closest('.save-card'); if(!card) return; e.preventDefault(); card.click();
  });
  $('selectAllSavesBtn').addEventListener('click', ()=>{
    if(S.saves.length && S.selSaves.size === S.saves.length) S.selSaves.clear(); else for(const s of S.saves) S.selSaves.add(s.id);
    renderSaves(); updateSaveDock();
  });
  $('saveSelCancel').addEventListener('click', ()=>{ S.selSaves.clear(); renderSaves(); updateSaveDock(); });
  $('saveSelBackup').addEventListener('click', onBackupSelectedSaves);
  $('backupAllSaves').addEventListener('click', onBackupAllSaves);

  $('saveTopBtn').addEventListener('click', e => saveFromButton(e.currentTarget, $('saveMsg')));
  $('saveBottomBtn').addEventListener('click', e => saveFromButton(e.currentTarget, $('saveMsg')));
  $('testWdBtn').addEventListener('click', testWebDav);
  $('testTgBtn').addEventListener('click', testTelegram);

  $('jobLogBtn').addEventListener('click', ()=>{ S.jobOpen = !S.jobOpen; $('jobCard').classList.toggle('open', S.jobOpen); $('jobLogBtn').textContent = S.jobOpen ? '收起日志' : '日志'; });
  $('lbClose').addEventListener('click', closeLightbox);
  $('lbPrev').addEventListener('click', ()=>{ S.light.idx--; renderLightbox(); });
  $('lbNext').addEventListener('click', ()=>{ S.light.idx++; renderLightbox(); });
  $('lbStage').addEventListener('click', e => { if(e.target === $('lbStage')) closeLightbox(); });
  $('lightbox').addEventListener('click', e => { if(e.target === $('lightbox')) closeLightbox(); });
  $('lbDownload').addEventListener('click', ()=>{
    const it = S.light.items[S.light.idx]; if(!it) return;
    const a = document.createElement('a'); a.href = '/f/' + enc(it.id); a.download = baseName(it.id); document.body.appendChild(a); a.click(); a.remove();
  });
  $('lbBackup').addEventListener('click', async ()=>{
    const it = S.light.items[S.light.idx]; if(!it) return;
    await startJob('/api/backup/captures', [it.id], '已开始备份');
  });
  document.addEventListener('keydown', e => {
    if($('lightbox').classList.contains('hidden')) return;
    if(e.key === 'Escape') closeLightbox();
    else if(e.key === 'ArrowLeft'){ S.light.idx--; renderLightbox(); }
    else if(e.key === 'ArrowRight'){ S.light.idx++; renderLightbox(); }
  });
  document.addEventListener('visibilitychange', ()=>{ if(!document.hidden && S.tab !== 'settings') { /* keep polling */ } });
}

async function init(){
  bind();
  let ok = false;
  try {
    await loadStatus();
    ok = true;
    S.lastJobRunning = !!(S.status.job && S.status.job.running);
    S.lastJobState = (S.status.job && S.status.job.state) || 'idle';
    S.lastJobKind = (S.status.job && S.status.job.kind) || 'none';
  } catch(e){
    setNet(false, '连接失败');
    toast(e.message || '无法连接到 PS5 服务', false, 6500);
  }
  try { await loadCaptures(); } catch(e){ $('gallery').innerHTML = `<div class="empty"><div class="big">${icon('warn')}</div><h3>媒体库读取失败</h3><p>${esc(e.message)}</p></div>`; }
  try { await loadSaves(); } catch(e){ $('savesList').innerHTML = `<div class="empty"><div class="big">${icon('warn')}</div><h3>存档读取失败</h3><p>${esc(e.message)}</p></div>`; }
  if(ok) { try { await loadStatus(); } catch(e){} }
  updateCapDock(); updateSaveDock();
  schedulePoll();
}
init();
})();
</script>
</body>
</html>
)HTML"
