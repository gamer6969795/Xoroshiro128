"""Write a random Problem 2 instance with a planted seed: python3 make_instance.py out.txt [weyl_index]
The planted seed is (k * golden) XOR silver for Weyl index k (default 12345), so the baseline finds it in [0, 2^n)."""
import random, sys
G, S, MASK = 0x9E3779B97F4A7C15, 0x6A09E667F3BCC909, (1 << 64) - 1
def mix(z):
    z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & MASK
    z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & MASK
    return z ^ (z >> 31)
path = sys.argv[1]; k = int(sys.argv[2]) if len(sys.argv) > 2 else 12345
random.seed(2026)
rows = [random.getrandbits(64) for _ in range(128)]
seed = ((k * G) & MASK) ^ S
x = seed ^ S; lo, hi = mix(x), mix((x + G) & MASK)
t = 0
for j in range(64):
    if (lo >> (63 - j)) & 1: t ^= rows[j]
    if (hi >> (63 - j)) & 1: t ^= rows[64 + j]
with open(path, "w") as f:
    f.write(f"0x{t:016x}\n" + "".join(f"0x{r:016x}\n" for r in rows))
print(f"planted seed 0x{seed:016x} (Weyl index {k})")
