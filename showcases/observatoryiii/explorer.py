#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Build a standalone, offline 24-hour explorer from detailed CoastalObservatory runs."""

import argparse
import base64
import csv
import hashlib
import json
import shlex
from pathlib import Path

HERE = Path(__file__).resolve().parent


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def bathymetry():
    directory = HERE.parent / 'underwater/coruna/data'
    grid = json.loads((directory / 'manifest.json').read_text())
    path = directory / 'depth.csv'
    if digest(path) != grid['depthSha256']:
        raise ValueError('Survey hash mismatch')
    with path.open() as f:
        # Keep dry and unsurveyed cells separate. One byte per cell at 0.2 m
        # resolution is enough for the colour scale. Routes use full precision.
        values = bytes(255 if v == '-9999' else 0 if v == 'land' else max(1, round(float(v) * 5))
                       for row in csv.reader(f) for v in row)
    keys = ('nx', 'ny', 'dx', 'originX', 'originY')
    return dict(**{k: grid[k] for k in keys}, cells=base64.b64encode(values).decode())


def read_campaign(label, directory):
    base = Path(directory)
    source, = base.glob('*.events.csv')
    stats = source.with_name(source.name.removesuffix('.events.csv') + '.csv')
    scalar, = base.glob('*.sca')
    config = {}
    for line in scalar.read_text().splitlines():
        if line.startswith(('par CoastalObservatory.manager ', 'par CoastalObservatory ')):
            _, _, name, value = shlex.split(line)
            config[name] = value.strip('"')
    if ([config[k] for k in ('hours', 'vehicles', 'sites', 'docks', 'gateways', 'fast')] !=
            ['24', '2', '32', '2', '2', 'false']):
        raise ValueError('Expected a detailed 24-hour packet run with two collectors and 32 sites')
    with stats.open() as f:
        totals = {name: float(value) for name, value in csv.reader(f)}
    events = []
    with source.open() as f:
        reader = csv.reader(f)
        if next(reader) != ['seconds', 'event', 'source', 'target', 'a', 'b', 'c']:
            raise ValueError('Unexpected trace schema')
        for t, kind, i, j, a, b, c in reader:
            events.append([float(t), kind, int(i), int(j), float(a), float(b), float(c)])
    # Keep one immutable sequence of offers. Packet rows have simulator IDs,
    # while offer / carry / shore rows have the site's zero-based index.
    tx_count = sum(r[1].startswith('tx.') for r in events)
    if tx_count != totals['sent'] or any(events[i][0] > events[i + 1][0] for i in range(len(events) - 1)):
        raise ValueError(f'Incomplete or unsorted packet log in {base}')
    for event, total in [('site', 'active'), ('offer', 'offered'), ('shore', 'delivered'), ('charge', 'charges')]:
        if sum(r[1] == event for r in events) != totals.get(total, 0):
            raise ValueError(f'Expected {total} and {event} to agree in {base}')
    offered = {(i, j): a for _, kind, i, j, a, _, _ in events if kind == 'offer'}
    if len(offered) != totals['offered'] or any(offered.get((i, j)) != a for _, kind, i, j, a, _, _ in events
                                               if kind == 'shore'):
        raise ValueError('Missing or inconsistent observation identity')
    keep = ('site', 'offer', 'carry', 'gateway', 'shore', 'warning', 'route', 'alignment', 'charge',
            'disconnect', 'abort', 'level', 'backhaul', 'poll', 'tx.sample', 'tx.cell', 'tx.vde',
            'tx.sat', 'tx.downlink', 'tx.wired', 'tx.acoustic', 'tx.induction', 'tx.optical')
    meta = {k: config[k] for k in ('policy', 'trial', 'scenario', 'sampling')}
    return {'label': label, 'meta': meta, 'totals': totals, 'data': [row for row in events if row[1] in keep],
                'sha256': {path.name: digest(path) for path in (source, stats)}}


