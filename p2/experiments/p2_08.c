/* P2-08: does narrowing i6 = b[31..36] to 5 bits (b[32..36], b[31] fixed) leave d[0..58] constant
   and d[59] affine in the varying bits?  Exact test on the real splitMix64 constants. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
typedef uint64_t U;
#define M2 0x94D049BB133111EBULL
static U s=88172645463325252ULL; static U rnd(void){ s^=s<<7; s^=s>>9; return s; }
int main(void){
  long trials=2000000; long bad6=0,bad5=0,badflip6=0,badflip5=0;
  U vary6=0, vary5=0; /* OR of d differences */
  for(long t=0;t<trials;t++){
    U clo=rnd()&((1ULL<<23)-1), b2330=rnd()&255, b3749=rnd()&((1ULL<<13)-1), w=rnd()&16383;
    U d0=0; int first=1;
    for(int i6=0;i6<64;i6++){
      U b23_36 = b2330 | ((U)i6<<8);                 /* b[23..36] */
      U h = w ^ b23_36;                              /* b[50..63] */
      U b = (h<<50) | (b3749<<37) | (b23_36<<23);
      b |= (clo ^ (b>>27)) & ((1ULL<<23)-1);         /* choose b[0..22] so c_lo = clo */
      U c = b ^ (b>>27);
      if ((c & ((1ULL<<23)-1)) != clo || ((c>>23)&16383)!=w) { printf("setup error\n"); return 1; }
      U d = c*M2;
      if(first){ d0=d; first=0; continue; }
      U diff=d^d0;
      vary6|=diff;
      if(diff & ((1ULL<<58)-1)) bad6++;
      if(((diff>>58)&1) != (U)(i6&1)) badflip6++;
      if((i6&1)==0){                                  /* 5-bit family: b[31] fixed (= 0 here) */
        vary5|=diff;
        if(diff & ((1ULL<<59)-1)) bad5++;
        if(((diff>>59)&1) != (U)((i6>>1)&1)) badflip5++;
      }
    }
  }
  printf("trials %ld bases x 64 i6 values\n",trials);
  printf("6-bit i6: d bits that ever change: lowest=%d  d[0..57] changed in %ld cases; d[58]==i6 bit0 failures %ld\n",
         __builtin_ctzll(vary6),bad6,badflip6);
  printf("5-bit i6: d bits that ever change: lowest=%d  d[0..58] changed in %ld cases; d[59]==i5 bit0 failures %ld\n",
         __builtin_ctzll(vary5),bad5,badflip5);
  return 0;
}
