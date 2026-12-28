// SPDX-License-Identifier: LGPL-3.0-or-later
"use strict";
const $ = selector => document.querySelector(selector);
const traces = JSON.parse($("#data").textContent);
const art = JSON.parse($("#art").textContent);
const canvas = $("canvas"), ctx = canvas.getContext("2d");
const white = "#f4fbff", cyan = "#6cf6ff", amber = "#ffca75", coral = "#ff997b", green = "#83ffcd";
const images = {};
let scene, name, time, playing = false, previousFrame, width, height, size;
const slider = $("#seekTime");
const choices = [...document.querySelectorAll("#choices button")];
const stats = [...document.querySelectorAll(".stats span")];

function text(node, value) {
    if (node.textContent !== value) node.textContent = value;
}
function blend(a, b, fraction) {
    return a + (b - a) * fraction;
}
// The lookup axis must be monotone. Both axes of the playback guide are
// monotone so that we can also map a seek back to presentation time.
function interpolate(points, t, x = 0, y = 1) {
    const i = points.findIndex(p => p[x] >= t);
    if (i < 0) return points.at(-1)[y];
    if (!i) return points[0][y];
    const a = points[i-1], b = points[i];
    return blend(a[y], b[y], (t - a[x]) / (b[x] - a[x]));
}
function distance(a, b) {
    return Math.hypot(a[0]-b[0], a[1]-b[1]);
}
function line(points, color, weight = 1, dash = []) {
    ctx.beginPath();
    for (const [x, y] of points) ctx.lineTo(x, y);
    ctx.strokeStyle = color;
    ctx.lineWidth = weight;
    ctx.setLineDash(dash);
    ctx.stroke();
    ctx.setLineDash([]);
}
function circle([x, y], radius, color, stroke = 0) {
    ctx.beginPath();
    ctx.arc(x, y, radius, 0, Math.PI*2);
    if (stroke) {
        ctx.lineWidth = stroke;
        ctx.strokeStyle = color;
        ctx.stroke();
    } else {
        ctx.fillStyle = color;
        ctx.fill();
    }
}
function light(point, color, radius) {
    const fill = ctx.createRadialGradient(...point, 0, ...point, radius);
    fill.addColorStop(0, color);
    fill.addColorStop(0.18, color + "70");
    fill.addColorStop(1, color + "00");
    ctx.save();
    ctx.globalCompositeOperation = "lighter";
    circle(point, radius, fill);
    ctx.restore();
}
function label(value, x, y, color = white, align = "center", scale = 1) {
    ctx.save();
    ctx.font = `600 ${size*scale}px "Segoe UI", Lato, sans-serif`;
    ctx.textAlign = align;
    ctx.textBaseline = "middle";
    ctx.lineJoin = "round";
    ctx.lineWidth = 3.5;
    ctx.strokeStyle = "#03101eb5";
    ctx.shadowColor = "#010916";
    ctx.shadowBlur = 7;
    ctx.strokeText(value, x, y);
    ctx.fillStyle = color;
    ctx.fillText(value, x, y);
    ctx.restore();
}
function icon(key, point, w, angle = 0) {
    const image = images[key];
    if (!image?.naturalWidth) return;
    const h = w * image.naturalHeight / image.naturalWidth;
    ctx.save();
    ctx.translate(...point);
    ctx.rotate(angle);
    ctx.shadowColor = "#001023dc";
    ctx.shadowBlur = 12;
    ctx.shadowOffsetY = 4;
    ctx.drawImage(image, -w/2, -h/2, w, h);
    ctx.restore();
}
function pulse(a, b, fraction, color) {
    const at = f => a.map((v, i) => blend(v, b[i], f));
    const point = at(fraction);
    const trail = at(Math.max(0, fraction - .32));
    const gradient = ctx.createLinearGradient(...trail, ...point);
    gradient.addColorStop(0, color+"00");
    gradient.addColorStop(1, color);
    line([trail, point], gradient, 4);
    light(point, color, size*1.7);
    circle(point, 4, white);
}

