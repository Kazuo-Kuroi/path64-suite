// Clauses and constructs of OpenMP that compiler-openmp.c does not have:
// threadprivate variables of each kind (also shared by functions, or in one),
// tasks, ordered, collapse, locks, private copies of a variable that is used
// around the region as well, variables both firstprivate and lastprivate.
//
//   pathcc -fpsclang -mp -O0|-O2|-O3 [-ipa] compiler-openmp-clauses.c
//
// (the default front end has OpenMP 2.5: no tasks, collapse, min and max)
//
// prints "ok".  (check.py does not run it: it needs the OpenMP library.)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <omp.h>
static int bad=0;
#define CK(e) do{ if(!(e)){ printf("bad line %d\n",__LINE__); bad=1; } }while(0)
int tent; 
#pragma omp threadprivate(tent)
extern int ext;
#pragma omp threadprivate(ext)
int ext=9;
struct P { int a; double b[4]; }; struct P tps={1,{2,3,4,5}};
#pragma omp threadprivate(tps)
int counter(void){ static int c=0;
#pragma omp threadprivate(c)
  return ++c; }
int fib(int n){ int a,b; if(n<2) return n;
#pragma omp task shared(a)
  a=fib(n-1);
#pragma omp task shared(b)
  b=fib(n-2);
#pragma omp taskwait
  return a+b; }
void inner(int *t,int n){ int i;
#pragma omp parallel for schedule(runtime)
  for(i=0;i<n;i++) t[i]=i; }
