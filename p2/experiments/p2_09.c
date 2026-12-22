/* P2-09: (1) how a block's 2^14 seeds collapse onto right-branch probes (rows vs mids);
   (2) whether any linear form of the probe output D[0..22] is affine in the mid value,
       which a third meet-in-the-middle layer (sort/coset lookup instead of enumeration) would need. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
typedef uint64_t U;
#define M1 0xBF58476D1CE4E5B9ULL
#define M2 0x94D049BB133111EBULL
#define GOLD 0x9E3779B97F4A7C15ULL
static U s=0x2545F4914F6CDD1DULL; static U rnd(void){ s^=s<<13; s^=s>>7; s^=s<<17; return s; }
static U inv64(U a){ U x=a; for(int i=0;i<6;i++) x*=2-a*x; return x; }
static int cmpu(const void*a,const void*b){U x=*(U*)a,y=*(U*)b;return x<y?-1:x>y;}
static U Dlo(U B){ U C=(B^(B>>27)); return (C*M2)&((1ULL<<23)-1); }   /* D[0..22] from B[0..49] */
/* GF(2) rank of a set of 23-bit vectors */
static int rank23(U *v,long n){ U basis[64]={0}; int r=0;
  for(long i=0;i<n;i++){ U x=v[i]; for(int b=22;b>=0&&x;b--) if((x>>b)&1){ if(!basis[b]){basis[b]=x;r++;x=0;} else x^=basis[b]; } }
  return r; }
int main(void){
  U I1=inv64(M1), L50=(1ULL<<50)-1;
  /* ---- (1) collapse structure ---- */
  double tot=0, permid=0; int nb=400;
  static U pr[16384], tmp[16];
  for(int t=0;t<nb;t++){
    U b0=rnd()&L50; int n=0; double pm=0;
    for(int mid=0;mid<1024;mid++){
      int m=0;
      for(int row=0;row<16;row++){
        U u=((U)row<<10)|mid;                 /* a[50..63] */
        /* choose a with top 14 bits u and low 50 bits from a0 = b0*I1 (low 50 bits of a fixed in a block) */
        U a=((b0*I1)&L50)|(u<<50);
        U x=a^(a>>30)^(a>>60), X=x+GOLD, A=X^(X>>30), B=(A*M1)&L50;
        pr[n++]=B; tmp[m++]=B;
      }
      qsort(tmp,16,8,cmpu); int dm=1; for(int i=1;i<16;i++) dm+=tmp[i]!=tmp[i-1]; pm+=dm;
    }
    qsort(pr,n,8,cmpu); int d=1; for(int i=1;i<n;i++) d+=pr[i]!=pr[i-1];
    tot+=d; permid+=pm/1024;
  }
  printf("(1) %d blocks: distinct probes per block %.1f (collapse %.2fx); distinct probes per mid over its 16 rows %.3f\n",
         nb,tot/nb,16384.0/(tot/nb),permid/nb);

  /* ---- (2) affine forms of D[0..22] in the mid value ----
     For a fixed block and row, K(mid) = D[0..22]. A linear form l is affine on a set of mid bits S iff
     l is orthogonal to every second derivative K(m)^K(m^e_i)^K(m^e_j)^K(m^e_i^e_j), i,j in S.
     Number of affine forms = 23 - rank(second derivatives). */
  int sets[4][2]={{0,10},{0,5},{5,10},{0,3}}; const char *nm[4]={"all 10 mid bits","mid bits 0-4","mid bits 5-9","mid bits 0-2"};
  static U dv[1024*45];
  for(int si=0;si<4;si++){
    int lo=sets[si][0],hi=sets[si][1]; int minr=99,maxr=0; double sr=0;
    for(int t=0;t<200;t++){
      U b0=rnd()&L50; int row=rnd()&15; U K[1024];
      for(int mid=0;mid<1024;mid++){ U u=((U)row<<10)|mid; U a=((b0*I1)&L50)|(u<<50);
        U x=a^(a>>30)^(a>>60), X=x+GOLD, A=X^(X>>30); K[mid]=Dlo(A*M1); }
      long n=0;
      for(int m=0;m<1024;m++) for(int i=lo;i<hi;i++) for(int j=i+1;j<hi;j++)
        dv[n++]=K[m]^K[m^(1<<i)]^K[m^(1<<j)]^K[m^(1<<i)^(1<<j)];
      int r=rank23(dv,n); sr+=r; if(r<minr)minr=r; if(r>maxr)maxr=r;
    }
    printf("(2) %-16s: rank of second derivatives over 200 blocks min %d max %d mean %.2f -> at most %d affine forms of D[0..22]\n",
           nm[si],minr,maxr,sr/200,23-minr);
  }
  return 0;
}