def generate(cases, output_path):
    """Write a deterministic, self-contained page. No web server or remote assets."""
    if not cases:
        raise ValueError('At least one scenario is required')
    runs = [read_campaign(label, path) for label, path in cases.items()]
    payload = json.dumps({'runs': runs, 'grid': bathymetry()}, separators=(',', ':'), allow_nan=False)
    output = Path(output_path)
    output.parent.mkdir(exist_ok=True, parents=True)
    temp = output.with_suffix('.tmp')
    temp.write_text(PAGE.replace('@@DATA@@', payload.replace('<', r'\u003c')), encoding='utf-8')
    temp.replace(output)


PAGE = r'''<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>A Coruña · Underwater Observatory III</title>
<style>
*{box-sizing:border-box}
:root{--ink:#112f46;--sea:#006b70;--muted:#4e6977;--line:#cbdcdf;--foam:#e9f4f4;--rust:#a23a17}
body{margin:0;color:var(--ink);background:#f4f8fa;font:16px/1.45 system-ui,sans-serif;font-variant-numeric:tabular-nums}
main{width:min(1360px,96%);margin:0 auto 2em}
header,.switch,.row,.scrub,footer{display:flex;align-items:center;gap:12px;flex-wrap:wrap}
header{justify-content:space-between;padding:18px 0}
h1,h2,h3,p{margin:0}
h1{font-size:clamp(23px,2.1vw,32px);line-height:1.2;letter-spacing:-.03em}
h2{font-size:22px;letter-spacing:-.025em}
header p,.note,footer{color:var(--muted);font-size:14px}
button,select{font:inherit;color:var(--ink);background:white;border:1px solid #94b5bc;border-radius:6px;min-height:36px;padding:5px 10px;cursor:pointer;max-width:100%}
button:hover,select:hover{background:#e5f6f7}
button:focus-visible,select:focus-visible,input:focus-visible{outline:3px solid #db7716;outline-offset:2px}
.switch{display:grid;grid-template-columns:1fr;gap:3px;font-size:14px;max-width:100%}
.switch select{font-size:16px;min-width:220px}
.panel{display:grid;grid-template-columns:1.85fr 1fr;border:1px solid var(--line);border-radius:10px;overflow:hidden;background:white}
.chart{background:#082f47;color:white;align-self:stretch;display:flex;flex-direction:column;justify-content:center;min-width:0}
.chart svg{display:block;width:100%;height:auto}
.map{position:relative}
canvas{width:100%;display:block}
#overlay{position:absolute;inset:0}
#overlay text{font-weight:600;paint-order:stroke;stroke:#0b3549;stroke-width:4px;stroke-linejoin:round;fill:white;font-size:16px}
#overlay .focus{cursor:pointer}
#overlay .focus:focus circle{stroke:white;stroke-width:4px}
.toolbar{display:flex;align-items:center;justify-content:space-between;padding:10px 16px;gap:8px;flex-wrap:wrap}
.toolbar button{background:#174860;color:white;border:1px solid #74acbd;font-size:14px}
.toolbar button:hover{background:#216882}
#clock{font-weight:600;font-size:20px;letter-spacing:.03em}
.key{font-size:13px;gap:9px;justify-content:center;padding:8px 6px;display:flex;flex-wrap:wrap;align-items:center}
.depth{height:9px;width:95px;background:linear-gradient(to right,#b5e5d7,#459da5,#0b5277,#092f52)}
#time{flex:1;min-width:85px;accent-color:#66eee2}
.scrub{padding:10px 16px 16px;font-size:14px}
.story{min-width:0;padding:20px 22px}
.row{margin:10px 0;font-size:14px}
.row label{display:flex;gap:5px;align-items:center}
#path{list-style:none;padding:0;margin:12px 0;overflow:auto;max-height:360px}
#path button{display:grid;text-align:left;width:100%;gap:8px;align-items:baseline;grid-template-columns:105px 1fr;border:none;border-left:3px solid #b0ced1;border-radius:0;font-size:14px;padding:9px}
#path time{font-size:13px;font-weight:600;color:var(--sea)}
#path button.active{border-color:var(--sea);background:var(--foam)}
#path button.loss,#path button.loss time{color:var(--rust)}
#reading{font-size:19px;font-weight:650}
#status{margin-top:5px;font-size:15px}
#shortcuts{margin-top:14px;gap:6px}
#shortcuts button{font-size:14px}
section{padding:22px 0}
.telemetry{display:grid;grid-template-columns:1fr 1fr;gap:36px}
#charge{display:flex;flex-wrap:wrap;gap:6px;margin:12px 0}
#charge button{padding:4px 8px;font-size:14px;min-height:31px}
#charge button.selected{background:#0b6268;color:white}
#nav svg,#energy svg{display:block;width:100%}
#nav text,#energy text{font-size:14px;fill:var(--ink)}
table{border-collapse:collapse;font-size:14px;width:100%;white-space:nowrap}
th,td{text-align:right;padding:10px;border-bottom:1px solid var(--line)}
th:first-child,td:first-child{text-align:left}
tr.current{background:#dbefee}
.scroll{overflow:auto}
footer{border-top:1px solid var(--line);padding:16px 0;align-items:start}
footer p{max-width:76ch}
@media(min-width:1000px){.story{display:flex;flex-direction:column}#path{max-height:330px}#shortcuts{margin-top:auto}}
@media(max-width:990px){.panel,.telemetry{grid-template-columns:1fr}.story{padding:16px}.telemetry{gap:0}#path{max-height:none}.chart{justify-content:start}}
@media(max-width:500px){main{width:95%}.scrub{gap:6px}.story{padding:14px}.toolbar{padding:8px}.toolbar button{font-size:13px}#clock{font-size:17px}.toolbar span{display:none}.key{font-size:12px}.row{gap:7px}.row label{gap:4px}#path button{grid-template-columns:96px 1fr;font-size:13px;padding:8px 5px}}
</style></head>
<body><main>
<header><div><h1>A day under the Ría de A Coruña</h1>
<p>Autonomous Underwater Observatory III · 32 instruments, two collectors, two docks</p></div>
<label class="switch">Policy and deployment seed<select id="run"></select></label></header>
<div class="panel">
<div class="chart">
<div class="toolbar"><output id="clock"></output><span>1 June 1990 · UTC</span>
<button id="zoom">Inspect instrument group</button></div>
<div class="map"><canvas id="depth" width="880" height="520" aria-hidden="true"></canvas>
<svg id="overlay" viewBox="0 0 880 520" aria-label="Bathymetry, instrument locations and vehicle routes"></svg></div>
<div class="key"><span>Depth</span>0 m <span class="depth"></span>30 m <span>◩ Missing</span><span style="color:#e8d5b3">■ Dry</span>
<span>● Instrument</span><span style="color:#ffdc79">▲ AUV 0</span><span style="color:#94ffd9">▲ AUV 1</span></div>
<div class="scrub"><button id="play">Play</button>00 h<input type="range" id="time" min="0" max="86400" step="0.001" aria-label="UTC time in seconds">24 h</div>
</div>
<div class="story"><h2>Follow one reading</h2>
<div class="row"><label>Site <select id="site"></select></label><label>Sequence <select id="seq"></select></label></div>
<div id="reading"></div><p id="status"></p><ol id="path"></ol>
<p class="note">Select a step to move the map clock. Times include packet service, travel and waiting.</p>
<div id="shortcuts" class="row"><button id="warning">Find warning</button>
<button id="retry">Find a failed link</button><button id="pending">Find an undelivered reading</button></div>
</div></div>
<div class="telemetry">
<section><h2>Charging visits</h2><p class="note">Each line joins recorded levels at connection and disconnection. Select the arrival time and vehicle number to inspect a visit.</p>
<div id="energy"></div><div id="charge"></div><p id="chargeNote"></p></section>
<section><h2>Docking clearance</h2><p id="navLead"></p><div id="nav"></div><p class="note">A third of the 1 m capture radius is available for position offset and another third for uncertainty. The controller checks both separately, along with age, geometry and heading.</p></section>
</div>
<section><h2>Compare deployments</h2><p class="note">Select a row to replay that run. Compare policies at the same seed. A single day cannot establish an expected ranking.</p>
<div class="scroll"><table><thead><tr><th>Run</th><th>Seed</th><th>Delivered / offered</th><th>Fresh map cells</th><th>Detected episodes / total</th><th>Charges</th><th>Vehicle load</th></tr></thead><tbody id="compare"></tbody></table></div>
<p class="note">Readings are fresh for four hours after acquisition. Vehicle load excludes charging losses.</p></section>
<footer><p>Temperatures, positions and faults are simulated. The measured A Coruña gauge record is a separate daily sea level. <span id="level"></span> The map uses metres east and south of E4CO. Lines show recorded route legs with linear motion between endpoints.</p>
<p>Depth survey © Instituto Hidrográfico de la Marina. Obra derivada de MBAR24 2024 CC-BY-NC 4.0 ihm.es. Noncommercial use only. Unsuitable for navigation.</p></footer>
</main><script>
'use strict';
const {runs,grid}=@@DATA@@;
const $=id=>document.getElementById(id);
const water=atob(grid.cells);
const tint=['#ffdc79','#94ffd9'];
let run,by,stamp=0,zoom=false,view,playing=0,steps=[];
const events=name=>by[name]||[];
const pick=(name,site,seq)=>events(name).find(r=>r[2]===site && r[3]===seq);
const time=t=>new Date(t*1000+.5).toISOString().slice(11,23);
const fmt=t=>t>=86400?'24:00:00.000':time(t);
const option=(element,name,id)=>element.add(new Option(name,id));
function choice(id,values,selected){
  $(id).replaceChildren();
  values.forEach(n=>option($(id),n,n));
  $(id).value=selected;
}
function load(index) {
  stop();run=runs[index];by={};
  run.data.forEach(row=>(by[row[1]]??=[]).push(row));
  $('run').value=index;
  [...$('compare').rows].forEach((r,i)=>r.classList.toggle('current',i===+index));
  $('warning').disabled=!events('warning').length;
  $('retry').disabled=!failedLink();
  $('pending').disabled=!undelivered();
  const first=events('warning')[0]||events('offer')[0];
  $('level').textContent=events('level').length?'At noon the gauge reported '+events('level')[0][4]+' mm above its own zero.':'No gauge report reached shore.';
  select(first[2],first[3]);
  visits();
}
function select(site,seq) {
  choice('site',events('site').map(r=>r[2]),site);
  const numbers=events('offer').filter(r=>r[2]===site).map(r=>r[3]);
  choice('seq',numbers,numbers.includes(seq)?seq:numbers[0]);
  showReading();
}
function undelivered(){return events('offer').find(r=>!pick('shore',r[2],r[3]))}
function failedLink(){
  const miss=events('backhaul').find(r=>r[6]);
  return miss && events('gateway').find(r=>r[4]===miss[2]);
}
function showReading() {
  stop();
  const site=+$('site').value,seq=+$('seq').value;
  const get=kind=>pick(kind,site,seq);
  const offer=get('offer'),carry=get('carry'),hub=get('gateway'),end=get('shore');
  const alert=get('warning');
  steps=[];
  const add=(t,title,lost=false)=>steps.push({t,title,lost});
  add(offer[0],'Instrument records temperature');
  // The poll logs the first sequence only. A matching carry event proves
  // which records arrived together. Never infer the contents of a lost batch.
  events('poll').filter(r=>r[2]===site && r[5]===seq && r[6]).forEach(r=>add(r[0],'Acoustic attempt lost',true));
  if(carry){
    const samples=events('tx.sample').filter(r=>!r[6] && Math.abs(r[0]+r[5]-carry[0])<.000001);
    if(samples.length===1)add(samples[0][0],'Acoustic packet · '+samples[0][4]+' B');
    add(carry[0],'AUV '+carry[4]+' takes custody');
  }
  if(hub){
    const links=['optical','induction','acoustic'].filter(type=>
      events('tx.'+type).some(r=>!r[6] && Math.abs(r[0]+r[5]-hub[0])<.000001));
    add(hub[0],'Gateway '+hub[5]+' accepts batch '+hub[4]+(links.length===1?' via '+links[0]:''));
    events('backhaul').filter(r=>r[2]===hub[4] && (!end||r[0]<end[0])).forEach(r=>{
      const packet=run.data[run.data.indexOf(r)+1];
      const carrier=({'tx.cell':'Cellular','tx.vde':'VDE','tx.sat':'Satellite'})[packet?.[1]]||'Backhaul';
      add(r[0],carrier+' attempt '+r[3]+(r[6]?' lost':''),!!r[6]);
    });
  }
  if(end)add(end[0],alert?'Shore raises a warning':'Shore accepts reading');
  $('reading').textContent=(offer[4]/1000).toFixed(3)+' °C · '+(alert?'Warning':end?'Delivered':'No shore receipt');
  $('status').textContent=end?'Age on arrival '+(end[0]-offer[0]).toFixed(3)+' s':'No valid shore delivery before the 24 h cutoff.';
  $('path').replaceChildren();
  steps.forEach(s=>{
    const item=document.createElement('li'),button=document.createElement('button');
    button.innerHTML='<time>'+fmt(s.t)+'</time><span>'+s.title+'</span>';
    button.className=s.lost?'loss':'';
    button.onclick=()=>{stop();seek(s.t)};
    item.append(button);$('path').append(item);
  });
  background();
  seek(carry?carry[0]:offer[0]);
}
function background(){
  const site=events('site').find(r=>r[2]===+$('site').value);
  const centre=site[3]===0?[-140,-535]:[220,-580];
  const points=events('site').filter(r=>r[3]===site[3]);
  centre[1]=points.reduce((s,r)=>s+r[5],0)/points.length;
  const next=zoom?[centre[0]-44,centre[1]-26,.1]:[-785,-745,1.625];
  if(view && next.every((value,i)=>value===view[i]))return;
  view=next;
  const ctx=$('depth').getContext('2d'),image=ctx.createImageData(880,520);
  const colors=[[181,229,215],[69,157,165],[11,82,119],[9,47,82]];
  for(let j=0;j<520;j++)for(let i=0;i<880;i++){
    const x=(view[0]+i*view[2]-grid.originX)/grid.dx,y=(view[1]+j*view[2]-grid.originY)/grid.dx;
    const d=water.charCodeAt(Math.round(y)*grid.nx+Math.round(x));
    const k=4*(j*880+i);
    let rgb;
    if(d===255)rgb=(i+j)%9<2?[69,90,103]:[55,73,87];
    else if(!d)rgb=[196,187,154];
    else{
      const depth=Math.min(2.999,d/50),band=Math.floor(depth);
      rgb=colors[band].map((c,n)=>c+(colors[band+1][n]-c)*(depth-band));
      if(i && j && d%25===0)rgb=rgb.map(c=>c*1.12);
    }
    image.data.set([...rgb,255],k);
  }
  ctx.putImageData(image,0,0);
  $('zoom').textContent=zoom?'Show full route':'Inspect instrument group';
}
function draw(){
  const x=v=>(v-view[0])/view[2],y=v=>(v-view[1])/view[2];
  const mark=(a,b,t)=>'<text x="'+a+'" y="'+b+'">'+t+'</text>';
  const overlay=$('overlay');
  let s='';
  const scale=zoom?10:200;
  s+='<path d="M24 485v7h'+scale/view[2]+'v-7 M845 56V22l-5 10m5-10l5 10" stroke="white" fill="none" stroke-width="2"/>';
  s+=mark(24,480,scale+' m')+mark(839,76,'N');
  if(!zoom)s+=mark(x(0)+10,y(0)+6,'E4CO')+mark(x(0)-7,y(0)+6,'+');
  for(let i=0;i<2;i++){
    const dock=-140+360*i;
    let a=dock+3*i,b=20,trail=x(a)+','+y(b);
    for(const [t,,j,,u,v,end] of events('route')){
      if(j!==i||t>stamp)continue;
      const f=Math.min(1,(stamp-t)/(end-t));
      a+=(u-a)*f;b+=(v-b)*f;
      trail+=' '+x(a)+','+y(b);
    }
    s+='<polyline points="'+trail+'" fill="none" stroke="'+tint[i]+'" stroke-width="3" stroke-opacity=".85" stroke-dasharray="'+(i?'8 3':'none')+'"/>';
    if(!zoom){
      s+='<rect x="'+(x(dock)-8)+'" y="'+(y(0)-8)+'" width="16" height="16" fill="white" stroke="#092f52"/>';
      const labelX=x(dock)+(i===0?-123:20);
      s+=mark(labelX,y(0)-4,'Dock '+i);
      s+='<circle cx="'+x(dock)+'" cy="'+y(20)+'" r="6" fill="#c6f4fd" stroke="#092f52"/>';
      s+=mark(labelX,y(20)+13,'Gateway '+i);
    }
    s+='<path transform="translate('+x(a)+' '+y(b)+')" d="M0 -12L-9 10L0 6L9 10Z" fill="'+tint[i]+'" stroke="#0a3248" stroke-width="2"/>';
    if(!zoom)s+=mark(x(a)+(i===0?15:-79),y(b)+(b>-60?32:22),'AUV '+i);
  }
  for(const [,,id,sector,a,b] of events('site')){
    const selected=id===+$('site').value;
    if(x(a)<0||x(a)>880||y(b)<0||y(b)>520)continue;
    s+='<g class="focus" data-id="'+id+'" transform="translate('+x(a)+' '+y(b)+')" role="button" aria-label="Site '+id+'" tabindex="'+(zoom?0:-1)+'">';
    s+='<circle r="'+(zoom?11:3)+'" fill="'+(selected?'#ffbf57':'white')+'" stroke="#0b3549"/>';
    if(zoom)s+=mark(-8,32,id);
    s+='</g>';
  }
  const r=events('site').find(r=>r[2]===+$('site').value);
  s+='<circle cx="'+x(r[4])+'" cy="'+y(r[5])+'" r="'+(zoom?16:10)+'" fill="none" stroke="#ffbf57" stroke-width="3" pointer-events="none"/>';
  if(!zoom)for(const i of [0,1]){
    const first=events('site').find(r=>r[3]===i);
    s+=mark(x(first[4])-42,y(first[5])-23,'Group '+i+' · 16 sites');
  }
  overlay.innerHTML=s;
}
function seek(t){
  stamp=Math.min(t,86400);
  $('clock').textContent=fmt(stamp);$('time').value=stamp;
  const current=steps.findLastIndex(s=>s.t<=stamp+.000001);
  [...$('path').querySelectorAll('button')].forEach((b,i)=>b.classList.toggle('active',i===current));
  draw();
}
function stop(){if(playing)clearInterval(playing);playing=0;$('play').textContent='Play'}
function visits(){
  const links=events('alignment');
  $('charge').replaceChildren();
  let chart='<text x="62" y="12">Each row runs from 0 to 240 kJ</text>';
  for(let h=0;h<=24;h+=6)chart+='<path stroke="#b3cdd5" d="M'+(62+h*20)+' 18v117"/><text x="'+(52+h*20)+'" y="156">'+h+' h</text>';
  links.forEach((r,index)=>{
    const [t,,j,k,sigma,offset,ok]=r;
    const next=links.find(l=>l[0]>t && l[2]===j);
    const same=v=>v[0]>=t && v[0]<(next?.[0]??86400) && v[2]===j && v[3]===k;
    const start=events('charge').find(same),end=events('disconnect').find(same);
    const button=document.createElement('button');
    button.textContent=fmt(t).slice(0,5)+' · '+j;
    button.onclick=()=>{
      [...$('charge').children].forEach(b=>b.classList.toggle('selected',b===button));
      $('navLead').textContent='AUV '+j+' at dock '+k+' · '+fmt(t)+' · '+(ok?'Aligned':'Refused');
      $('chargeNote').textContent=start&&end?
        'AUV '+j+' at dock '+k+' for '+(end[0]-start[0]).toFixed(1)+' s. Storage rose from '+(start[4]/1000).toFixed(2)+' to '+(end[4]/1000).toFixed(2)+' kJ.':
        start?'Still charging at cutoff.':'No charging contact.';
      let bars='';
      for(const [y,label,m] of [[40,'Position offset',offset],[94,'2.4 × uncertainty',2.4*sigma]]){
        bars+='<text x="12" y="'+y+'">'+label+' · '+(m*1000).toFixed(1)+' mm</text>';
        bars+='<rect x="12" y="'+(y+8)+'" width="500" height="13" fill="#d2e6e9"/>';
        bars+='<rect x="12" y="'+(y+8)+'" width="'+Math.min(500,1500*m)+'" height="13" fill="#006b70"/>';
      }
      $('nav').innerHTML='<svg viewBox="0 0 550 146">'+bars+'<path d="M512 25v104" stroke="#a23a17" stroke-width="2"/><text x="512" y="17" text-anchor="end">333.3 mm limit</text></svg>';
      stop();seek(t);
    };
    $('charge').append(button);
    if(start&&end){
      const a=62+start[0]/180,b=62+end[0]/180,c=20+67*j+(240000-start[4])/4800,d=20+67*j+(240000-end[4])/4800;
      chart+='<path d="M'+a+' '+c+'L'+b+' '+d+'" stroke="'+(j?'#007174':'#bc510d')+'" stroke-width="4"/>';
    }
  });
  $('energy').innerHTML='<svg viewBox="0 0 560 164">'+chart+'<text x="0" y="31">AUV 0</text><text x="0" y="99">AUV 1</text><path stroke="#b3cdd5" d="M56 77H542"/></svg>';
  if(links.length){
    const initial=stamp;
    $('charge').firstChild.click();
    seek(initial);
  }else{
    $('nav').textContent='No docking observations in this run.';
    $('navLead').textContent=$('chargeNote').textContent='';
  }
}
$('overlay').addEventListener('click',e=>{const el=e.target.closest('[data-id]');if(el)select(+el.dataset.id,+$('seq').value)});
$('overlay').addEventListener('keydown',e=>{if(e.key==='Enter'||e.key===' '){e.preventDefault();select(+e.target.dataset.id,+$('seq').value)}});
$('time').oninput=e=>{stop();seek(+e.target.value)};
$('zoom').onclick=()=>{zoom=!zoom;background();draw()};
$('play').onclick=()=>{
  if(playing)return stop();
  if(stamp>=86400)seek(0);
  $('play').textContent='Pause';
  playing=setInterval(()=>{seek(stamp+10);if(stamp>=86400)stop()},50);
};
$('site').onchange=()=>select(+$('site').value,+$('seq').value);
$('seq').onchange=showReading;
for(const [id,find] of [['pending',undelivered],['retry',failedLink],['warning',()=>events('warning')[0]]]){
  $(id).onclick=()=>{const r=find();if(r)select(r[2],r[3])};
}
$('run').onchange=()=>load(+$('run').value);
function runTitle(r){
  const policy={fixed:'Fixed',auction:'Auction',central:'Central recovery'}[r.meta.policy]||r.meta.policy;
  const sampling={periodic:'periodic',threshold:'threshold',energy:'energy-aware'}[r.meta.sampling];
  return policy+' · '+sampling+(r.meta.scenario==='faults'?'':' · '+r.meta.scenario);
}
runs.forEach((r,index)=>{
  const t=r.totals,name=runTitle(r)+' · seed '+r.meta.trial;
  option($('run'),name,index);
  const row=$('compare').insertRow(),button=document.createElement('button');
  row.insertCell().append(button);button.textContent=runTitle(r);button.title=r.label;
  button.onclick=()=>{load(index);$('run').focus();window.scrollTo(0,0)};

  for(const value of [r.meta.trial,(t.delivered||0)+' / '+t.offered,(100*(t.fresh||0)/t.cells).toFixed(1)+'%',
                      (t.hits||0)+' / '+t.episodes,t.charges||0,(t.vehicleJ/1000).toFixed(1)+' kJ'])
    row.insertCell().textContent=value;
});
load(0);
</script></body></html>'''


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('cases', nargs='+', metavar='LABEL=DIRECTORY')
    args = parser.parse_args()
    generate(dict(item.split('=', 1) for item in args.cases), args.output)
