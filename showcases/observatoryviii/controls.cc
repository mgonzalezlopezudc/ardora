// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/observatoryviii/Service.h"
#include "ardora/applications/observatoryviii/Field.h"
#include <iostream>

using namespace obviii;
void require(bool ok, const char *why) {
    if (!ok) throw std::logic_error(why);
}

int main() {
    for (int i=0; i<5; ++i) {
        Service s;
        auto k = static_cast<Traffic>(i);
        s.submit({1,0,i<=2,k});
        s.age(minutes[i]);
        require(s.size==1, "deadline inclusive");
        s.age(minutes[i]+1);
        require(s.size==0 && s.expired[k]==1, "missed expiry");
        s.submit({1,0,i<=2,k});
        require(!s.size && s.duplicates==1,"late duplicate");
        s.verify();
    }
    Service out;
    out.submit({0,0,true,Emergency});
    out.submit({1,0,false,Routine});
    int received = 0;
    out.forward(0,0,true,false,120,[&](Reading,int,int){++received;});
    require(!received && out.expired[0]==1 && out.size==1,"failed backup delivered");
    out.forward(1,80,false,true,120,[&](Reading r,int when,int path) {
        require(r.site==1 && when==25 && path==1,"store and forward");
        ++received;
    });
    require(received==1 && !out.size,"reconnection");
    out.verify();

    Service rescue;
    for (int i=0; i<6; ++i) rescue.submit({i,0,true,Emergency});
    rescue.submit({6,0,false,History});
    rescue.forward(0,0,true,true,120,[](Reading r,int when,int path) {
        require(when==5 && path==3 && r.site<4,"distress capacity");
    });
    require(rescue.rescue==4 && rescue.expired[0]==2 && rescue.size==1,"distress eligibility");
    rescue.verify();

    Service full;
    for (int t=0; t<4; ++t)
        for (int i=0; i<2048; ++i) full.submit({i,t,false,History});
    full.submit({0,4,true,Emergency});
    full.submit({1,4,false,History});
    require(full.size==Service::limit && full.dropped[History]==2 &&
            full.select(false)==Emergency,"priority admission");
    full.verify();
    Service flood;
    for (int i=0; i<30; ++i) flood.submit({i,0,true,Anomaly});
    flood.submit({100,0,false,History});
    int n = 0;
    flood.forward(0,90,false,false,120,[&](Reading r,int,int) {
        ++n;
        require((n==16)==(r.traffic==History),"reserved service");
    });
    require(n==31,"flood accounting");
    flood.verify();
    Service final;
    final.submit({0,0,true,Emergency});
    final.forward(0,0,true,true,5,[](Reading,int,int) {require(false,"exclusive horizon");});
    require(final.size==1,"horizon retention");

    for (auto shape : {"normal","thin","ragged","front","dual","quiet"}) {
        Field field(899,shape);
        for (int p=-1; p<=3; ++p) {
            int cells = 0;
            for (int i=0; i<2048; ++i) cells+=field.inside(i,field.sea.onset+p);
            int expected = field.kind=="thin" ? 2 : field.kind=="front" ? 8 :
                           field.kind=="ragged" ? 11 : field.events()*16;
            require(cells==(p>=0 && p<3 ? expected : 0),"field shape");
        }
    }
    std::cout << "Deadline, queue, outage, horizon and footprint controls passed\n";
}