function lastLight(late) {
    const data = traces.pass;
    const early = data.runs.early;
    const run = late ? data.runs.late : early;
    const e = Object.fromEntries(run.events.map(({kind, time}) => [kind, time]));
    const opening = data.schedule.ground_contact[0];
    const end = e.schedule_ended;
    const moments = late
        ? [[0, "Start"], [e.schedule_acquired, "Schedule"], [e.submitted, "Reading"],
           [e.access_start, "Access"], [end, "Interrupted"], [data.duration, "Final count"]]
        : [[0, "Start"], [e.submitted, "Reading"], [e.access_start, "Access"],
           [e.uplink_start, "Data uplink"], [e.relay_accepted, "Relay"], [e.shore_delivery, "Shore"]];
    return {
        title:"Last Light", subject:"Satellite radio", question:"Can a ship send one last reading before its satellite schedule expires?",
        choices:["Start at 64 s", "Start at 119 s"], measures:["Schedule left", "At shore"],
        notes:"One salinity reading travels via the VHF Data Exchange satellite service (VDE-SAT). The ship needs a schedule and an allocated uplink. A two-second link feeds a ground relay, which stores the reading until its shore contact opens at 110 s.",
        method:"The drawing enlarges motion along the prescribed satellite track. The dashed path shows the route, bright segments mark completed legs and the moving light follows the transfer. The service schedule ends at 120 s while the satellite is still overhead. The second satellite and unrelated stations are omitted.",
        duration:data.duration, start:94.411, moments,
        guide:late ? [[0,0],[6,60],[11,110],[14,119],[16,e.access_start],[18,e.access_arrival],[21,120],[25,160]]
                   : [[0,0],[5,60],[7,64],[10,e.access_start],[12,e.access_arrival],[15,e.uplink_start],
                      [18,e.satellite_receipt],[20,e.relay_accepted],[24,110],[25,e.shore_delivery],[28,120],[31,160]],
        draw(t) {
            const offset = interpolate(data.geometry.satellite_track, t, 0, 2);
            const sx = width*(.51+offset/65000);
            const satellite = [sx, height*.27];
            const ship = [width*.16, height*.77], relay = [width*.61, height*.76], shore = [width*.85, height*.8];
            const active = t >= e.schedule_acquired && t < end;
            const onBoard = t >= e.satellite_receipt, atRelay = t >= e.relay_accepted, ashore = t >= e.shore_delivery;
            const sending = t >= e.uplink_start && !onBoard;
            const failed = late && t >= end;
            // Keep the antenna route visible when idle. Only animate an observed transfer.
            const path = [ship,satellite,relay,shore];
            line(path, "#00182ab0", 4);
            line(path, "#e0f6ff99", 1.7, [6,7]);
            const satWidth = Math.min(width*.235, height*.45);
            if (active) {
                const fan = ctx.createLinearGradient(...satellite,...ship);
                fan.addColorStop(0, "#63efff49");
                fan.addColorStop(1, "#31c6ff00");
                ctx.beginPath();
                ctx.moveTo(...satellite);
                ctx.lineTo(ship[0]-width*.12, ship[1]);
                ctx.lineTo(ship[0]+width*.12, ship[1]);
                ctx.fillStyle = fan;
                ctx.fill();
            }
            if (onBoard) line([ship,satellite], cyan, 2.5);
            if (atRelay) line([satellite,relay], cyan, 2.5);
            if (ashore) line([relay,shore], green, 2.5);
            if (t >= e.access_start && t < e.access_arrival)
                pulse(ship,satellite,(t-e.access_start)/(e.access_arrival-e.access_start),amber);
            if (sending) pulse(ship,satellite,(t-e.uplink_start)/(e.satellite_receipt-e.uplink_start),cyan);
            if (onBoard && !atRelay) pulse(satellite,relay,(t-e.satellite_receipt)/(e.relay_accepted-e.satellite_receipt),cyan);
            if (atRelay && t >= opening && !ashore) pulse(relay,shore,(t-opening)/(e.shore_delivery-opening),green);
            icon("satellite", satellite, satWidth, -.06);
            label("VDE-SAT", sx, satellite[1]-satWidth*.29-size*.85, active ? cyan : white);
            const markers = [
                [ship, "Ship", failed ? coral : t >= e.generated ? cyan : white],
                [relay, "Ground relay", atRelay ? cyan : white],
                [shore, "Shore", ashore ? green : white]
            ];
            for (const [point, title, color] of markers) {
                const [x,y] = point;
                if (color !== white) light(point,color,size*2.35);
                circle(point, size*.92, "#061829c9");
                circle(point, size*.92, color, 1.4);
                circle(point, size*.35, color);
                label(title, x, y+size*1.94, color);
            }
            text(stats[0], active ? (end-t).toFixed(1)+" s" : t < e.schedule_acquired ? "Pending" : "Closed");
            text(stats[1], ashore ? "1 of 1" : "0 of 1");
            if (failed) return "The schedule expired at 120 s. The ship reports an interruption. Neither the satellite nor shore received the reading.";
            if (ashore) return "Shore receives one reading at 110.001 s. The relay held it for more than 13 seconds while it waited for contact.";
            if (t >= e.sat_outcome) return "The ship has confirmation from the satellite. The ground relay is still waiting for its link to shore.";
            if (atRelay) return "The relay accepts the reading at 96.421 s. Its scheduled contact with shore opens at 110 s.";
            if (onBoard) return "The satellite has the reading. The next leg takes two seconds to reach the ground relay.";
            if (sending) return "The data uplink starts at 94.400 s. Watch the satellite receive the reading about 21 milliseconds later.";
            if (t >= e.access_arrival) return "The access request reached the satellite. The salinity reading is still aboard the ship.";
            if (t >= e.access_start) return "The amber pulse is the ship’s request for an uplink. It carries no salinity data.";
            if (t >= e.generated) return late ? "The reading is ready. Less than a second remains for access and transmission."
                : "The gateway submits the reading at 64 s. The ship must first request access.";
            if (active) return late && t >= opening ? "The ground contact is open. The ship has yet to generate its reading."
                : "The ship has acquired the schedule. Its gateway is waiting for the salinity reading.";
            return "The satellite moves overhead. First the ship needs to learn when it can transmit.";
        }
    };
}

