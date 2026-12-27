#include "ardora/applications/observatoryv/Channel.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

int main() {
    using namespace obv;
    const std::vector<Link> one{{1,1,0,0,100,0,0,0}};
    for (int mac=0; mac<3; ++mac) {
        auto a=transmit(one,mac,42,0), b=transmit(one,mac,42,0);
        assert(a.size()==1 && a[0].delivered==b[0].delivered && a[0].delay==b[0].delay && a[0].joules==b[0].joules);
        assert(a[0].delay>0 && a[0].delay<1200 && a[0].joules>0 && a[0].joules<0.01);
    }
    auto near=one, far=one, moving=one;
    far[0].rx=900; moving[0].vx=2;
    double en=0,ef=0,dm=0,ds=0; int dn=0,df=0;
    for(int seed=0;seed<1000;++seed) {
        auto n=transmit(near,0,seed,0)[0], f=transmit(far,0,seed,0)[0], m=transmit(moving,0,seed,0)[0];
        dn+=n.delivered; df+=f.delivered; en+=n.joules; ef+=f.joules; dm+=m.delay; ds+=n.delay;
    }
    assert(dn>df && ef>en && dm>ds);
    assert(transmit(one,0,1,0)[0].delay != transmit(one,0,1,10)[0].delay);
    bool caught=false; try { transmit(one,3,1,0); } catch(const std::invalid_argument&) { caught=true; } assert(caught);
    caught=false; auto invalid=one; invalid[0].x=std::numeric_limits<double>::quiet_NaN();
    try { transmit(invalid,0,1,0); } catch(const std::invalid_argument&) { caught=true; } assert(caught);
    // Repeat the same load for every profile; report per-site fairness over 100 windows.
    std::vector<Link> load;
    for(int i=0;i<64;++i) load.push_back({i,i%4,double((i%8)*40),double((i/8)*40),150,150,0.2,0});
    for(int mac=0;mac<3;++mac) {
        int count=0; double latency=0,energy=0,sum=0,squares=0; std::vector<int> per(load.size());
        for(int tick=0;tick<100;++tick) {
            auto r=transmit(load,mac,123,tick);
            for(size_t i=0;i<r.size();++i) { count+=r[i].delivered; per[i]+=r[i].delivered; if(r[i].delivered) latency+=r[i].delay; energy+=r[i].joules; }
        }
        for(int x:per) {sum+=x; squares+=x*x;}
        assert(count>0 && energy>0);
        std::cout << "mac=" << mac << " delivered=" << count << "/6400 throughput_Bps=" << count*32.0/120000.0 << " latency_s=" << latency/count << " fairness=" << sum*sum/(per.size()*squares) << " joules_per_attempt=" << energy/6400 << '\n';
    }
    // Input order must not alter identities or outcomes; offset moves the same packet later.
    std::vector<Link> ordered{{1,2,0,0,100,0,0,0},{3,4,300,0,400,0,0,0}};
    auto forward=transmit(ordered,0,77,2);
    std::swap(ordered[0],ordered[1]);
    auto reverse=transmit(ordered,0,77,2);
    for(int i=0;i<2;++i) {
        assert(forward[i].delivered==reverse[1-i].delivered);
        assert(forward[i].delay==reverse[1-i].delay);
        assert(forward[i].joules==reverse[1-i].joules);
    }
    auto shifted=one; shifted[0].offset=110;
    assert(transmit(shifted,0,8,1)[0].delay > transmit(one,0,8,1)[0].delay+109);
    shifted[0].offset=1200;
    assert(!transmit(shifted,0,8,1)[0].delivered);
    // Added concurrent contenders must reduce delivery over many identical seeds.
    std::vector<Link> crowd;
    for(int i=0;i<256;++i) crowd.push_back({i,i,0,0,100,0,0,0});
    int lone=0, busy=0;
    for(int seed=0;seed<200;++seed) { lone+=transmit({crowd[0]},0,seed,0)[0].delivered; busy+=transmit(crowd,0,seed,0)[0].delivered; }
    assert(busy<lone);
}
