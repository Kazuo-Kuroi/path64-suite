// A short kept in a register across a loop was returned as a long without extending its sign.
__attribute__((noinline))
long f(short*P,short*Q,int n){int o,i;short e=P[9];short*w=P+1;
for(o=0;o<n;o++){for(i=3;i<6;i++){P[o+i+2]=P[i+2]+Q[o+5]; P[i+5]=e; e=Q[6]+P[o+4];} w[o+4]=e;}
return e;}
int main(){long h;int i;short A[64],B[64];for(i=0;i<64;i++){A[i]=i;B[i]=90-i;}
B[6]=-20000;h=f(A,A+2,16);return h != -24576;}
