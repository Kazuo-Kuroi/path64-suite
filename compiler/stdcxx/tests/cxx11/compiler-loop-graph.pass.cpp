// -O3: a load from one loop was moved above a store from another one, since the loop dependence graph had no edge.
extern "C" int printf(const char*,...);
__attribute__((noinline)) void f(int*p,short*P,short*Q,int n,int m){int i,j,A[24];short c=2,e=4;
short*w=n&2?Q:(P+1);for(i=0;i<24;i++){A[i]=p[i]+1;}
for(i=0;i<4;i++){Q[i]=(short)(c+i);}
for(i=0;i<4;i++)for(j=0;j<4;j++){Q[i+j]=c;}
for(i=0;i<4;i++){e=(short)(Q[i]+i); *w=*w;}
for(i=0;i<m;i++){e+=i+6;}
for(i=0;i<4;i++)for(j=0;j<4;j++){P[i+j]=e;}
{unsigned h=0;for(i=0;i<24;i++)h=h*31+A[i]; printf("%d %d %u\n",(int)c,(int)e,h);}}
int main(){int p[28],i;short P[32],Q[32];for(i=0;i<28;i++){p[i]=i+1;}for(i=0;i<32;i++){P[i]=i;Q[i]=60-i;}f(p,P,Q,2,0);for(i=0;i<7;i++)if(Q[i]!=2)return 1;return Q[7]!=53;}
