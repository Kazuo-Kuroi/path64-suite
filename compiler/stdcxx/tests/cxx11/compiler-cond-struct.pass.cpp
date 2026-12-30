// Struct assignment and initialization from ?: with a class temporary in one arm (default front end).
extern "C" int printf(const char*,...);
#define N 5
struct In { int a; int s[N-1]; };
struct Sm { int a, b; };
int cc, dd;
struct Cp { int a; int s[4]; Cp(int k=0):a(k){} Cp(const Cp&o):a(o.a+100){cc++;} Cp&operator=(const Cp&o){a=o.a;return *this;} ~Cp(){dd++;} };
struct It { In*q; It(In*x):q(x){} ~It(){dd++;} In*operator->()const{return q;} In&operator*()const{return *q;} };
struct SIt { Sm*q; SIt(Sm*x):q(x){} Sm*operator->()const{return q;} };
struct CIt { Cp*q; CIt(Cp*x):q(x){} Cp*operator->()const{return q;} };
In x={1},y={2},d,e,g; Sm sx={1},sy={2},sd,se; Cp cx(1),cy(2),cd,ce;
In mk(int v){ In r={v}; return r; }
int bad; void ck(int line,int got,int want){ if(got!=want){ bad=1; printf("line %d: got %d want %d\n",line,got,want);} }
#define CK(g,w) ck(__LINE__,g,w)
struct H { In m; H(int s):m(s?x:*It(&y).operator->()){} };
struct H2 { In m; H2(int s):m(s?x:mk(7)){} };
struct H3 { In m[2]; H3(int s){ m[1]=s?mk(3):*It(&y).operator->(); } };
struct H4 { Cp m; H4(int s):m(s?cx:*CIt(&cy).operator->()){} };
int f(In v){ return v.a; } int fr(const In&v){ return v.a; } int fc(Cp v){ return v.a; }
In ret(int s){ return s?x:*It(&y).operator->(); }
In ret2(int s){ return s?mk(5):*It(&y).operator->(); }
int main(){ for(int k=0;k<2;k++) for(int s=0;s<2;s++) for(int u=0;u<2;u++){
  int w=s?1:2;
  d.a=e.a=9; (k?d:e)=(s?x:*It(&y).operator->()); CK(k?d.a:e.a,w); CK(k?e.a:d.a,9);
  sd.a=se.a=9; (k?sd:se)=(s?sx:*SIt(&sy).operator->()); CK(k?sd.a:se.a,w);
  cd.a=ce.a=9; (k?cd:ce)=(s?cx:*CIt(&cy).operator->()); CK(k?cd.a:ce.a,w);
  (k?d:e)=(s?(u?x:y):*It(&y).operator->()); CK(k?d.a:e.a,s?(u?1:2):2);
  (k?d:e)=(s?mk(6):*It(&y).operator->()); CK(k?d.a:e.a,s?6:2);
  (k?d:e)=(s?*It(&x):(u?mk(8):*It(&y).operator->())); CK(k?d.a:e.a,s?1:u?8:2);
  (k?d:e)=(s?mk(6):mk(7)); CK(k?d.a:e.a,s?6:7);
  g=s?x:*It(&y).operator->(); CK(g.a,w);
  In l=s?x:*It(&y).operator->(); CK(l.a,w);
  In l2=s?mk(4):*It(&y).operator->(); CK(l2.a,s?4:2);
  CK(f(s?x:*It(&y).operator->()),w); CK(fr(s?x:*It(&y).operator->()),w); CK(fr(s?mk(4):*It(&y).operator->()),s?4:2);
  CK(f(s?mk(4):(u?x:y)),s?4:u?1:2); CK(fc(s?cx:*CIt(&cy).operator->()),w+100);
  CK(fc(s?Cp(5):*CIt(&cy).operator->()),s?5:102);
  CK((s?x:mk(3)).a,s?1:3); CK((s?mk(5):mk(3)).a,s?5:3);
  CK(H(s).m.a,w); CK(H2(s).m.a,s?1:7); CK(H3(s).m[1].a,s?3:2); CK(H4(s).m.a,w+100);
  H*h=new H(s); CK(h->m.a,w); delete h; CK(ret(s).a,w); CK(ret2(s).a,s?5:2);
  In*n=new In(s?x:*It(&y).operator->()); CK(n->a,w); delete n;
  n=new In(s?x:mk(3)); CK(n->a,s?1:3); delete n;
  In ar[2]={s?x:*It(&y).operator->(), u?mk(3):x}; CK(ar[0].a,w); CK(ar[1].a,u?3:1);
  struct{int q;In i;} st={4,s?x:mk(6)}; CK(st.i.a,s?1:6);
  try { throw s?x:*It(&y).operator->(); } catch(In&v){ CK(v.a,w); }
 }
 printf("bad %d cc %d dd %d\n",bad,cc,dd); return bad; }
