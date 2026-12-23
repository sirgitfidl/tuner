#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>
#include <atomic>
namespace spacefx {
enum Control { Low,Split,High,Pan,Blend,Depth,Trim,SoftBypass,ListenMode,LinkGroup,Hue,ParamCount };
using Values=std::array<float,ParamCount>;
constexpr Values neutral={100,190,100,0,100,0,0,0,0,1,0};
struct Meter {
 double l=0,r=0,c=0;
 void add(double a,double b,double k){l+=(a*a-l)*k;r+=(b*b-r)*k;c+=(a*b-c)*k;}
 float val(int i)const{
  if(i==0)return float((sqrt(r)-sqrt(l))/(sqrt(r)+sqrt(l)+1e-20));
  if(i==1)return l+r<1e-10?0:float(std::clamp(.5-c/(l+r),0.,1.));
  if(i==2)return float(c/sqrt(std::max(1e-30,l*r)));
  return float(10*log10(std::max(1e-12,.5*(l+r))));
 }
};
struct Engine {
 using C=std::complex<double>;
 static constexpr double pi=3.141592653589793;
 int n=0,h=0,pos=0,phase=0,rid=0,d[4]{};
 double rate=0,fc=-1,k=0,mk=0,sh=0,hp=0,bk[3]{},lp[2][2][3]{};
 double dm=0,ds=0,rl=0,rh=0,peak=0,fall=0;
 std::vector<double> m,s,coef,win,tail,out,taps;
 std::vector<C> work,tw;
 std::vector<int> rev;
 Meter meters[2][5]{};
 double params[8]{};
 int latency()const{return 3*h;}
 void targets(const Values& v,double* t){
  double on=v[SoftBypass]<.5?1.:0.;
  t[0]=v[Low]*.01;t[1]=v[High]*.01;t[2]=v[Pan]*.01;t[3]=on*v[Blend]*.01;
  t[4]=on*(v[ListenMode]==1);t[5]=on*(v[ListenMode]==2);t[6]=t[3]*v[Depth]*.01;t[7]=pow(10.,on*v[Trim]/20.);
 }
 void prepare(double sr,const Values& v){
  *this=Engine{};rate=sr;n=sr<=48000?2048:sr<=96000?4096:sr<=192000?8192:16384;h=n/4;
  m.resize(n);s.resize(n);coef.resize(n);win.resize(h);tail.resize(h);out.resize(h);
  taps.resize(int(sr*.04)+8);work.resize(n);tw.resize(n/2);rev.resize(n);
  for(int j=0;j<h;j++)win[j]=.5-.5*cos(pi*j/h);
  for(int j=0;j<n/2;j++)tw[j]=std::polar(1.,-2*pi*j/n);
  for(int j=1;j<n;j++)rev[j]=(rev[j/2]>>1)+(j%2)*(n/2);
  k=1-exp(-1/(sr*.009));mk=1-exp(-1/(sr*.18));fall=exp(-1/(sr*.65));
  auto pole=[sr](double f){return 1-exp(-2*pi*f/sr);};
  sh=pole(2600);hp=pole(240);bk[0]=pole(150);bk[1]=pole(500);bk[2]=pole(4000);
  d[0]=int(.0113*sr);d[1]=int(.0167*sr);d[2]=int(.0221*sr);d[3]=int(.0297*sr);
  targets(v,params);
 }
 void fft(bool inverse){
  for(int i=0;i<n;i++)if(i<rev[i])std::swap(work[i],work[rev[i]]);
  for(int len=2;len<=n;len*=2)for(int i=0;i<n;i+=len)for(int j=0;j<len/2;j++){
   auto w=tw[j*(n/len)];auto a=work[i+j];auto b=work[i+j+len/2]*(inverse?std::conj(w):w);
   work[i+j]=a+b;work[i+j+len/2]=a-b;
  }
 }
 void frame(float split){
  if(fc!=split){
   fc=split;double u=tan(pi*std::min(fc,rate*.45)/rate);
   for(int j=0;j<n;j++){double v=tan(pi*std::min(j,n-j)/n)/u;coef[j]=(1-1/(1+v*v*v*v))/n;}
  }
  for(int j=0;j<n;j++)work[j]=s[(pos+j)%n];
  fft(false);for(int j=0;j<n;j++)work[j]*=coef[j];fft(true);
  for(int j=0;j<h;j++){out[j]=tail[j]*(1-win[j])+work[h+j].real()*win[j];tail[j]=work[2*h+j].real();}
 }
 void measure(int id,double l,double r){
  meters[id][0].add(l,r,mk);
  double a=0,b=0;
  for(int j=0;j<3;j++){
   auto& x=lp[id][0][j];auto& y=lp[id][1][j];
   x+=(l-x)*bk[j];y+=(r-y)*bk[j];meters[id][j+1].add(x-a,y-b,mk);a=x;b=y;
  }
  meters[id][4].add(l-a,r-b,mk);
 }
 void process(float* L,float* R,int frames,const Values& v){
  double t[8];targets(v,t);
  for(int i=0;i<frames;i++){
   if(!phase)frame(v[Split]);
   int z=(pos+h)%n;double mid=m[z],side=s[z],upper=out[phase];
   m[pos]=(L[i]+R[i])*.5;s[pos]=(L[i]-R[i])*.5;
   pos=(pos+1)%n;phase=(phase+1)%h;
   for(int j=0;j<8;j++)params[j]+=(t[j]-params[j])*k;
   auto p=params;double diff=side+p[3]*((p[0]-1)*side+(p[1]-p[0])*upper-p[2]*mid);
   measure(0,mid+side,mid-side);
   dm+=(mid-dm)*sh;ds+=(diff-ds)*sh;rl+=(mid-rl)*hp;rh+=(mid-rl-rh)*sh;
   taps[rid]=rh;int size=int(taps.size());
   auto tap=[&](int j){return taps[(rid+size-d[j])%size];};
   double a=tap(0)-.56*tap(2),b=tap(1)-.56*tap(3);rid=(rid+1)%size;
   double dep=p[6],direct=1-.44*dep;
   mid=p[7]*(direct*(mid+.48*dep*(dm-mid))+.085*dep*(a+b));
   diff=p[7]*(direct*(diff+.48*dep*(ds-diff))+.085*dep*(a-b));
   measure(1,mid+diff,mid-diff);peak=std::max(peak*fall,fabs(mid)+fabs(diff));
   L[i]=float(mid*(1-p[5])+diff*(1-p[4]));R[i]=float(mid*(1-p[5])-diff*(1-p[4]));
  }
 }
};
}
