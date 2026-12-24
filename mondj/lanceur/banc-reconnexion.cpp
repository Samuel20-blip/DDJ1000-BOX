#include <cstdio>
#include "/home/claude/ddj1000-box/src/controllers/midi/mondjrekordboxlink.h"
using L=mondj::RekordboxLink;L l;std::array<uint8_t,8>h{1,2,3,4,5,6,7,8};
void f(const L::Bytes&m,int t){for(auto&r:l.feed(m.data(),m.size(),t,h)){for(size_t i=0;i<r.size();i++)printf(i?" %02x":"%02x",r[i]);puts("");}}
int main(){auto a=L::message(0x11,{});f(a,0);f(a,300);f(a,600);L::Bytes g;L::Bytes A(h.begin(),h.end()),E{9,8,7,6,5,4,3,2};auto s=L::u32(0x09080706u^0x680131FBu);L::add(&g,3,L::spread(E));L::add(&g,4,L::spread(L::u32(L::hash(A,s))));f(L::message(0x13,g),700);f(L::message(0x15,{}),800);fprintf(stderr,"relie %d\n",l.takeConnected());
 // n'importe quoi : aucun plantage
 unsigned x=1;for(int k=0;k<200000;k++){L::Bytes b=L::header();int n=x%40;for(int i=0;i<n;i++){x=x*1103515245+12345;b.push_back((x>>16)&127);}if(n&&k%2)b[9]=0x11+(k%5);b.push_back(0xF7);l.feed(b.data(),b.size(),1000+k,h);}}