function blindTurn(clear) {
    const data = traces.turn;
    const run = clear ? data.runs.Clear : data.runs.Blind;
    const [shutdown, restart] = data.outage_s;
    const recovery = data.runs.Blind.reports[0].find(t => t > restart);
    const freshSample = Math.ceil(recovery);
    const crossing = 183;
    const duration = run.samples.at(-1).t;
    return {
        title:"Blind Turn", subject:"AIS tracking", question:"Two ships seem to meet in the harbour. Where did the first one actually go?",
        choices:["Outage", "Continuous"], measures:["Track error", "Report age"],
        notes:"The first vessel turns north at 100 s. In the outage run its station shuts down at the turn and restarts at 210 s. The second ship continues to send Automatic Identification System (AIS) reports. The shore tracker projects the first ship along its last reported course.",
        method:"Solid tracks follow the prescribed routes. The amber outline marks the shore prediction when it separates from the first ship. Rings mark report arrivals. The map pans north. Distances use local coordinates, with enlarged ships. Each frame uses the latest whole-second sample through 299 s.",
        duration, start:crossing,
        moments:[[0,"Start"], [shutdown,"Turn"], [crossing,"Crossing"], [restart,clear?"Still online":"Restart"],
                 [freshSample-1,clear?"Compare":"Peak error"], [freshSample,clear?"Next sample":"Fresh fix"]],
        guide:[[0,0],[4,60],[7,100],[12,178],[15,183],[18,189],[20,210],[24,269],[26,271],[29,duration]],
        draw(t) {
            const tick = Math.floor(t);
            const [a,b] = run.samples[tick].ships;
            const error = a.predicted && distance(a.true, a.predicted);
            const anchor = Math.min(660,(a.true[1]+b.true[1])/2);
            const scale = Math.min(width/2620, height/1920);
            const xy = ([east,north]) => [width*.47 + (east-1830)*scale, height*.46 + (anchor-north)*scale];
            const ship = xy(a.true), other = xy(b.true);
            const predicted = a.predicted && xy(a.predicted);
            const vesselSize = Math.min(size*3.6, scale*340);
            // Follow both tracks north at a common scale. Fix dots use the
            // latest whole-second position preceding the actual report arrival.
            for (const [i,color] of [cyan,white].entries()) {
                const points = run.samples.slice(0,tick+1).map(s => xy(s.ships[i].true));
                line(points, color+"44", 6);
                line(points, color, 1.8);
                for (const receipt of run.reports[i]) {
                    if (receipt > t) break;
                    const p = points[Math.floor(receipt)];
                    circle(p, size*.16, color);
                    const phase = (t-receipt)/5;
                    if (phase < 1) {
                        ctx.globalAlpha = 1-phase;
                        circle(p, size*(1+3.5*phase), color, 1.7);
                        ctx.globalAlpha = 1;
                    }
                }
            }
            // Separation between the prediction and the first vessel only.
            const ghost = predicted && error*scale > 4;
            if (ghost) {
                const bend = xy(run.samples[shutdown].ships[0].true);
                line([bend,predicted], amber, 2, [7,5]);
                line([ship,predicted], amber+"bb", 1.4, [2,4]);
            }
            for (const [pos, angle, key] of [[ship, t<shutdown ? 0 : -Math.PI/2, "research_vessel"],[other,-Math.PI/2,"ferry"]]) {
                ctx.save();
                ctx.translate(...pos);
                ctx.rotate(angle);
                for (const d of [-1,1]) {
                    const wake = ctx.createLinearGradient(0,0,-vesselSize*1.6,0);
                    wake.addColorStop(0,"#ceffff96");
                    wake.addColorStop(1,"#63ffff00");
                    line([[0,d*vesselSize*.1],[-vesselSize*1.6,d*vesselSize*.4]],wake,vesselSize*.065);
                }
                ctx.restore();
                icon(key,pos,vesselSize,angle);
            }
            const pad = vesselSize*.72;
            if (ship[0]-pad < size*6) label("Turning ship", Math.max(ship[0],size*3.1), ship[1]-size*2, cyan);
            else label("Turning ship", ship[0]-pad, ship[1], cyan, "right");
            label("Crossing ship", other[0]+pad, other[1]+size*.85, white, "left");
            if (ghost) {
                const [x,y] = predicted;
                const r = vesselSize*.62;
                line([[x-r,y-r*.36],[x+r*.5,y-r*.36],[x+r,y],[x+r*.5,y+r*.36],
                      [x-r,y+r*.36],[x-r,y-r*.36]],amber,2.4);
                circle(predicted, r*1.26,amber+"99",1.3);
                const above = tick < crossing+3 && x > other[0]-size*4;
                label("Shore prediction", x, y+(above ? -1 : 1)*(1.26*r+size), amber);
            }
            const bar = 500*scale, bx = width-size*1.8-bar, by = size*2.7;
            line([[bx,by-5],[bx,by],[bx+bar,by],[bx+bar,by-5]], white, 1.5);
            label("500 m", bx+bar/2, by-size, white, "center", .83);
            text(stats[0], error === null ? "—" : (error<1 ? error.toFixed(2) : Math.round(error))+" m");
            text(stats[1], a.age === null ? "—" : a.age.toFixed(1)+" s");
            if (tick === crossing) {
                const gap = distance(a.predicted,b.true).toFixed(1);
                const apart = Math.round(distance(a.true,b.true));
                return `The first ship’s predicted position is ${gap} m from the second ship. The ships themselves are ${apart} m apart.`;
            }
            if (t < run.reports[0][0]) return "The ships are moving. Shore has yet to receive a position report from the turning ship.";
            if (tick < shutdown) return "The first ship is heading east. Each new position report updates the shore tracker.";
            if (clear) return tick === shutdown ? "The first ship turns north. Its next report reaches shore just after the turn."
                : "Shore follows the turn. Its predicted position stays within a metre of the ship at the sampled times.";
            if (tick >= freshSample) return "A fresh report reached shore at 270.158 s. The next tracker sample puts the ship back on its northern course.";
            if (t >= recovery) return "The first new report has arrived. The next whole-second sample will show the correction.";
            if (tick >= restart) return "The station is back on. Shore still has only the old course until a fresh report arrives.";
            if (tick > crossing) return "The crossing ship continues north. The stale prediction keeps moving east, farther from the real ship.";
            return "The first ship has turned north with its radio off. Shore keeps extending the last reported course to the east.";
        }
    };
}

