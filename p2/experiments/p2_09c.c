#include <stdio.h>
#include <stdint.h>
typedef uint64_t U;
#define M1 0xBF58476D1CE4E5B9ULL
#define M2 0x94D049BB133111EBULL
static U s=0x2545F4914F6CDD1DULL; static U rnd(void){ s^=s<<13; s^=s>>7; s^=s<<17; return s; }
static U K(U B){ U C=B^(B>>27); return (C*M2)&((1ULL<<23)-1); }
int main(void){ /* per D bit: fraction of mixed differences (16 rows x 1024 j) that are zero in that bit */
  long z[23]={0},tot=0;
  for(int t=0;t<300;t++){ U R0=rnd(); U Kt[16][1024];
    for(int r=0;r<16;r++) for(int j=0;j<1024;j++){ U A=(U)r|((U)r<<30)|((U)j<<20); Kt[r][j]=K(R0+A*M1); }
    for(int r=1;r<16;r++) for(int j=1;j<1024;j++){ U v=Kt[r][j]^Kt[0][j]^Kt[r][0]^Kt[0][0]; tot++;
      for(int b=0;b<23;b++) z[b]+=!((v>>b)&1); } }
  for(int b=0;b<23;b++) printf("D[%d] %.3f%s",b,(double)z[b]/tot,(b%6==5)?"\n":"  "); printf("\n"); }
