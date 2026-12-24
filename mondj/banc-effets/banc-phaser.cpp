// PHASER du Beat FX : copie de la boucle de phasereffect.cpp, avant (libre) et apres (cale)
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <algorithm>
#include "/home/claude/ddj1000-box/src/effects/backends/builtin/mondjcycleclock.h"
int main(int c,char**a){ // sortie nouveau on tot  beats@temps...
 const int sr=44100;const double bs=60./124,off=.06;int d0=112;std::vector<float>k(150*sr*2);{FILE*f=fopen("party.raw","rb");size_t n=fread(k.data(),4,k.size(),f);k.resize(n);fclose(f);}
 bool neuf=atoi(a[2]);double on=atof(a[3]),tot=atof(a[4]);const int st=8;float iL[12]={0},oL[12]={0},iR[12]={0},oR[12]={0};float l=0,r=0;double ph=0;mondjfx::CycleClock ck;
 FILE*o=fopen(a[1],"wb"),*g=fopen("phase.txt","w");size_t s0=(size_t)((off+d0*bs)*sr);double fpb=bs*sr;float cl=0,cr=0;const float fb=.72f*.7f;
 auto co=[&](double p){double tri=p<.5?p*2:2-p*2;double hz=200*exp(log(20.)*tri);double t=tan(hz*M_PI/sr);return(float)((1-t)/(1+t));};
 auto ap=[&](float x,float*oi,float*oo,float m){for(int j=0;j<st;j++){oo[j]=m*x+m*oo[j]-oi[j];oi[j]=x;x=oo[j];}return x;};double lastb=-1;
 for(size_t i=0;i<(size_t)(tot*fpb);i++){double t=i/fpb,be=4;for(int q=5;q+1<c;q+=2)if(t>=atof(a[q+1]))be=atof(a[q]);float xl=.6f*k[2*(s0+i)],xr=.6f*k[2*(s0+i)+1],y[2]={xl,xr};
  if(t>=on){l=xl+tanhf(l*fb);r=xr+tanhf(r*fb);double p;if(neuf)p=ck.next(d0+t,be,fpb,true);else p=ph+1/(be*fpb);p-=floor(p);ph=p;if(i%8==0){cl=co(p);double q=p+.5;q-=floor(q);cr=co(q);}
   l=ap(l,iL,oL,cl);r=ap(r,iR,oR,cr);y[0]=(.5f*xl+.5f*l)*1.35f;y[1]=(.5f*xr+.5f*r)*1.35f;
   if(floor(t)!=lastb){fprintf(g,"%d:%.2f ",(int)floor(t),p);lastb=floor(t);}}
  fwrite(y,4,2,o);}fclose(o);fclose(g);}