function lightCurtain(narrow) {
    const data = traces.beam;
    const run = data.runs.find(r => r.id === (narrow ? "Narrow" : "Wide"));
    const track = data.transmitter_track.map(p => [p.time_s,p.x_m,p.z_m]);
    const logger = data.receiver;
    const angle = run.beam_half_angle_deg * Math.PI/180;
    return {
        title:"Light Curtain", subject:"Underwater optics", question:"Which beam catches more readings as the vehicle rises and backs away?",
        choices:["25° wide", "8° narrow"], measures:["Delivered", "Range"],
        notes:"The vehicle points its 1 W lamp horizontally throughout the dive. Only the beam half-angle changes. The wide beam covers more depths. The narrow beam concentrates the light and reaches farther when the vehicle is level with the logger.",
        method:"The cone shows direction and angle. Its brightness is illustrative. The dots below show the actual packet outcomes at the logger. Filled circles mark deliveries, crosses mark misses and grey dots mark future sends. A pulse remains visible briefly after each event.",
        duration:data.duration_s, start:3.72,
        moments:[[0,"Start"],[2.6,"Ascent"],[5,"Level"],[10,"Top"],[15,"Retreat"],[19.6,"Far end"]],
        guide:[[0,0],[6,4],[9,6],[13,10],[18,15],[24,19.5],[27,21]],
        draw(t) {
            const scale = Math.min(width/62,height/39);
            const x = interpolate(track,t), z = interpolate(track,t,0,2);
            const toXY = (x,z) => [width*.53 + (x+22.5)*scale, height*.45-(z+30)*scale];
            const [sx,sy] = toXY(x,z);
            const [rx,ry] = toXY(logger.x_m,logger.z_m);
            const lamp = [sx,sy], sink = [rx,ry];
            const r = Math.min(size*1.2,scale*1.65);
            const recent = run.packets.filter(p => p.send_time_s <= t);
            const packet = recent.at(-1);
            const delivered = p => p.receive_time_s !== null && p.receive_time_s <= t;
            const hits = recent.filter(delivered).length;
            const age = packet ? t-packet.send_time_s : Infinity;
            const flash = Math.max(0,1-age*2);
            const depthX = Math.max(size*2.7,toXY(-45,0)[0]-size*5);
            for (const depth of [18,30,42]) {
                const y = toXY(0,-depth)[1];
                line([[depthX+size*.7,y],[rx+size,y]], "#caedff66", 1, [4,6]);
                if (depth !== 30 || x > -38) label(depth+" m",depthX,y,white,"right",.84);
            }
            line(track.map(p=>toXY(p[1],p[2])), "#d7faff8a", 1.5, [3,6]);
            // Equal x and z scales preserve the beam half-angle.
            const distanceX = width-sx, spread = Math.tan(angle)*distanceX;
            const beam = ctx.createLinearGradient(sx,sy,width,sy);
            beam.addColorStop(0,"#c1fff9ef");
            beam.addColorStop(.38, narrow ? "#3dffb687" : "#38feb755");
            beam.addColorStop(1,"#00acff00");
            ctx.save();
            ctx.globalCompositeOperation="lighter";
            ctx.beginPath();
            ctx.moveTo(sx,sy);
            ctx.lineTo(width,sy-spread);
            ctx.lineTo(width,sy+spread);
            ctx.fillStyle=beam;
            ctx.fill();
            line([[width,sy-spread],lamp,[width,sy+spread]],beam,2);
            for (let i=0; i<10; i++) {
                const dy = (i/4.5-1)*spread;
                line([lamp,[width,sy+dy]],"#98ffe611",1.3);
            }
            ctx.restore();
            const vehicleLength = r*5.6;
            icon("auv",[sx-vehicleLength*.47,sy],vehicleLength);
            light(lamp,green,r*(1.9+flash));
            circle(lamp,r*.18,white);
            const above = sy>height*.26;
            label("Surveyor",sx-vehicleLength*.55,sy+(above?-1:1)*size*1.9,white);
            // The receiver faces left. Its chain is scenery, not part of the link.
            line([[rx,ry],[rx,height]],"#132d3d",4);
            line([[rx,ry],[rx,height]],"#ffc78780",1,[4,5]);
            ctx.fillStyle="#ec9135";
            ctx.fillRect(rx-r*.43,ry-r*1.07,r*.86,r*2.14);
            for (const sign of [-1,1]) {
                ctx.fillStyle="#93acbc";
                ctx.fillRect(rx-r*.57,ry+sign*r*.95-r*.18,r*1.14,r*.36);
            }
            circle(sink,r*.74,"#0c2235");
            circle(sink,r*.61,"#c2e4ed",1.5);
            const lit = packet && delivered(packet) && flash;
            if (lit) light(sink,green,r*(2+flash));
            circle(sink,r*.3,lit ? white : "#7ba2a4");
            label("Logger",rx,ry-size*2.2,white);
            const step = Math.min(width/26,size*1.85);
            for (const p of run.packets) {
                const px = width/2 + (p.sequence-10)*step, py = height-size*1.22;
                const d = step*.18;
                if (delivered(p)) circle([px,py],d,green);
                else if (t > p.send_time_s && p.receive_time_s === null) {
                    line([[px-d,py-d],[px+d,py+d]],coral,2);
                    line([[px-d,py+d],[px+d,py-d]],coral,2);
                } else circle([px,py],d,"#ccdeef94",1.4);
                if (p === packet) circle([px,py],step*.41,white,1.2);
            }
            text(stats[0], hits+" of "+recent.length);
            text(stats[1], Math.hypot(x-logger.x_m,z-logger.z_m).toFixed(1)+" m");
            if (t >= 20.51) return `The logger received ${hits} of ${run.sent} readings. At 45 m the last packet fell short with either beam.`;
            if (t >= 17.51) return narrow ? "The narrow beam still delivers at this range. Switch to 25° to see which packets disappear."
                : "The logger is inside the cone, but too little light reaches it. Try the narrow beam at the same instant.";
            if (t >= 15) return "Now the vehicle backs away at the logger’s depth. The lamp points straight at the receiver.";
            if (t >= 9) return "The vehicle reverses its climb and descends. Watch the logger re-enter the cone.";
            if (t >= 4.5 && t < 5.6) return "The vehicle crosses the logger’s depth. Both beams can deliver here.";
            return narrow ? "The concentrated beam sweeps a small part of the water column. Each cross marks a missing reading."
                : "The vehicle climbs with its lamp pointing horizontally. Each filled dot is a reading delivered to the logger.";
        }
    };
}

