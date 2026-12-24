#include <cstdio>
#include <chrono>
#include <vector>
#include <cstring>
#include "effects/backends/builtin/mondjeq31dsp.h"
using namespace mondjeq;
int main(){for(double sr:{44100.,48000.,96000.}){Curve c;c.setSampleRate(sr);unsigned s=1;auto r=[&]{s=s*1103515245+12345;return((s>>16)&32767)/32767.*2-1;};
  auto essai=[&](const char*n,Gains g){c.solve(g);double e=0,w=0,mx=-99;int wi=0;for(int i=0;i<31;i++){double d=c.responseDb(std::min(kFrequencies[i],.46*sr))-g[i];if(std::abs(d)>w)w=std::abs(d),wi=i;e+=d*d;}for(double f=20;f<20000;f*=1.003)mx=std::max(mx,c.responseDb(f));printf("%6.0f %-26s ecart max %.2f dB (a %g Hz), sommet %.2f, volume %.2f dB\n",sr,n,w,kFrequencies[wi],mx,c.volumeDb());};
  Gains g{};essai("a plat",g);g[5]=6;essai("63 Hz a +6",g);g[4]=g[6]=6;essai("50 63 80 a +6",g);g.fill(6);essai("tout a +6",g);g.fill(-12);essai("tout a -12",g);for(int i=0;i<31;i++)g[i]=i%2?6:-6;essai("dents de scie 6",g);for(auto&x:g)x=6*r();essai("hasard 6",g);for(auto&x:g)x=12*r();essai("hasard 12",g);}
 // son
 const int sr=44100,B=512;std::vector<float>k(60*sr*2),o(k.size());FILE*f=fopen("/tmp/t/party.raw","rb");if(!f||!fread(k.data(),4,k.size(),f))return 1;fclose(f);float p0=0;for(float v:k)p0=std::max(p0,std::abs(v));for(float&v:k)v/=p0;
 auto passe=[&](const char*n,Gains g){Eq31 q;q.reset();auto t=std::chrono::steady_clock::now();for(size_t i=0;i+2*B<=k.size();i+=2*B)q.process(&k[i],&o[i],B,sr,g);double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();float p=0;long d=0;for(size_t i=2*sr;i<k.size()-2*B;i++){p=std::max(p,std::abs(o[i]));d+=std::abs(o[i])>1;}printf("%-28s pic %.3f (%+.2f dB), %ld echantillons au-dessus de 0 dB, processeur %.2f %%\n",n,p,20*log10(p),d,ms/600);};
 Gains g{};passe("a plat",g);printf("a plat identique : %s\n",memcmp(k.data(),o.data(),(k.size()/(2*B))*2*B*4)?"NON":"oui");g[5]=4;passe("63 Hz +4",g);g[3]=g[4]=g[6]=6;passe("graves +6",g);g.fill(0);g[10]=-6;g[11]=-8;passe("baisses 200-250",g);for(int i=0;i<31;i++)g[i]=i<8?4:i>22?3:-3;passe("sourire",g);
 // curseur bouge pendant un son pur : pas de saut
 Eq31 q;q.reset();std::vector<float>x(2*B),y(2*B);double sa=0,py=0,ph=0;for(int b=0;b<400;b++){Gains h{};h[17]=(b/40)%2?12:-12;for(int i=0;i<B;i++){ph+=6.2831853*440/sr;x[2*i]=x[2*i+1]=.3f*sin(ph);}q.process(x.data(),y.data(),B,sr,h);for(int i=0;i<B;i++){if(b)sa=std::max(sa,std::abs(y[2*i]-py));py=y[2*i];}}printf("curseur brusque : saut max %.4f (son pur seul %.4f)\n",sa,.3*6.2831853*440/sr);}
