// Le test du DJ (23 dec. 23 h 42) : deck arrete, un coup de CUE sur le kick, pad ECHO (1 temps) contre Beat FX a 50 %
#include <cstdio>
#include <string>
#include "vieux.h"
#include "../../ddj1000-box/src/effects/backends/builtin/mondjbeatfxdsp.h"
typedef std::vector<float> V;
struct Pad{ // echoeffect.cpp de Mixxx, ping-pong 0, retour 0,55, envoi 1, unite DRY/WET a 0,6
 V b;size_t w=0;Pad():b(3*44100*2){} void run(const float*x,float*y,int n,int d){size_t N=b.size();for(int i=0;i<2*n;i++){float v=b[(w+N-2*d)%N];b[w]=std::clamp(x[i]+.55f*v,-1.f,1.f);w=(w+1)%N;y[i]=.4f*x[i]+.6f*(x[i]+v);}}};
int main(int c,char**a){const int sr=44100,B=512;double bs=atof(a[2]);V k;{FILE*f=fopen(a[1],"rb");k.resize(sr*20*2);fread(k.data(),4,k.size(),f);fclose(f);}
 bool joue=c>4&&atoi(a[4]);double L=c>5?atof(a[5]):.5;int mode=c>6?atoi(a[6]):1; int D=(int)(bs*sr);
 double cue[]={2.0,12.0};size_t deb=882,N=sr*(joue?24:22)/B*B;V x(2*N,0.f);
 if(joue){for(size_t i=0;i<(size_t)(16*bs*sr);i++)for(int h=0;h<2;h++)x[2*(i+sr)+h]=.7f*k[2*(i+deb)+h];}
 else for(double t0:cue)for(int i=0;i<(int)(.24*sr);i++){double g=std::min({1.,i/60.,(.24*sr-i)/220.});for(int h=0;h<2;h++)x[2*((size_t)(t0*sr)+i)+h]=.7f*k[2*(deb+i)+h]*g;}
 V o[3];for(auto&v:o)v.resize(x.size());Pad p;vieux::BeatFx f1;mondjfx::BeatFx f2;f1.init(sr);f2.init(sr);
 for(size_t f=0;f<N;f+=B){double t=f/(double)sr;bool on=t>.5;if(on)p.run(&x[2*f],&o[0][2*f],B,D);else std::copy(&x[2*f],&x[2*f]+2*B,&o[0][2*f]);
  f1.process(&x[2*f],&o[1][2*f],B,mode,1,L,bs,t/bs,on);f2.process(&x[2*f],&o[2][2*f],B,mode,1,L,bs,t/bs,on);}
 const char*n[]={"pad","avant","nouveau"};double s0=joue?1+15*bs:cue[1];
 for(int q=0;q<3;q++){printf("%-8s",n[q]);double r=0;for(int b=0;b<13;b++){double e=0;size_t i0=(size_t)((s0+b*bs)*sr);for(int i=0;i<(int)(.24*sr);i++)e+=o[q][2*(i0+i)]*o[q][2*(i0+i)];if(!b)r=e;printf("%6.1f",10*log10(e/r+1e-9));}
  double pk=0;for(float v:o[q])pk=std::max(pk,(double)std::abs(v));printf("  pic %.2f\n",pk);FILE*f=fopen((std::string(a[3])+n[q]+".raw").c_str(),"wb");fwrite(o[q].data(),4,o[q].size(),f);fclose(f);}
 double e=0,r=0;for(size_t i=0;i<x.size();i++){e+=pow(o[2][i]-o[0][i],2);r+=pow(o[0][i]-x[i],2);}printf("nouveau contre pad : ecart %.1f dB\n",10*log10(e/r+1e-12));}
