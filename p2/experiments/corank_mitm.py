# Does the corank trick stack with the meet-in-the-middle (xsetseed-research)?
# MITM left-table entries know d = lo before the final xorshift (lo = d ^ d>>31) except the top
# UNK bits d[64-UNK..63], which vary across the bases sharing the table (UNK=5 for 6-bit i6, 4 for 5-bit).
# A constraint combination that involves only lo, and only known d bits, can prune left entries,
# which cuts probe work (one probe per left entry x right row) by 2 per independent such form.
import random
def rank_rows(rows):
    rows=[r for r in rows]; r=0; basis=[]
    for v in rows:
        for b in basis: v=min(v,v^b)
        if v: basis.append(v)
    return basis
def solve(trials=4000,UNK=5,seed=1):
    random.seed(seed); hist_d={}; hist_k={}
    for _ in range(trials):
        cols=[random.getrandbits(64) for _ in range(128)]   # cols[j]: constraint mask for output bit j (lo 0..63, hi 64..127), bit index = lo/hi bit
        # constraint i as a 128-bit vector over output bits: lo part / hi part
        cons=[]
        for i in range(64):
            lo=sum(((cols[j]>>i)&1)<<j for j in range(64)); hi=sum(((cols[64+j]>>i)&1)<<j for j in range(64))
            cons.append((lo,hi))
        # combinations (over 64 constraints) cancelling hi: left kernel of the 64x64 hi-matrix
        # Gaussian elimination on augmented [hi | id]
        aug=[(h,1<<i,l) for i,(l,h) in enumerate(cons)]
        piv=[]; rest=[]
        for h,c,l in aug:
            for ph,pc,pl in piv:
                if h & (ph & -ph): h^=ph; c^=pc; l^=pl
            if h: 
                # keep reduced: eliminate this pivot from existing
                p=h&-h; piv=[(ph^h,pc^c,pl^l) if ph&p else (ph,pc,pl) for ph,pc,pl in piv]; piv.append((h,c,l))
            else: rest.append(l)          # lo-only form, as mask over lo bits
        d=len(rank_rows(rest)); hist_d[d]=hist_d.get(d,0)+1
        # map lo-form to d-form: lo = d ^ (d>>31) => lo_j = d_j ^ d_{j+31}; form sum f_j lo_j = sum_j f_j d_j + f_j d_{j+31}
        dforms=[]
        for f in rest:
            g=f
            for j in range(33): 
                if (f>>j)&1: g^= 1<<(j+31)
            dforms.append(g)
        top=((1<<UNK)-1)<<(64-UNK)
        # dimension of span(dforms) intersect {forms vanishing on top bits}
        B=rank_rows(dforms); ntop=len(rank_rows([b&top for b in B]))
        k=len(B)-ntop; hist_k[k]=hist_k.get(k,0)+1
    return hist_d,hist_k
for UNK in (5,4):
    hd,hk=solve(UNK=UNK)
    n=sum(hd.values())
    print(f"UNK={UNK}: corank d dist {dict(sorted((k,round(v/n,3)) for k,v in hd.items()))}")
    print(f"        usable left-prune forms k dist {dict(sorted((k,round(v/n,3)) for k,v in hk.items()))}, mean speedup {sum(v*2**k for k,v in hk.items())/n:.4f}x")
