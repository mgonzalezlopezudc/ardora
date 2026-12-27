// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "Environment.h"
#include "ardora/applications/observatoryfleet/FleetEnvironment.h"

namespace obvi {
using inet::fleet::draw;
enum Medium { Idle, Acoustic, Optical, Magnetic, Offline };
struct Contact {
    double x,y,depth;
    int target;
};
inline Contact inspection(int sector, int t) {
    // One serpentine pass over all 64 nodes. The sampling grid is in metres.
    int k = (t + 13*sector) % 64;
    int row = k/8, col = (row%2 ? 7-k%8 : k%8);
    return {300.*(sector%8) + 32*col - 112, 300.*(sector/8) + 32*row - 112,
            48.,64*sector+8*row+col};
}
struct Transfer {
    Medium medium = Idle;
    double energy = 0;
    bool success = false;
    bool triedOptical = false, triedMagnetic = false;
    double failedCost() const {
        return (triedOptical && medium != Optical ? .00025 : 0.) +
               (triedMagnetic && medium != Magnetic ? .00055 : 0.);
    }
};

inline Transfer send(const Environment& env, int seed, int tick, int site,
                     const Contact& v, bool adaptive, int& credits) {
    double x = 300*(site/64%8) + 32*(site%8)-112;
    double y = 300*(site/512) + 32*(site/8%8)-112;
    double r = std::hypot(x-v.x,y-v.y);
    double z = 50-v.depth;
    double d = std::hypot(r,z);
    double noise = env.noise(site);
    double overhead = 0;
    bool light = false, coil = false;
    if (adaptive && d <= 48) {
        double pointing = draw(seed,201,site,tick);
        double extinction = .025 + .04*noise;
        if (pointing < .85 && std::exp(-extinction*d) > .10) {
            light = true;
            overhead += .00025;
            if (draw(seed,202,site,tick) > .08*noise)
                return {Optical,overhead,true,true,false};
        }
        // A near-field coil only reaches the instrument directly under the vehicle.
        if (d <= 3) {
            double ratio = 2./std::hypot(d,.1);
            double coupling = std::pow(ratio,6)*std::exp(-.1*d);
            coil = true;
            overhead += .00055;
            if (draw(seed,203,site,tick) < std::min(.99,coupling))
                return {Magnetic,overhead,true,light,coil};
        }
    }
    if (credits <= 0)
        return {Idle,overhead,false,light,coil};
    --credits;
    double snr = env.gain(site,r,z)/(noise * 4e-6);
    double p = std::clamp(snr/(snr+1.),0.,.995);
    return {Acoustic,overhead + .001 + .002*env.delay(site,r,z),
            draw(seed,204,site,tick) < p,light,coil};
}
} // namespace obvi
