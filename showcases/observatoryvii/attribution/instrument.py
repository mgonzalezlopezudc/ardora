#!/usr/bin/env python3
"""Build a trace-only copy of VI; never modify its model sources."""
from pathlib import Path
import sys

ROOT=Path(__file__).resolve().parents[3]
out=Path(sys.argv[1]); overlay=out/'ardora/applications/observatoryvi'; overlay.mkdir(parents=True,exist_ok=True)
def replace(s,old,new):
    if s.count(old)!=1: raise ValueError(f'expected one occurrence: {old}')
    return s.replace(old,new)
back=(ROOT/'src/ardora/applications/observatoryvi/Backhaul.h').read_text()
back=replace(back,'#include <vector>','#include <vector>\n#include <functional>')
back=replace(back,'struct Bundle { int site, tick; bool hot; };','struct Bundle { int site, tick; bool hot; };\ninline std::function<void(const char *, Bundle, int)> traceBundle;')
back=replace(back,'            ++expired;\n            return;','            ++expired;\n            if (traceBundle) traceBundle("stale_offer", b, nextTick);\n            return;')
back=replace(back,'            ++dropped;\n            return;','            ++dropped;\n            if (traceBundle) traceBundle("capacity_drop", b, nextTick);\n            return;')
back=replace(back,'        queue.push_back(b);','        queue.push_back(b);\n        if (traceBundle) traceBundle("submit", b, nextTick);')
back=replace(back,'                it = queue.erase(it);','                if (traceBundle) traceBundle("expiry", *it, tick);\n                it = queue.erase(it);')
back=replace(back,'            delivered.push_back(queue.front());','            if (traceBundle) traceBundle("delivery", queue.front(), tick);\n            delivered.push_back(queue.front());')
(overlay/'Backhaul.h').write_text(back)
(overlay/'Shore.h').write_text((ROOT/'src/ardora/applications/observatoryvi/Shore.h').read_text())
s=(ROOT/'showcases/observatoryvi/study.cc').read_text()
s=replace(s,'    Environment sea(seed);','''    auto trace = create("lifecycle.csv");
    trace << "event_id,kind,tick,site,sample_id,packet_id,bundle_id,energy_j,running,period,failed,queued,can_sample,can_transmit,medium,success,credits\\n";
    int tracked[2048][18];
    for (auto& site : tracked) for (auto& stamp : site) stamp = -1;
    auto sampleId = [&](int site, int sample) {
        return std::to_string(seed)+":"+std::to_string(site)+":"+std::to_string(sample);
    };
    auto isTracked = [&](int site, int sample) { return sample >= 0 && tracked[site][sample%18] == sample; };
    traceBundle = [&](const char *kind, Bundle b, int tick) {
        if (isTracked(b.site,b.tick)) {
            auto id = sampleId(b.site,b.tick);
            trace << seed << ':' << b.tick/72 << ',' << kind << ',' << tick << ',' << b.site << ',' << id << ",," << id << ",,,,,,,,,,\\n";
        }
    };
    Environment sea(seed);''')
s=replace(s,'                bool failed = sea.failed(i);','''                bool failed = sea.failed(i);
                int phase = t-sea.onset;
                bool patch = phase >= 0 && phase < 3 && i/64 == sea.sector &&
                    i/8%8 >= 2 && i/8%8 <= 5 && i%8 >= 1+phase && i%8 <= 4+phase;
                if (patch)
                    trace << seed << ':' << t/72 << ",decision," << t << ',' << i << ",,,,"
                          << battery.joules << ',' << battery.running << ',' << duty.period << ',' << failed << ','
                          << s.queued << ',' << battery.canSpend(sampleJ) << ',' << battery.canSpend(transmitReserveJ)
                          << ",,," << credits << '\\n';''')
s=replace(s,'                    s.pending = {i,t,sea.temperature(i) >= 17};','''                    if (patch) {
                        tracked[i][t%18] = t;
                        auto id = sampleId(i,t);
                        trace << seed << ':' << t/72 << ",sample," << t << ',' << i << ',' << id << ",,,,,,,,,,,,\\n";
                    }
                    s.pending = {i,t,sea.temperature(i) >= 17};''')
s=replace(s,'                if (!failed && s.queued && battery.canSpend(transmitReserveJ)) {',"""                if (s.queued && isTracked(i,s.pending.tick)) {
                    auto id = sampleId(i,s.pending.tick);
                    trace << seed << ':' << s.pending.tick/72 << ",pending," << t << ',' << i << ',' << id << ",,,"
                          << battery.joules << ',' << battery.running << ',' << duty.period << ',' << failed << ",1,"
                          << battery.canSpend(sampleJ) << ',' << battery.canSpend(transmitReserveJ) << ",,," << credits << '\\n';
                }
                if (!failed && s.queued && battery.canSpend(transmitReserveJ)) {""")
s=replace(s,'                    auto tx = send(sea,seed,t,i,v,policy == 2,credits);','''                    auto tx = send(sea,seed,t,i,v,policy == 2,credits);
                    if (isTracked(i,s.pending.tick)) {
                        auto id = sampleId(i,s.pending.tick);
                        trace << seed << ':' << s.pending.tick/72 << ",transmit," << t << ',' << i << ',' << id << ','
                              << id << ':' << t << ",," << tx.energy << ",,,,,,," << tx.medium << ',' << tx.success << ',' << credits << '\\n';
                    }''')
s=replace(s,'                    ++lost;\n                    s.queued = false;','''                    ++lost;
                    if (isTracked(i,s.pending.tick)) {
                        auto id = sampleId(i,s.pending.tick);
                        trace << seed << ':' << s.pending.tick/72 << ",local_expiry," << t << ',' << i << ',' << id << ",,,,,,,,,,,,\\n";
                    }
                    s.queued = false;''')
(out/'study.cc').write_text(s)
