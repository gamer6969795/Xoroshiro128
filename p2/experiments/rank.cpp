// Count primary forms after eliminating the unknown d cols (5 for 6-bit i6, 4 for 5-bit) and D[24..63],
// using the solver's own elimination, over random full-rank 64x128 instances (columns = output bits of (d,D)).
#include <cstdio>
#include <cstdint>
#include <vector>
using namespace std; typedef uint64_t U;
static U s=0x9E3779B97F4A7C15ULL; static U rnd(){ s^=s<<13; s^=s>>7; s^=s<<17; return s; }
struct P { U col[128]; vector<U> forms;
  void elim(int i){ for(size_t j=0;j<forms.size();j++) if(__builtin_parityll(forms[j]&col[i])){ U v=forms[j];
      forms.erase(forms.begin()+j); for(auto&w:forms) if(__builtin_parityll(w&col[i])) w^=v; return; } }
  int run(int dlo){ forms.clear(); for(int i=0;i<64;i++) forms.push_back(1ULL<<i);
    for(int i=dlo;i<64;i++) elim(i); for(int i=24;i<64;i++) elim(64+i); return forms.size(); } };
int main(){ int h19[70]={0},h20[70]={0}; for(int t=0;t<20000;t++){ P p; for(int i=0;i<128;i++) p.col[i]=rnd();
    h19[p.run(59)]++; h20[p.run(60)]++; }
  for(int k=0;k<70;k++) if(h19[k]||h20[k]) printf("forms=%d: 6-bit i6 %d instances, 5-bit i6 %d instances\n",k,h19[k],h20[k]); }
