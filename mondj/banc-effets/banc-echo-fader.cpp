#include <cstdio>
#include "/home/claude/ddj1000-box/src/effects/backends/builtin/mondjbeatfxdsp.h"
// echo allume depuis longtemps ; kick a chaque temps + un "mot" different par temps. Temps 8 = celui a ramasser
int main(){const int sr=44100;const double bs=60.0/126;
 for(int B:{128,512,882}) for(int cas=0;cas<4;cas++){ double lead[4]={.10,.05,-.06,.10};double beat=cas==3?2:1;bool neuf=cas!=2;
 mondjfx::BeatFx fx;fx.init(sr);std::vector<float>x(2*B),y(2*B);double g=1;const int N=20;std::vector<double> e(N),mot(N);std::vector<std::vector<double>> c(2,std::vector<double>(2*N));double pic=0,saut=0,py=0;
 double tc=8*bs-lead[cas]; double fin=neuf?(8+beat)*bs:8*bs+bs*beat;
 for(long f=0;f<(long)(N*bs*sr)-B;f+=B){double t0=f/(double)sr;bool on=t0>=.01&&!(neuf&&t0>=8*bs-.045&&t0<8*bs-.025);double tg=(t0>=tc&&t0>=fin)?0:1;
  for(int i=0;i<B;i++){double t=(f+i)/(double)sr;int n=(int)(t/bs);double fr=t-n*bs;double s=.4*exp(-fr/.06)*sin(377*fr)+.2*sin(6.2832*(n==8?1000:(n%2?1300:700))*fr)*sin(3.14159*fr/bs);g+=(tg-g)*.003;x[2*i]=x[2*i+1]=s*g;}
  fx.process(x.data(),y.data(),B,1,beat,.5,bs,t0/bs,on);
  for(int i=0;i<B;i++){double t=(f+i)/(double)sr;int n=(int)(t/bs);if(n>=N)continue;double fr=t-n*bs,v=y[2*i];e[n]+=v*v;c[0][n]+=v*sin(6283.2*fr);c[1][n]+=v*cos(6283.2*fr);pic=std::max(pic,std::abs(v));if(n>=7)saut=std::max(saut,std::abs(v-py));py=v;}}
 printf("tampon %4d %-26s mot par temps 7..15 :",B,cas==0?"100 ms avant":cas==1?"50 ms avant":cas==2?"60 ms apres":"100 ms avant BEAT 2");
 double r=hypot(c[0][8],c[1][8]);for(int n=7;n<16;n++)printf("%5.0f",20*log10(hypot(c[0][n],c[1][n])/r+1e-4));printf("  pic %.2f saut %.3f\n",pic,saut);}}
