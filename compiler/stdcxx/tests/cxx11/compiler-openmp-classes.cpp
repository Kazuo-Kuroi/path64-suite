// OpenMP in C++: objects with constructors in data clauses, reductions of
// classes, iterators, members, lambdas, templates, exceptions in regions.
//
//   pathCC -fpsclang -std=c++11 -mp -O0|-O2|-O3 [-ipa] compiler-openmp-classes.cpp
//
// prints "ok".  (check.py does not run it: it needs the OpenMP library.)
#include <algorithm>
#include <atomic>
#include <complex>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <numeric>
#include <omp.h>
#include <stdexcept>
#include <string>
#include <vector>
static int bad=0;
#define CK(e) do{ if(!(e)){ printf("bad line %d\n",__LINE__); bad=1; } }while(0)
namespace one {
static std::atomic<int> live(0), dtors(0), copies(0);
struct C { int v; C():v(100){++live;} C(int x):v(x){++live;} C(const C&o):v(o.v){++live;++copies;} C&operator=(const C&o){v=o.v;return *this;} ~C(){--live;++dtors;} };
struct M { int a; std::vector<int> w; M():a(3),w(100){}
  int go(){ int s=0;
    #pragma omp parallel for reduction(+:s) num_threads(4)
    for(int i=0;i<100;i++){ w[i]=i*a; s+=w[i]; }
    return s; } };
template<class T> T tsum(const std::vector<T>&v){ T s=T();
  #pragma omp parallel for reduction(+:s) num_threads(3)
  for(typename std::vector<T>::const_iterator it=v.begin(); it<v.end(); ++it) s+=*it;
  return s; }
int thrower(int i){ if(i%7==0) throw std::runtime_error("x"); return i; }
void orphan(int *a,int n){
  #pragma omp for
  for(int i=0;i<n;i++) a[i]+=i;
  #pragma omp single
  a[0]+=1000;
}
int refsum(int &r){
  #pragma omp parallel num_threads(4) firstprivate(r)
  { r+=omp_get_thread_num(); 
    #pragma omp critical
    bad|= r<5; }
  return r; }
int hasregion(int n){ int c=0;
  #pragma omp parallel num_threads(2) reduction(+:c)
  c+=1;
  if(n) throw n;
  return c; }
int catcher(int i){ try{ return thrower(i); }catch(std::exception&e){ return -1; } }
int work(){ int caught=0;
#pragma omp parallel num_threads(4) reduction(+:caught)
  {
#pragma omp for
    for(int i=0;i<700;i++) if(catcher(i)<0) caught++;
#pragma omp for schedule(dynamic)
    for(int i=0;i<70;i++){ try{ thrower(i); }catch(std::exception&e){ caught++; } }
#pragma omp critical
    if(catcher(7)<0) caught++;
  }
  return caught; }
void test(){
  { C c(7); int s=0;
    #pragma omp parallel firstprivate(c) num_threads(4) reduction(+:s)
    { c.v+=omp_get_thread_num(); s+=c.v; }
    CK(s==34); CK(c.v==7); CK(live==1); }
  { C c(7); int s=0;
    #pragma omp parallel private(c) num_threads(4) reduction(+:s)
    { s+=c.v; c.v=1; }
    CK(s==400); CK(c.v==7); CK(live==1); }
  { C c(7);
    #pragma omp parallel for lastprivate(c) num_threads(4)
    for(int i=0;i<50;i++) c.v=i;
    CK(c.v==49); CK(live==1); }
  { int s=0;
    #pragma omp parallel num_threads(4)
    { C c(omp_get_thread_num()+50);
      #pragma omp single copyprivate(c)
      c.v=77;
      #pragma omp critical
      s+=c.v; }
    CK(s==308); }
  CK(live==0);
  { M m; CK(m.go()==14850); CK(m.w[99]==297); }
  { std::vector<double> v(1000,0.5); CK(tsum(v)==500.0); std::vector<int> z(77,2); CK(tsum(z)==154); std::vector<long> e; CK(tsum(e)==0); }
  { int caught=0, sum=0;
    #pragma omp parallel for reduction(+:caught,sum) num_threads(4)
    for(int i=0;i<70;i++){ if(i%5==0) continue; try{ C c(i); sum+=thrower(i); }catch(std::exception&e){ caught++; } }
    int s=0,k=0; for(int i=0;i<70;i++){ if(i%5==0) continue; if(i%7==0)k++; else s+=i; }
    CK(caught==k); CK(sum==s); CK(live==0); }
  { int a[64]={0};
    #pragma omp parallel num_threads(4)
    orphan(a,64);
    CK(a[0]==1000&&a[63]==63); orphan(a,64); CK(a[0]==2000&&a[63]==126); }
  { int x=5; CK(refsum(x)==5); }
  { int k=0; try{ hasregion(3);}catch(int e){k=e;} CK(k==3); CK(hasregion(0)==2); }
  { int s=0;
    #pragma omp parallel num_threads(4) reduction(+:s)
    { auto f=[&](int q){ s+=q; }; f(3); auto g=[s]{ return s; }; s+=g(); }
    CK(s==24); }
  { int cnt=0; auto l=[&]{
      #pragma omp parallel num_threads(4)
      {
        #pragma omp atomic
        cnt++; } }; l(); CK(cnt==4); }
  { std::string str; std::vector<std::string> out(20);
    #pragma omp parallel for firstprivate(str) schedule(dynamic,2) num_threads(4)
    for(int i=0;i<20;i++){ str="abcdefghijklmnopqrstuvwxyz"; str+=char('0'+i%10); out[i]=str; }
    CK(str.empty()); CK(out[13].back()=='3'&&out[13].size()==27); }
  { int s=0; unsigned n=17;
    #pragma omp parallel for reduction(+:s) schedule(guided) num_threads(4)
    for(unsigned u=n;u>0;u--) s+=u;
    CK(s==153); }
  { int s=0; int arr[10]; for(int&r:arr) r=2;
    #pragma omp parallel num_threads(3)
    { static int st=0;
      #pragma omp critical
      { st++; s=st; }
      #pragma omp barrier
      #pragma omp for collapse(2) reduction(+:s)
      for(int i=0;i<10;i++) for(int j=i;j<i+3;j++) s+=0;
    }
    CK(s==3); }
  { bool all=true; long prod=1; 
    #pragma omp parallel for reduction(&&:all) reduction(*:prod) num_threads(4)
    for(int i=1;i<=10;i++){ all=all&&(i<11); prod*=i; }
    CK(all&&prod==3628800); }
  CK(work()==114);
  CK(live==0); }
}
namespace two {
static std::atomic<int> live(0);
struct V { double x,y; V():x(0),y(0){++live;} V(double a,double b):x(a),y(b){++live;} V(const V&o):x(o.x),y(o.y){++live;} ~V(){--live;} V&operator+=(const V&o){x+=o.x;y+=o.y;return *this;} V operator+(const V&o)const{return V(x+o.x,y+o.y);} };
struct Obj { int m; long total; std::vector<int> d; static int sm;
  Obj():m(5),total(0),d(64,1){}
  long mem(){
    #pragma omp parallel for reduction(+:total) firstprivate(m) num_threads(4)
    for(int i=0;i<64;i++){ m+=0; total+=d[i]*m; }
    return total; }
  int privm(){ int s=0;
    #pragma omp parallel private(m) reduction(+:s) num_threads(4)
    { m=omp_get_thread_num(); s+=m; }
    return s*100+m; }
  void lam(){ auto f=[this](int k){
      #pragma omp parallel for num_threads(3)
      for(int i=0;i<64;i++) d[i]+=k; };
    f(2); } };
int Obj::sm=0;
template<int N,class F> void pfor(int n,F f){
  #pragma omp parallel for num_threads(N) schedule(dynamic,3)
  for(int i=0;i<n;i++) f(i); }
struct Mat { int n; std::vector<double> a; Mat(int k):n(k),a(k*k){} double&operator()(int i,int j){return a[i*n+j];} };
struct T0 { int v; T0(int x):v(x){ if(x==3) throw x; ++live; } ~T0(){--live;} };
int &ref(int *p){ return p[0]; }
void test(){
  { V s(1,1); std::vector<V> v; for(int i=0;i<40;i++) v.push_back(V(i,1));
    #pragma omp parallel for reduction(+:s) num_threads(4)
    for(int i=0;i<40;i++) s+=v[i];
    CK(s.x==781&&s.y==41); v.clear(); CK(live==1); }
  { Obj o; CK(o.mem()==320); CK(o.m==5); CK(o.privm()==605); o.lam(); CK(o.d[0]==3&&o.d[63]==3); }
  { std::vector<int> h(100); pfor<4>(100,[&](int i){ h[i]=i; }); CK(std::accumulate(h.begin(),h.end(),0)==4950);
    std::function<void(int)> g=[&](int i){ h[i]*=2; }; pfor<2>(100,g); CK(h[99]==198); }
  { int n=24; Mat a(n),b(n),c(n); for(int i=0;i<n;i++) for(int j=0;j<n;j++){ a(i,j)=i+j; b(i,j)=i==j; }
    #pragma omp parallel for collapse(2) num_threads(4)
    for(int i=0;i<n;i++) for(int j=0;j<n;j++){ double t=0; for(int k=0;k<n;k++) t+=a(i,k)*b(k,j); c(i,j)=t; }
    CK(c.a==a.a); }
  { int threw=0;
    #pragma omp parallel for num_threads(4) reduction(+:threw)
    for(int i=0;i<20;i++){ try{ T0 a(i%5); T0 b(4-i%5); }catch(int e){ threw+=e; } }
    CK(threw==24); CK(live==0); }
  { int z[2]={1,2}; int &r=ref(z); 
    #pragma omp parallel num_threads(4) shared(r)
    {
      #pragma omp atomic
      r+=5; }
    CK(z[0]==21); 
    #pragma omp parallel private(r) num_threads(2)
    r=99;
    CK(z[0]==21);
    int &q=z[1];
    #pragma omp parallel for lastprivate(q) num_threads(3)
    for(int i=0;i<10;i++) q=i;
    CK(z[1]==9); }
  { std::complex<double> c(0,0);
    #pragma omp parallel for reduction(+:c) num_threads(4)
    for(int i=0;i<10;i++) c+=std::complex<double>(i,-i);
    CK(c==std::complex<double>(45,-45)); }
  { std::map<int,int> m;
    #pragma omp parallel for num_threads(4)
    for(int i=0;i<50;i++){
      #pragma omp critical(map)
      { m[i%7]++; } }
    CK(m.size()==7&&m[0]==8); }
  { std::shared_ptr<int> p=std::make_shared<int>(4); int s=0; long uc=0;
    #pragma omp parallel firstprivate(p) num_threads(4) reduction(+:s)
    { s+=*p; std::unique_ptr<int> u(new int(1)); s+=*u;
      #pragma omp master
      uc=p.use_count(); }
    CK(s==20); CK(p.use_count()==1); CK(uc>=2); }
  { int tot=0; std::vector<int> v(30,1);
    #pragma omp parallel num_threads(3)
    { std::vector<int> mine;
      #pragma omp for nowait
      for(int i=0;i<30;i++) mine.push_back(v[i]*i);
      #pragma omp critical
      for(int x:mine) tot+=x; }
    CK(tot==435); }
  { int tot=0;
    #pragma omp parallel num_threads(2) reduction(+:tot)
    { std::vector<int> w(10,1);
      #pragma omp parallel for reduction(+:tot) num_threads(2)
      for(int i=0;i<10;i++) tot+=w[i]; }
    CK(tot==20); }
  { long s=0; enum E{A,B=7}; E e=B; bool ok=true; const int c=3;
    #pragma omp parallel for firstprivate(e) reduction(+:s) reduction(&:ok) num_threads(4)
    for(long i=10;i>=0;i-=2){ s+=i*e+c; switch(i){ case 4: continue; case 6: s+=1; break; default: s+=2; } }
    CK(s==30*7+18+1+8); }
  { double d=0; struct Loc{ int a; ~Loc(){} };
    #pragma omp parallel num_threads(4)
    { Loc l; l.a=2;
      #pragma omp sections reduction(+:d)
      { 
        #pragma omp section
        { V t(1,2); d+=t.x+l.a; }
        #pragma omp section
        { V t(3,4); d+=t.y; } }
      #pragma omp single
      { V q(1,1); d+=q.x; } }
    CK(d==8); }
  CK(live==0); }
}
int main(){ one::test(); two::test(); puts(bad?"FAIL":"ok"); return bad; }