function paint() {
    if (!scene || !width) return;
    ctx.clearRect(0,0,width,height);
    const caption = scene.draw(time);
    text($("#caption"), caption);
    canvas.setAttribute("aria-label", scene.title+". "+caption+" "+
        scene.measures.map((m,i) => m+" "+stats[i].textContent).join(". "));
    slider.value = time;
    const precise = time.toFixed(name==="pass" ? 3 : 2);
    const clock = (name==="turn" ? Math.floor(time) : precise)+" s";
    text($("#clock"), clock);
    slider.setAttribute("aria-valuetext", clock);
    $("#track").style.setProperty("--progress", (time/scene.duration*100)+"%");
    const current = scene.moments.findLastIndex(([t]) => t<=time);
    [...$("#cues").children].forEach((b,i) => {
        if (current===i) b.setAttribute("aria-current","step");
        else b.removeAttribute("aria-current");
    });
}
function resize() {
    const rect = canvas.getBoundingClientRect();
    const pixelRatio = Math.min(devicePixelRatio, 2.5);
    width = rect.width;
    height = rect.height;
    canvas.width = width*pixelRatio;
    canvas.height = height*pixelRatio;
    ctx.setTransform(pixelRatio,0,0,pixelRatio,0,0);
    size = Math.min(26,Math.max(11,width*.019));
    paint();
}
function pause() {
    playing = false;
    cancelAnimationFrame(previousFrame);
    $("#play").setAttribute("aria-label", "Play");
    $("#playIcon").setAttribute("d","M6 4 20 12 6 20Z");
}
function seek(t) {
    pause();
    time = Math.min(scene.duration, Math.max(0,t));
    paint();
}
function toggle() {
    if (playing) return pause();
    if (time >= scene.duration) time = 0;
    playing = true;
    $("#play").setAttribute("aria-label","Pause");
    $("#playIcon").setAttribute("d","M6 5H10V19H6Z M14 5H18V19H14Z");
    let last = performance.now();
    function frame(now) {
        const elapsed = Math.min(.25, Math.max(0,(now-last)/1000));
        last=now;
        const speed = parseFloat($("#speed").value);
        const guidedTime = interpolate(scene.guide,time,1,0);
        time = speed ? Math.min(scene.duration,time+elapsed*speed) : interpolate(scene.guide,guidedTime+elapsed);
        paint();
        if (time >= scene.duration) pause();
        else previousFrame = requestAnimationFrame(frame);
    }
    previousFrame = requestAnimationFrame(frame);
}
function show(index, keepTime) {
    pause();
    const scenes = {pass:lastLight, turn:blindTurn, beam:lightCurtain};
    const hash = location.hash.slice(1);
    name = Object.hasOwn(scenes,hash) ? hash : "pass";
    scene = scenes[name](index);
    if (!keepTime) time = scene.start;
    document.body.dataset.scene = name;
    document.title = scene.title+" · Night Watch · ARDORA";
    $("#vista").style.backgroundImage = `url("${art[name]}")`;
    document.querySelectorAll("nav a").forEach(a => {
        if (a.hash==="#"+name) a.setAttribute("aria-current","page");
        else a.removeAttribute("aria-current");
    });
    for (const id of ["subject","question","notes","method"]) text($("#"+id),scene[id]);
    text($("h1"),scene.title);
    choices.forEach((button,i) => {
        text(button,scene.choices[i]);
        button.setAttribute("aria-pressed", i===index);
        text(stats[i].previousElementSibling,scene.measures[i]);
    });
    slider.max=scene.duration;
    text($("#duration"),scene.duration+" s");
    $("#ticks").replaceChildren();
    $("#cues").replaceChildren();
    for (const [t,title] of scene.moments) {
        const button = document.createElement("button");
        button.className = "cue";
        const mark = document.createElement("small");
        mark.textContent = Number(t.toFixed(3))+" s";
        button.append(mark, title);
        button.onclick = () => seek(t);
        $("#cues").append(button);
        const tick = document.createElement("i");
        tick.style.left = (t/scene.duration*100)+"%";
        $("#ticks").append(tick);
    }
    resize();
}

