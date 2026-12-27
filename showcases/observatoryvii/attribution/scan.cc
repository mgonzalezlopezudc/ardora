// SPDX-License-Identifier: LGPL-3.0-or-later
// Count only archived patch receipts; input identities are checked by shore.py.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    std::array<int,365> onset{}, sector{}, counts{};
    std::ifstream events(argv[1]); int day, t, s; char c1,c2; int n=0;
    while (events >> day >> c1 >> t >> c2 >> s) {
        if (day < 0 || day >= 365 || c1 != ',' || c2 != ',') return 1;
        onset[day]=t; sector[day]=s; ++n;
    }
    if(n!=365) return 1;
    FILE *f=std::fopen(argv[2],"rb"); if (!f) return 1;
    std::array<char,1<<20> buffer{}; std::array<int,3> values{}; int field=0, value=0; size_t len;
    while ((len=std::fread(buffer.data(),1,buffer.size(),f))) for (size_t i=0;i<len;++i) {
        char c=buffer[i];
        if(c>='0'&&c<='9') {
            if(value>2628) return 1;
            value=value*10+c-'0';
        }
        else if(c==',' || c=='\n') {
            if(field>=3) return 1;
            values[field++]=value; value=0;
            if(c=='\n') {
                if(field!=3) return 1;
                int site=values[1], sample=values[2], d=sample/72;
                if(d<0||d>=365||site<0||site>=2048) return 1;
                int phase=sample-onset[d], x=site%8, y=site/8%8;
                if(site/64==sector[d] && phase>=0 && phase<3 && y>=2 && y<=5 && x>=1+phase && x<=4+phase) ++counts[d];
                field=0;
            }
        } else return 1;
    }
    if(std::ferror(f)||field!=0) return 1;
    std::fclose(f);
    for(int count:counts) std::cout << count << '\n';
}