struct S { int a,b; double d[3]; };
int glob=4;
int f(int a){ return a+3; }
static int fs=3; int gs=4;
#pragma omp threadprivate(fs,gs)
void add(int k){ fs+=k; gs+=k; }
int get(void){ return fs*100+gs; }
int main(){ int i;
  omp_set_dynamic(0); omp_set_num_threads(4);
  { int s=0; tent=5; ext=6; tps.b[2]=8;
    #pragma omp parallel copyin(tent,ext,tps) reduction(+:s)
    { tent+=omp_get_thread_num(); ext++; tps.b[2]+=1; s+=tent+ext+(int)tps.b[2]+tps.a; }
    CK(s==4*(5+7+9+1)+6);
    s=0;
    #pragma omp parallel reduction(+:s)
    s+=tent-5==omp_get_thread_num()&&ext==7&&tps.b[2]==9;
    CK(s==4); }
  { int s=0;
    #pragma omp parallel reduction(+:s)
    { counter(); counter(); s+=counter(); }
    CK(s==12); }
  { int t[100]; memset(t,0,sizeof t); setenv("OMP_SCHEDULE","dynamic,3",1); inner(t,100); CK(t[99]==99&&t[1]==1); }
  { int f=0;
    #pragma omp parallel
    #pragma omp single
    f=fib(12);
    CK(f==144); }
  { int out[40],n=0,i;
    #pragma omp parallel for ordered schedule(dynamic,1)
    for(i=0;i<40;i++){ int q=i*i;
      #pragma omp ordered
      out[n++]=q; }
    CK(n==40); for(i=0;i<40;i++) CK(out[i]==i*i); }
  { long long i; unsigned long long s=0;
    #pragma omp parallel for reduction(+:s)
    for(i=5000000000LL;i<5000000100LL;i+=7) s+=i;
    unsigned long long r=0; for(i=5000000000LL;i<5000000100LL;i+=7) r+=i; CK(s==r); }
  { char *p,buf[50]; 
    #pragma omp parallel for
    for(p=buf;p<buf+50;p++) *p=(char)(p-buf);
    CK(buf[49]==49&&buf[0]==0); }
  { double mx=-1e9,mn=1e9; int i; float fs=0; unsigned a=~0u,o=0,x=0;
    #pragma omp parallel for reduction(max:mx) reduction(min:mn) reduction(+:fs) reduction(&:a) reduction(|:o) reduction(^:x)
    for(i=0;i<100;i++){ double v=(i*37)%100; if(v>mx)mx=v; if(v<mn)mn=v; fs+=1; a&=~(1u<<(i%8)); o|=1u<<(i%9); x^=i; }
    CK(mx==99&&mn==0&&fs==100&&a==0xffffff00u&&o==0x1ff&&x==0); }
  { int i,j,a[8][9]; int c=0;
    #pragma omp parallel for collapse(2) private(j) schedule(static,2) if(c==0)
    for(i=0;i<8;i++) for(j=8;j>=0;j--) a[i][j]=i*10+j;
    CK(a[7][8]==78&&a[0][0]==0&&a[3][5]==35); }
  { int v=0,c=0,m=0,i; 
    #pragma omp parallel private(i)
    { 
      #pragma omp for nowait
      for(i=0;i<100;i++){
        #pragma omp atomic update
        v+=i; }
      #pragma omp barrier
      #pragma omp master
      m=v;
      #pragma omp flush
      #pragma omp critical(foo)
      { c++; } }
    CK(v==4950&&m==4950&&c==4); }
  { int a=0,b=0,c=0,i;
    #pragma omp parallel sections firstprivate(i) reduction(+:c)
    { 
      #pragma omp section
      { a=1; c+=1; }
      #pragma omp section
      { b=2; c+=2; } }
    CK(a==1&&b==2&&c==3); }
  { omp_lock_t l; int c=0,i; omp_init_lock(&l);
    #pragma omp parallel for shared(c) default(none) shared(l)
    for(i=0;i<1000;i++){ omp_set_lock(&l); c++; omp_unset_lock(&l); }
    omp_destroy_lock(&l); CK(c==1000); }
  { int last=-1,i; int arr[3]={0,0,0};
    #pragma omp parallel for lastprivate(last,arr) firstprivate(arr)
    for(i=0;i<33;i++){ last=i; arr[i%3]=i; }
    CK(last==32); CK(arr[2]==32); }
 { int y=9,sum=0;
   #pragma omp parallel private(y) num_threads(4) reduction(+:sum)
   { y=f(0); sum+=y; }
   CK(y==9&&sum==12); }
 { int y=9,sum=0; struct S s={1,2,{3,4,5}};
   #pragma omp parallel firstprivate(y,s) num_threads(4) reduction(+:sum)
   { y+=f(0); s.a+=4; s.d[1]+=s.a; sum+=y+(int)s.d[1]; }
   CK(y==9&&sum==4*21&&s.a==1&&s.d[1]==4); }
 { int y=9,sum=0; int a[50];
   #pragma omp parallel for private(y) num_threads(4) reduction(+:sum)
   for(i=0;i<50;i++){ y=i*2; a[i]=y; sum+=y; }
   CK(y==9&&sum==2450&&a[7]==14); }
 { int y=9,sum=0; int a[50];
   #pragma omp parallel num_threads(4)
   { int z; 
     #pragma omp for firstprivate(y) reduction(+:sum)
     for(i=0;i<50;i++){ a[i]=y; y=9; sum+=y; }
     #pragma omp single private(y)
     { y=77; glob+=y; }
     z=y; 
     #pragma omp critical
     sum+=z; }
   CK(y==9&&sum==486&&a[7]==9&&glob==81); }
 { int sum=0;
   #pragma omp parallel private(glob) num_threads(4) reduction(+:sum)
   { glob=2; sum+=glob; }
   CK(glob==81&&sum==8); }
 { int y=1,sum=0; extern void omp_set_nested(int); omp_set_nested(1);
   #pragma omp parallel num_threads(3) private(y) reduction(+:sum)
   { extern int omp_get_thread_num(void); int me; y=10*omp_get_thread_num(); me=y;
     #pragma omp parallel num_threads(2) firstprivate(y) reduction(+:sum)
     { y+=1; sum+=y; }
     if(y!=me) abort(); }
   CK(y==1&&(sum==66||sum==33)); }
  { int l=5; 
    #pragma omp parallel num_threads(4)
    #pragma omp for firstprivate(l) lastprivate(l)
    for(int i=0;i<33;i++){ l=l>=5?i+5:-1000; }
    CK(l==37); }
  { int s=0;
    #pragma omp parallel reduction(+:s) num_threads(4)
    { add(omp_get_thread_num()); s+=get(); }
    CK(s==1822); }
  puts(bad?"FAIL":"ok"); return bad; }
