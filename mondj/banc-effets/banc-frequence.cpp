#include <cstdio>
#include "v642.h"
#include "/home/claude/ddj1000-box/src/effects/backends/builtin/mondjbeatfxdsp.h"
typedef std::vector<float> V;
int main(){const int sr=44100,B=512;const double bs=60./132;
 V m(20*sr*2);{FILE*f=fopen("/tmp/t/k_57fc.raw","rb");if(!fread(m.data(),4,m.size(),f))return 1;fclose(f);}
 for(int mode:{0,1,2,3,5,6,13,14,11}){vieux::BeatFx a,a44;mondjfx::BeatFx b;a.init(96000);a44.init(44100);b.init(96000);b.setSampleRate(sr);double e=0,e44=0,r=0;V o1(2*B),o2(2*B),o3(2*B);
  for(size_t f=0;f+B<=m.size()/2;f+=B){double t=f/(double)sr;const float*x=&m[2*f];bool on=t>1;a.setSpeed(1);b.setSpeed(1);a44.setSpeed(1);a.process(x,o1.data(),B,mode,1,.7,bs,t/bs,on);b.process(x,o2.data(),B,mode,1,.7,bs,t/bs,on);a44.process(x,o3.data(),B,mode,1,.7,bs,t/bs,on);
   for(int i=0;i<2*B;i++){e+=pow(o1[i]-o2[i],2);e44+=pow(o3[i]-o2[i],2);r+=pow(x[i],2);}}
  printf("mode %2d : ecart avec la 642 sur son PC %6.1f dB ; avec mes extraits (44100) %6.1f dB\n",mode,10*log10(e/r+1e-15),10*log10(e44/r+1e-15));}
 // son vrai enregistrement : kick sec -> nouveau Beat FX, compare a l'enregistrement du pad
 V k;{FILE*f=fopen("/tmp/t/rec.f32","rb");float v;while(fread(&v,4,1,f)==1)k.push_back(v);fclose(f);}
 int D=(int)(1.54*sr),P=0;double best=0;for(int d=(int)(3.98*sr);d<(int)(4.08*sr);d++){double c=0;for(int i=0;i<8000;i++)c+=k[D+i]*k[d+i];if(c>best){best=c;P=d;}}
 int N=(int)(2.6*sr);mondjfx::BeatFx b;b.init(96000);b.setSampleRate(sr);double e[6]={0},r[6]={0},n[6]={0};V x(2*B),y(2*B);
 for(int f=0;f<(int)(.7*sr);f+=B){std::fill(x.begin(),x.end(),0.f);b.process(x.data(),y.data(),B,1,1,.5,bs,-1,true);}
 for(int f=0;f+B<N;f+=B){for(int i=0;i<B;i++)x[2*i]=x[2*i+1]=(f+i<(int)(.29*sr))?k[D+f+i]:0;b.process(x.data(),y.data(),B,1,1,.5,bs,-1,true);
  for(int i=0;i<B;i++){int h=(int)((f+i)/(bs*sr));if(h<6){e[h]+=pow(y[2*i]-k[P+f+i],2);r[h]+=pow(k[P+f+i],2);n[h]+=pow(y[2*i],2);}}}
 for(int h=0;h<5;h++)printf("temps %d : pad enregistre %.1f dB, nouveau Beat FX %.1f dB, ecart %.1f dB\n",h,10*log10(r[h]/r[0]),10*log10(n[h]/r[0]),10*log10(e[h]/r[h]));}
