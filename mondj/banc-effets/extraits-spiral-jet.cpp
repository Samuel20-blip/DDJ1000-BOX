// extraits : exactement le chemin de Mixxx (prepare a 96000, joue a 44100, blocs de 512)
#include <cstdio>
#include <cstdlib>
#include "/home/claude/ddj1000-box/src/effects/backends/builtin/mondjbeatfxdsp.h"
int main(int c,char**a){ // sortie mode beats level debutTemps onTemps finMusique total [beats2 tempsChangement]
 const int sr=44100,B=512;const double bs=60./124,off=.06;std::vector<float>k;{FILE*f=fopen("party.raw","rb");k.resize(150*sr*2);size_t n=fread(k.data(),4,k.size(),f);k.resize(n);fclose(f);}
 int mode=atoi(a[2]);double be=atof(a[3]),L=atof(a[4]),d0=atof(a[5]),on=atof(a[6]),fin=atof(a[7]),tot=atof(a[8]);double be2=c>9?atof(a[9]):be,tb=c>10?atof(a[10]):1e9;
 mondjfx::BeatFx fx;fx.init(96000);fx.setSampleRate(sr);std::vector<float>x(2*B),y(2*B);FILE*o=fopen(a[1],"wb");size_t s0=(size_t)((off+d0*bs)*sr);double g=1;
 for(size_t f=0;f<(size_t)(tot*bs*sr);f+=B){double t=f/(double)sr/bs;for(int i=0;i<B;i++){g+=((t<fin?1:0)-g)*.002;for(int h=0;h<2;h++)x[2*i+h]=.6f*k[2*(s0+f+i)+h]*g;}
  double b=t>=tb?be2:be;fx.process(x.data(),y.data(),B,mode,b,L,bs,d0+t,t>=on-.05);fwrite(y.data(),4,2*B,o);}fclose(o);}