$("#play").onclick = toggle;
$("#restart").onclick = () => seek(0);
slider.oninput = () => seek(slider.valueAsNumber);
choices.forEach((button,i) => button.onclick = () => show(i,true));
$("#help").onclick = () => { pause(); $("dialog").showModal(); };
if (!document.fullscreenEnabled) $("#full").remove();
else $("#full").onclick = () => document.fullscreenElement ? document.exitFullscreen() : document.documentElement.requestFullscreen();
document.addEventListener("keydown", event => {
    if ($("dialog").open || event.altKey || event.metaKey || event.ctrlKey || event.target.matches("input,select")) return;
    if (event.code==="Space" && !event.target.matches("button,a")) toggle();
    else if (event.key==="Home") seek(0);
    else if (event.key==="End") seek(scene.duration);
    else if (event.key==="ArrowLeft") seek(scene.moments.findLast(([t]) => t<time)?.[0] ?? 0);
    else if (event.key==="ArrowRight") seek(scene.moments.find(([t]) => t>time)?.[0] ?? scene.duration);
    else return;
    event.preventDefault();
});
document.addEventListener("visibilitychange", () => {if (document.hidden) pause();});
window.addEventListener("hashchange", () => show(0,false));
if (window.parent !== window) {
    document.documentElement.classList.add("embedded");
    new ResizeObserver(() => {
        if (!document.fullscreenElement)
            parent.postMessage({nightWatchHeight:Math.ceil(document.body.getBoundingClientRect().height)}, "*");
    }).observe(document.body);
}
new ResizeObserver(resize).observe(canvas);
for (const key of ["satellite","research_vessel","ferry","auv"]) {
    images[key] = new Image();
    images[key].onload = paint;
    images[key].src = art[key];
}
show(0,false);
