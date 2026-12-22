/* P2-09 in the solver's own coordinates: B = R0 + rho*M1 + (j<<20)*M1, with rho the 4-bit row slice
   (A bits 0..3 and 30..33) and j the 10-bit mid slice (A bits 20..29). A third MITM layer needs a nonzero
   linear form l of D[0..22] with l(K(rho,j)) = g(rho) xor h(j), i.e. l orthogonal to every mixed difference
   K(r,j)^K(r',j)^K(r,j')^K(r',j'). Count such forms. */
#include <stdio.h>
#include <stdint.h>
typedef uint64_t U;
#define M1 0xBF58476D1CE4E5B9ULL
#define M2 0x94D049BB133111EBULL
static U s=0x2545F4914F6CDD1DULL; static U rnd(void){ s^=s<<13; s^=s>>7; s^=s<<17; return s; }
static U K(U B){ U C=B^(B>>27); return (C*M2)&((1ULL<<23)-1); }
static int rank23(U *v,long n){ U basis[23]={0}; int r=0;
  for(long i=0;i<n;i++){ U x=v[i]; for(int b=22;b>=0&&x;b--) if((x>>b)&1){ if(!basis[b]){basis[b]=x;r++;x=0;} else x^=basis[b]; } }
  return r; }
static U dv[16*16*1024];
int main(void){
  int jbits[3]={10,5,3};
  for(int q=0;q<3;q++){
    int nj=1<<jbits[q]; int minr=99; double sr=0; long zero=0,tot=0;
    for(int t=0;t<300;t++){
      U R0=rnd(); long n=0;
      U Kt[16][1024];
      for(int r=0;r<16;r++) for(int j=0;j<nj;j++){
        U A=(U)r|((U)r<<30)|((U)j<<20); Kt[r][j]=K(R0+A*M1); }
      for(int r=1;r<16;r++) for(int j=1;j<nj;j++){
        U v=Kt[r][j]^Kt[0][j]^Kt[r][0]^Kt[0][0]; dv[n++]=v; zero+=(v==0); tot++; }
      int rk=rank23(dv,n); sr+=rk; if(rk<minr)minr=rk;
    }
    printf("16 rows x %4d j values: rank of mixed differences min %d mean %.2f -> separable forms of D[0..22]: at most %d; "
           "fraction of mixed differences that vanish %.4f\n", nj,minr,sr/300,23-minr,(double)zero/tot);
  }
  return 0;
}
