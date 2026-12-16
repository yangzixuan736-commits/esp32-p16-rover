#pragma once

static const char PAGE[] PROGMEM = R"PAGE(<!doctype html>
<html lang="zh-CN"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>小车 · 双电机遥控车</title>
<style>
*{box-sizing:border-box}
body{margin:0;color:#ecf3f3;background:#0f171d;font:16px/1.5 -apple-system,BlinkMacSystemFont,"PingFang SC","Microsoft YaHei",sans-serif}
main{max-width:600px;margin:0 auto;padding:18px 14px 32px}
header,.row,.spread{display:flex;align-items:center;justify-content:space-between}
header{padding:5px 3px 15px}section{background:#19252e;border:1px solid #2d3b42;border-radius:20px;margin:0 0 13px;padding:16px}
h1,h2,p{margin:0}h1{font-size:24px;font-weight:650}h2{font-size:16px;font-weight:600}
p,small,footer,#link{font-size:14px;color:#abbdc7}p{margin-top:8px}
#link{padding:5px 10px;background:#24343d;border-radius:22px}
#link.good,.accent{color:#b6f481}#link.bad,#notice.bad{color:#ffab9b}
#notice{font-size:14px;color:#b6f481;min-height:22px;padding:0 4px 10px}
.row{margin:10px -4px 0}.row>*{flex:1;min-width:0;margin:0 4px}
button,input,select{font:inherit}button,select{background:#2a3d47;color:#f1f7f8;border:1px solid #3b505a;border-radius:13px;min-height:48px;padding:10px 8px}
button{cursor:pointer;touch-action:manipulation}button:active{transform:scale(.97)}
button.on,button.primary{color:#0d1c22;background:#b6f481;border-color:#b6f481;font-weight:bold}
button.danger{border-color:#c16458;background:#512e30;color:#ffc4b9}button:disabled{opacity:.42;cursor:default}
input[type=range]{width:100%;height:38px;margin:8px 0 0;accent-color:#b6f481;cursor:pointer}
output,.value{font-variant-numeric:tabular-nums;color:#b6f481;font-weight:600}
.big{font-size:40px;line-height:1.2;letter-spacing:-1px;font-weight:600;font-variant-numeric:tabular-nums}
footer{padding:2px 4px}div,button{-webkit-tap-highlight-color:transparent}
@media(max-width:350px){main{padding:12px 8px}section{padding:12px}button{font-size:14px}h1{font-size:22px}.big{font-size:32px}}
#pad{touch-action:none;-webkit-user-select:none;user-select:none;-webkit-touch-callout:none}
#pad .row{justify-content:center}
#pad button{height:69px;min-height:48px;max-width:31%;font-size:18px;touch-action:none}
#pad .danger{font-weight:bold;background:#9d3229;color:white}
#pad .row:first-child{margin-top:0}
#stopAll{width:100%;min-height:56px}
@media(max-height:530px) and (min-width:580px){main{max-width:780px}#pad{width:54%;float:right;margin-left:12px}#tune,#stopAll{width:43%}#pad button{height:52px}section{padding:10px}header{padding:0}#notice{min-height:0}footer{clear:both}}
</style></head>
<body><main>
<header><div><small>16 / 小车</small><h1>双电机遥控车</h1></div><span id="link">正在连接</span></header>
<div id="notice" role="status" aria-live="polite"></div>
<section id="pad">
  <div class="row"><button id="d1" disabled>↑ 前进</button></div>
  <div class="row"><button id="d3" disabled>← 左转</button><button class="danger" id="halt">停</button><button id="d4" disabled>右转 →</button></div>
  <div class="row"><button id="d2" disabled>↓ 后退</button></div>
</section>
<section id="tune">
  <div class="spread"><h2 id="motion">读取状态</h2><output id="pct">40%</output></div>
  <input type="range" min="30" max="75" step="5" id="speed" value="40" aria-label="下次启动的速度">
  <p>按住行驶，松手停止。每次最多 8 秒。调速在下次按住时生效。</p>
</section>
<button class="danger" id="stopAll">立即停车</button>
<footer>失联约 450 毫秒后切断驱动，车轮仍可能滑行。先架空试车，保持电源开关触手可及。</footer>
</main>
<script>
'use strict';
var $=function(id){return document.getElementById(id)};
function txt(id,value){$(id).textContent=value}
function message(value,bad){
  txt('notice',value||'');
  $('notice').className=bad?'bad':'';
}
function request(data,done,timeout){
  var x=new XMLHttpRequest(), ended=false;
  function end(err,r){
    if(ended)return;
    ended=true;
    txt('link',err?'连接中断':'已连接');
    $('link').className=err?'bad':'good';
    if(err)message('请检查 Wi-Fi，连回 ESP32-Rover-16 后刷新。',true);
    else if(r.error)message(r.error,true);
    else message('');
    done(err||r.error,r);
  }
  x.open(data?'POST':'GET',data?'/control':'/state',true);
  x.timeout=timeout||2100;
  if(data){
    x.setRequestHeader('Content-Type','application/x-www-form-urlencoded');
    x.setRequestHeader('X-Panel','local');
  }
  x.onload=function(){
    var r;
    try{r=JSON.parse(x.responseText)}catch(e){end(true,{});return}
    end(x.status!==200&&!r.error,r);
  };
  x.onerror=x.ontimeout=x.onabort=function(){end(true,{})};
  x.send(data||null);
}
function active(id,on){$(id).className=on?'on':''}
var names=['停止','前进','后退','左转','右转'],dir=0,serial=0,reading=false,ready=false;
function show(s){
  ready=!!s.ok;
  txt('motion',!s.ok?'驱动未就绪':s.lock?'停车键按下':names[s.dir]);
  for(var i=1;i<=4;i++){
    $('d'+i).disabled=!s.ok||s.lock;
    active('d'+i,s.dir===i);
  }
}
function refresh(){
  if(dir||reading||document.hidden)return;
  var n=serial;
  reading=true;
  request(null,function(e,s){
    reading=false;
    if(n===serial&&!e)show(s);
  },900);
}
function stop(always){
  if(!dir&&!always)return;
  dir=0;
  var n=++serial;
  $('speed').disabled=false;
  txt('motion','请求停车');
  request('op=stop',function(e,s){
    if(n===serial&&!e)show(s);
  },700);
}
function drive(d){
  if(!ready||dir||document.hidden)return;
  dir=d;
  var n=++serial,speed=$('speed').value,started=Date.now();
  $('speed').disabled=true;
  txt('motion','准备启动');
  function beat(key){
    if(n!==serial)return;
    if(document.hidden||Date.now()-started>=7800){stop();return}
    request('op=go&key='+key+'&dir='+d+'&speed='+speed,function(e,s){
      if(n!==serial)return;
      if(e||s.dir!==d){stop();return}
      show(s);
      setTimeout(function(){beat(key)},110);
    },320);
  }
  // 请求许可不产生运动。松手后即便拿到迟到的回复也不会发送行驶指令。
  request('op=arm',function(e,s){
    if(n!==serial)return;
    if(e||!s.key){stop();return}
    beat(s.key);
  },320);
}
function bind(d){
  var b=$('d'+d);
  b.oncontextmenu=function(e){e.preventDefault()};
  if(window.PointerEvent){
    b.onpointerdown=function(e){
      e.preventDefault();
      if(e.isPrimary===false||e.button!==0)return;
      if(b.setPointerCapture)b.setPointerCapture(e.pointerId);
      drive(d);
    };
    b.onlostpointercapture=function(){if(dir===d)stop()};
  }else{
    b.addEventListener('touchstart',function(e){e.preventDefault();if(e.touches.length===1)drive(d)},false);
    b.onmousedown=function(e){if(e.button===0)drive(d)};
  }
}
[1,2,3,4].forEach(bind);
['pointerup','pointercancel','mouseup','touchend','touchcancel','pagehide','blur'].forEach(function(ev){
  window.addEventListener(ev,function(){stop()},false);
});
document.addEventListener('visibilitychange',function(){if(document.hidden)stop();else refresh()});
$('halt').onclick=$('stopAll').onclick=function(){stop(true)};
$('speed').oninput=$('speed').onchange=function(){txt('pct',this.value+'%')};
refresh();setInterval(refresh,1000);
</script></body></html>)PAGE";
