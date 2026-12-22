/* Same test for block size k (free bits b[64-k..63]); c_lo = c[0..63-k-27], w = c[64-k-27 .. 36]. */
#include <stdio.h>
#include <stdint.h>
typedef uint64_t U;
#define M2 0x94D049BB133111EBULL
static U s=88172645463325252ULL; static U rnd(void){ s^=s<<7; s^=s>>9; return s; }
int main(void){
  for(int k=13;k<=16;k++){
    int lo=64-k-27;                       /* number of c bits independent of h */
    U lomask=(1ULL<<lo)-1, kmask=(1ULL<<k)-1;
    U v6=0,v5=0; long f6=0,f5=0;
    for(long t=0;t<500000;t++){
      U clo=rnd()&lomask, w=rnd()&kmask, rest=rnd();  /* rest supplies b bits lo..63-k not in i6 */
      U d0=0;
      for(int i6=0;i6<64;i6++){
        U b=0;
        for(int i=lo;i<64-k;i++) if(i<31||i>36) b|=((rest>>i)&1)<<i;
        b|=(U)i6<<31;
        U h=w^((b>>lo)&kmask);            /* c[lo..lo+k-1] = b[lo..] ^ b[lo+27..] = w */
        b|=h<<(64-k);
        b|=(clo^(b>>27))&lomask;
        U c=b^(b>>27);
        if((c&lomask)!=clo||((c>>lo)&kmask)!=w){printf("setup error k=%d\n",k);return 1;}
        U d=c*M2;
        if(i6==0){d0=d;continue;}
        U df=d^d0; v6|=df; if(((df>>58)&1)!=(U)(i6&1)) f6++;
        if(!(i6&1)){ v5|=df; if(((df>>59)&1)!=(U)((i6>>1)&1)) f5++; }
      }
    }
    printf("k=%d: 6-bit i6 lowest changing d bit %d (d[58] affine failures %ld); 5-bit i6 lowest %d (d[59] affine failures %ld)\n",
           k,__builtin_ctzll(v6),f6,__builtin_ctzll(v5),f5);
  }
}
