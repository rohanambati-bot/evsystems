"use strict";
const $ = id => document.getElementById(id);
const paths = {
  keyboard:"M2 5h20v14H2z M6 9h.1 M10 9h.1 M14 9h.1 M18 9h.1 M6 12h.1 M10 12h.1 M14 12h.1 M18 12h.1 M8 15h8",
  layers:"m12 3 10 5-10 5L2 8z M2 12l10 5 10-5 M2 16l10 5 10-5",
  down:"m6 9 6 6 6-6",restart:"M3 4v6h6 M3 10a9 9 0 1 1 1 7",
  play:"M7 4l13 8-13 8z",pause:"M6 5h4v14H6z M14 5h4v14h-4z",
  step:"M5 5l10 7-10 7z M19 5v14",next:"M3 6l8 6-8 6z M12 6l8 6-8 6z M22 6v12",
  route:"M5 17a2.5 2.5 0 1 0 .01 0 M19 2a2.5 2.5 0 1 0 .01 0 M7.5 19.5H16a4 4 0 0 0 0-8H8a3.5 3.5 0 0 1 0-7h8.5",
  pulse:"M2 12h5l3-9 4 18 3-9h5",shield:"M12 2 3.5 6v5c0 5 4.5 9 8.5 11 4-2 8.5-6 8.5-11V6z M8 12l3 3 5-6",
  history:"M3 4v6h6 M3 10a9 9 0 1 1 1 7 M12 7v5l4 2",
  fan:"M12 10C5 9 7 1 13 2c4 1 0 5 0 8 M14 12c1-7 9-5 8 1-1 4-5 0-8 0 M12 14c7 1 5 9-1 8-4-1 0-5 0-8 M10 12c-1 7-9 5-8-1 1-4 5 0 8 0 M12 10a2 2 0 1 0 .01 0",
  music:"M9 17V5l12-2v12 M9 17a3.5 3 0 1 1-7 0 3.5 3 0 1 1 7 0 M21 15a3.5 3 0 1 1-7 0 3.5 3 0 1 1 7 0",
  battery:"M2 6h17v12H2z M22 10v4 M6 10v4 M10 10v4 M14 10v4",
  motor:"M14 2 4 14h7l-1 8 10-12h-7z",
  target:"M12 3a9 9 0 1 0 .01 0 M12 7a5 5 0 1 0 .01 0 M12 12h.01"
};
function icon(name,size=19){
  return `<svg width="${size}" height="${size}" viewBox="0 0 24 24" fill="${['play','pause','step','next'].includes(name)?'currentColor':'none'}" stroke="currentColor" stroke-width="1.7" stroke-linejoin="round" stroke-linecap="round" aria-hidden="true"><path d="${paths[name]}"/></svg>`;
}
document.querySelectorAll('[data-icon]').forEach(el=>el.innerHTML=icon(el.dataset.icon));
const drives=JSON.parse($('drives').textContent);
const names={advanced:'Advanced drive',standard:'Standard drive',combined:'Combined emergencies',water:'Waterlogged road',verification:'V2V verification',sensor_failure:'Dual sensor failure'};
const title=s=>s.replaceAll('_',' ').replace(/^./,c=>c.toUpperCase());
const fmt=(n,d=1)=>Number(n).toFixed(d);
const clock=n=>[Math.floor(n/60),n%60].map(v=>String(v).padStart(2,'0')).join(':');
const warningNames=['Overspeed','Low battery','Obstacle','Battery fault','Remote brake','Sensor uncertainty','Road hazard','Depleted'];
const row=(label,value)=>`<div class="row">${label}<strong>${value}</strong></div>`;
const panel=(name,body)=>`<article class="panel"><h2>${name}</h2>${body}</article>`;
const tag=(label,style='good')=>`<span class="tag ${style}">${label}</span>`;
const measure=(val,unit,d=1)=>+val<0?'—':fmt(val,d)+' '+unit;
const status=val=>+val?'On':'Off';
let drive,t=0,timer=null,page='overview',events=[];
for(const key of ['advanced','standard',...Object.keys(drives).filter(k=>!['advanced','standard'].includes(k))]){
  $('scenario').add(new Option(names[key]||title(key),key));
}
function choose(){
  pause();
  drive=drives[$('scenario').value];
  t=0;
  events=drive.flatMap((r,i)=>r.events.split('|').filter(e=>e&&e!=='-').map(text=>({i,text})));
  $('seek').max=drive.length-1;
  $('duration').textContent=clock(drive.length-1);
  render();
}
function map(r){
  const w=$('map').clientWidth,h=$('map').clientHeight;
  if(!w||!h)return;
  const dx=(w-20)/8,dy=(h-16)/8;
  const x=i=>10+(i%8+.5)*dx,y=i=>8+(Math.floor(i/8)+.5)*dy;
  const path=r.route.split(' ').map(Number);
  let cells='',hazards='';
  [...r.grid].forEach((c,i)=>{
    const label={'P':'Pothole','W':'Water','O':'Obstruction'}[c];
    cells+=`<rect x="${x(i)-dx/2+2}" y="${y(i)-dy/2+2}" rx="4" width="${dx-4}" height="${dy-4}" fill="${c==='#'?'#41484f':'#1b2024'}"><title>Row ${Math.floor(i/8)}, column ${i%8} · ${label||(c==='#'?'Blocked':'Road')}</title></rect>`;
    if(label)hazards+=`<g transform="translate(${x(i)} ${y(i)})"><title>${label}</title><rect x="-8" y="-8" width="16" height="16" rx="3" fill="#ffc46d" transform="rotate(45)"/><text y="4" text-anchor="middle" font-size="11" font-weight="bold">${c}</text></g>`;
  });
  const points=path.map(i=>x(i)+','+y(i)).join(' ');
  const [first,second]=path;
  const angle=second==null?0:Math.atan2(y(second)-y(first),x(second)-x(first))*180/Math.PI;
  $('map').innerHTML=`<svg viewBox="0 0 ${w} ${h}" role="img" aria-label="Vehicle at ${r.row},${r.column}. Goal at 7,7. ${r.steps} steps left.">
    ${cells}<g stroke-linejoin="round" fill="none"><polyline points="${points}" stroke="#bafa6520" stroke-width="13"/><polyline points="${points}" stroke="#bafa65" stroke-width="3.4"/></g>
    ${path.slice(1,-1).map(i=>`<circle cx="${x(i)}" cy="${y(i)}" r="3" fill="#d0fc92"/>`).join('')}
    <g transform="translate(${x(63)} ${y(63)})"><circle r="10" fill="white"/><path d="M-4 6V-6H5L2-3 5 0H-4" stroke="#14181c" fill="#14181c"/></g>
    ${hazards}<g transform="translate(${x(first)} ${y(first)}) rotate(${angle})"><circle r="14" fill="#bafa653b"/><circle r="10.5" fill="#bafa65"/><path d="M6 0 -5 -5 -3 0 -5 5Z" fill="#14200d"/></g></svg>`;
}
function logEntry({i,text}){
  const color=/Rejected|FAILED|denied|STOPPED|BRAKE/.test(text)?'var(--red)':/Hazard|UDP|warning|DEGRADED/i.test(text)?'var(--amber)':'var(--green)';
  return `<button class="entry" data-tick="${i}"><time>${clock(i)}</time><i style="background:${color}"></i>${text}</button>`;
}
function chart(){
  const line=key=>drive.slice(0,t+1).map((v,i)=>[46+i*930/(drive.length-1),194-v[key]*1.05].join(',')).join(' ');
  $('chart').innerHTML=`<svg viewBox="0 0 1000 232">
  ${[0,40,80,120,160].map(n=>`<path stroke="#34393f" d="M46 ${194-n*1.05}h930"/><text x="6" y="${199-n*1.05}" fill="#a3aab2">${n}</text>`).join('')}
  ${drive.filter(v=>v.time%10===0).map(v=>`<text x="${46+v.time*930/(drive.length-1)}" y="220" text-anchor="middle" fill="#a3aab2">${v.time}s</text>`).join('')}
  <polyline points="${line('target')}" stroke="#93bfff" stroke-width="2" stroke-dasharray="6 5" fill="none"/>
  <polyline points="${line('speed')}" stroke="#bafa65" stroke-width="3" fill="none"/>
  <circle cx="${46+t*930/(drive.length-1)}" cy="${194-drive[t].speed*1.05}" r="5" fill="#bafa65"/></svg>
  <span style="color:var(--green)">● Actual speed</span> &nbsp; <span style="color:#93bfff">– – Target</span>`;
}
function render(){
  const r=drive[t],last=t===drive.length-1;
  const warnings=warningNames.filter((_,i)=>r.warnings&(1<<i)).join(' · ')||'No active warnings';
  $('play').innerHTML=icon(timer?'pause':'play',21);
  $('play').ariaLabel=timer?'Pause':'Play';
  $('playState').textContent=timer?'Playing':last?'Finished':'Paused';
  $('playState').className='badge'+(timer?' good':'');
  $('elapsed').textContent=clock(t);
  $('seek').value=t;
  $('seek').style.setProperty('--pct',100*t/(drive.length-1)+'%');
  $('step').disabled=$('next').disabled=last;
  $('warnings').textContent=warnings;
  $('warnings').style.color=+r.warnings?'var(--amber)':'';
  const current=events.filter(e=>e.i<=t).reverse();
  if(page==='events'){
    $('timeline').innerHTML=current.map(logEntry).join('')||'No events recorded yet.';
    return;
  }
  const sensor=(key,name)=>row(name,measure(r[key],'m')+tag(title(r[key[0]+'health'].toLowerCase()),r[key[0]+'health']==='HEALTHY'?'good':r[key[0]+'health']==='FAILED'?'bad':'warn'));
  const health=sensor('lidar','LiDAR')+sensor('camera','Camera')+row('Fused distance',measure(r.fused,'m',2))+row('Time to collision',measure(r.ttc,'s',2));
  const lastMessage=current.find(e=>e.text.startsWith('UDP '));
  const udp=r.udp==='NONE'?'No messages':r.udp+(lastMessage?' · '+clock(lastMessage.i):'');
  const security=row('CAN frames',r.total)+row('Accepted / rejected',r.accepted+' / '+r.rejected)+row('Flood alerts',r.flood)+row('Last V2V',udp);
  if(page==='diagnostics'){
    $('details').innerHTML=panel('Vehicle systems',row('Driver demand',r.request+' km/h')+row('Battery charge',fmt(r.charge,3)+'%')+row('Battery temperature',r.temp+' °C')+row('Coolant',r.coolant+' °C')+row('Cooling fan',status(r.fan))+row('Recovered this tick',r.regen+' pp')+row('Active faults',r.faults||'None'))+
    panel('Perception',health+row('Closing speed',r.closing+' m/s')+row('Decision',title(r.reason))+row('Position','('+r.row+', '+r.column+')'))+
    panel('Communication',security+row('Security events',r.security)+row('Remote limit remaining',Math.max(0,r.until-t)+' s'));
    chart();return;
  }
  $('health').innerHTML=health;
  $('security').innerHTML=security;
  $('recent').innerHTML=current.slice(0,4).map(logEntry).join('');
  $('speed').textContent=Math.round(r.speed);
  $('reason').textContent=r.reason==='driver'?'Demand '+r.request+' km/h':title(r.reason);
  $('state').textContent=r.state;
  $('state').className='state '+(r.state==='CRUISE'?'good':r.state==='SLOW'?'warn':'bad');
  $('music').innerHTML=icon('music',16)+' Music '+status(r.music).toLowerCase();
  $('fan').innerHTML=icon('fan',16)+' Fan '+status(r.fan).toLowerCase();
  $('remaining').textContent=+r.steps?r.steps+' steps left':r.grid[63]==='@'?'Arrived':'No route';
  const meter=Array.from({length:10},(_,i)=>'<b class="'+(i<Math.round(r.charge/10)?'on':'')+'"></b>').join('');
  $('stats').innerHTML=[['battery','Battery',+fmt(r.charge),'%',meter],['motor','Motor PWM',+fmt(r.pwm),'%',''],['target','Target speed',r.target,' km/h','']].map(([id,label,value,unit,bars])=>`<div class="stat"><div class="statLabel">${icon(id,17)}${label}</div><strong>${value}</strong><small>${unit}</small><span class="meter">${bars}</span></div>`).join('');
  map(r);
}
function pause(){ clearInterval(timer);timer=null; }
function go(n){pause();t=Math.max(0,Math.min(drive.length-1,n));render();}
function play(){
  if(timer)pause();
  else{
    if(t===drive.length-1)t=0;
    timer=setInterval(()=>{if(++t===drive.length-1)pause();render();},1000/Number($('rate').value));
  }
  render();
}
function show(name){
  page=name;
  for(const p of ['overview','diagnostics','events'])$(p).hidden=p!==page;
  $('heading').textContent={overview:'Vehicle overview',diagnostics:'Diagnostics',events:'Event log'}[page];
  document.querySelectorAll('nav button').forEach(btn=>btn.classList.toggle('active',btn.dataset.page===page));
  render();
}
$('scenario').onchange=choose;
$('rate').onchange=()=>{if(timer){pause();play();}};
$('seek').oninput=()=>go(+$('seek').value);
$('play').onclick=play;
$('step').onclick=()=>go(t+1);
$('next').onclick=()=>go(events.find(e=>e.i>t)?.i??drive.length-1);
$('restart').onclick=()=>go(0);
$('help').onclick=()=>{pause();render();$('guide').showModal();};
$('shortcuts').innerHTML=[['Play or pause','Space'],['Step one second','N'],['Next event','E'],['Restart','R'],['Toggle diagnostics','D'],['Change rate','+ / −'],['Close help','Esc']].map(a=>row(...a)).join('');
$('download').onclick=()=>{
  const keys=Object.keys(drive[0]);
  const csv=[keys,...drive.slice(0,t+1).map(v=>keys.map(k=>v[k]))].map(line=>line.map(cell=>'"'+cell.replaceAll('"','""')+'"').join(',')).join('\r\n');
  const a=document.createElement('a');
  a.href=URL.createObjectURL(new Blob([csv],{type:'text/csv'}));
  a.download=$('scenario').value+'-'+t+'s.csv';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000);
};
document.addEventListener('click',e=>{
  const btn=e.target.closest('button');
  if(!btn)return;
  if(btn.dataset.page)show(btn.dataset.page);
  if(btn.dataset.tick!=null){go(+btn.dataset.tick);show('overview');window.scrollTo(0,0);}
});
document.addEventListener('keydown',e=>{
  if(e.ctrlKey||e.metaKey||e.altKey||$('guide').open||e.target.tagName==='SELECT')return;
  const key=e.key.toLowerCase();
  if(key===' ' && e.target.tagName==='BUTTON' && e.target.matches(':focus-visible'))return;
  const id={' ':'play',n:'step',e:'next',r:'restart','?':'help'}[key];
  if(id){e.preventDefault();$(id).click();}
  if(key==='d')show(page==='diagnostics'?'overview':'diagnostics');
  if(['+','=','-'].includes(key)){
    const rate=$('rate');
    rate.selectedIndex=Math.max(0,Math.min(rate.length-1,rate.selectedIndex+(key==='-'?-1:1)));
    rate.onchange();
  }
});
new ResizeObserver(()=>map(drive[t])).observe($('map'));
choose();
