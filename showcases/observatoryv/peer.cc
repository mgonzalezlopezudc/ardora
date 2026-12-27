// Standalone strict interchange endpoint; see PEER.md.
#include "ardora/applications/observatoryv/Routing.h"
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

int main() {
    std::cout << std::setprecision(17);
    std::string line;
    while (std::getline(std::cin,line)) {
        std::istringstream in(line);
        char kind; in >> kind;
        if (!in) return 1;
        if (kind == 'I' || kind == 'D') {
            int site, vehicle; double offered, collected;
            if (!(in >> site >> vehicle >> offered >> collected) || site < 1 || site > obv::sites || vehicle < 1 || vehicle > 16 || !std::isfinite(offered) || !std::isfinite(collected) || offered < 0 || collected < offered || collected >= 1200) return 1;
            std::string extra; if (in >> extra) return 1;
            std::array<obv::Sensor,obv::sites> sensors{};
            sensors[site-1].energy=1;
            sensors[site-1].queue.push_back({site-1,0,false});
            std::vector<obv::Link> links{{site-1,vehicle-1,0,0,0,0,0,0}};
            std::vector<obv::Outcome> outcomes{{true,collected-offered,.001}};
            if (kind == 'D') { links.push_back({site-1,vehicle%16,0,0,0,0,0,0}); outcomes.push_back({true,collected-offered+.01,.001}); }
            int count=0, identity=-1;
            obv::Service service;
            service.finish(links,outcomes,sensors,false,0,[&](obv::Report r) { ++count; identity=r.site+1; });
            if (count != 1 || identity != site || !sensors[site-1].queue.empty()) return 1;
            std::cout << kind << ' ' << identity << ' ' << vehicle << ' ' << service.latency << ' ' << service.receipts << ' ' << service.duplicates << ' ' << service.spent << '\n';
        }
        else if (kind == 'B') {
            std::string tx, rx; double epoch, frequency, delay;
            if (!(in >> tx >> rx >> epoch >> frequency >> delay)) return 1;
            std::string extra; if (in >> extra) return 1;
            auto valid=[](const std::string& s) { return s=="relay" || s=="source" || s=="sink"; };
            if (!valid(tx) || !valid(rx) || tx==rx || !std::isfinite(epoch) || epoch!=0 || !std::isfinite(frequency) || (frequency!=9440 && frequency!=11520 && frequency!=13600) || !std::isfinite(delay) || delay<=0 || delay>=1) return 1;
            std::cout << "B " << tx << ' ' << rx << ' ' << epoch << ' ' << frequency << ' ' << epoch+delay << '\n';
        }
        else return 1;
    }
    return std::cin.bad() ? 1 : 0;
}
