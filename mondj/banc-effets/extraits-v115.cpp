#include "effects/backends/builtin/mondjbeatfxdsp.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
// in out beat bs M p t0 t1 : knob 0->1 de t0 a t1 (temps) ; M=0 : actuel
int main(int c,char**a){const int sr=44100,B=512;FILE*f=fopen(a[1],"rb");std::vector<float>k(60*sr*2),y(2*B);size_t n=fread(k.data(),4,k.size(),f)/2;fclose(f);double be=atof(a[3]),bs=atof(a[4]),M=atof(a[5]),p=atof(a[6]),t0=atof(a[7]),t1=atof(a[8]);
mondjfx::BeatFx fx;fx.init(96000);fx.setSampleRate(sr);FILE*o=fopen(a[2],"wb");for(size_t q=0;q+B<=n;q+=B){double t=q/(double)sr/bs,kn=std::clamp((t-t0)/(t1-t0),0.,1.);double L=M>0?M*pow(kn,p):kn;fx.process(&k[2*q],y.data(),B,2,be,L,bs,t,t>=t0-.03);fwrite(y.data(),4,2*B,o);}fclose(o);}
