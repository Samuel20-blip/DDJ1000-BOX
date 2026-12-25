#include <cstdio>
#include <cstdlib>
#ifdef AV
#include "avant.h"
#else
#include "/home/claude/ddj1000-box/src/effects/backends/builtin/mondjbeatfxdsp.h"
#endif
#include <vector>
// in out mode beats level on off bs gain fade beats2 tchg
int main(int c,char**a){const int sr=44100,B=512;FILE*f=fopen(a[1],"rb");std::vector<float>k(60*sr*2);size_t n=fread(k.data(),4,k.size(),f)/2;fclose(f);
 int mode=atoi(a[3]);double be=atof(a[4]),L=atof(a[5]),on=atof(a[6]),off=atof(a[7]),bs=atof(a[8]),be2=c>11?atof(a[11]):be,tc=c>12?atof(a[12]):1e9;
 mondjfx::BeatFx fx;fx.init(96000);fx.setSampleRate(sr);
#ifndef AV
 if(c>10){fx.m_biteGain=atof(a[9]);fx.m_biteFade=atof(a[10]);}if(c>14){fx.m_spiralLong=atof(a[13]);fx.m_biteBeats=atof(a[14]);}if(c>17){fx.m_spiralLevel=atof(a[15]);fx.m_spiralHold=atof(a[16]);fx.m_spiralFall=atof(a[17]);}
#endif
 std::vector<float>y(2*B);FILE*o=fopen(a[2],"wb");for(size_t p=0;p+B<=n;p+=B){double t=p/(double)sr/bs;fx.process(&k[2*p],y.data(),B,mode,t>=tc?be2:be,L,bs,t,t>=on&&t<off);fwrite(y.data(),4,2*B,o);}fclose(o);}
