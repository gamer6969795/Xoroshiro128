# Where Minecraft 26.3 uses xoroshiro (and what leaks)

Mapped 2026-12-24 from a decompiled 26.3 source tree (github.com/0khs/minecraft_source_26.3), read only; nothing is copied here. Class names are given so anyone can check them in their own decompile.

Notation: `xs(s)` = xSetSeed (mix13 of s^SILVER and s^SILVER+GOLDEN). `X(lo,hi)` = raw state, no mixing. `out` = one 64-bit output.

## Which RNG each system uses

| System | RNG | Seeded by |
| --- | --- | --- |
| Terrain noise, biomes (climate noises) | xoroshiro | world seed → `xs(seed)` → 2 outputs (A,B) = world positional factory; each noise = `X(md5(name) ^ (A,B))`, then octaves fork from it |
| **Ore veins** (copper/iron veins) | xoroshiro | factory "minecraft:ore" = 2 outputs of `X(md5("minecraft:ore") ^ (A,B))` = (L,H); per block `X(posSeed(x,y,z) ^ L, H)`, nextFloat ×2-3 |
| **Bedrock floor/roof, deepslate transition** | xoroshiro | factories "bedrock_floor", "bedrock_roof", "deepslate" (same chain); per block 1 nextFloat vs a linear gradient |
| Aquifers, surface (snow, clay bands, terracotta) | xoroshiro | factories "aquifer", noise random at (x,0,z), "clay_bands" |
| **Decoration / features** (trees, ores, plants…) | xoroshiro inside WorldgenRandom | `xs(worldSeed)`, a = nextLongJ\|1, b = nextLongJ\|1, deco = (a·x + b·z) ^ worldSeed; each feature `xs(deco + index + 10000·step)` |
| Worldgen region random | xoroshiro | factory "worldgen_region_random" at chunk centre |
| Loot (chests, mobs) | xoroshiro | `X(mix13 of (xs-unmixed(worldSeed) ^ md5(loot table id)))` per sequence, advanced on use |
| Potent sulfur geysers (new block) | xoroshiro | `xs(worldSeed ^ 0xFFFFFFFFCA1DE12A)` → positional `at(pos)` |
| Structures (placement, pieces), carvers, slime chunks, end spikes, geodes, desert pyramid | **legacy Java LCG**, not xoroshiro | — |

posSeed(x,y,z) is the old Mth.getSeed hash: s = (x·3129871) ^ (z·116129781) ^ y; s = s·s·42317861 + s·11; return s >> 16.

## What an observation gives you

- **Positional factories (ore veins, bedrock, deepslate):** every block is the *first output* of state (posSeed ^ L, H) with the same secret 128-bit (L,H) for the whole world. Observing a block gives a comparison on the top 24 bits of `rotl(posSeed^L + H, 17) + (posSeed^L)`. Many blocks → many relations on one fixed 128-bit unknown. This is the bedrock-cracking setting.
- **Chain from those factories back to the world seed** (all steps are "state from 2 consecutive outputs", task 1):
  1. (L,H) are 2 consecutive outputs of `X(md5(name) ^ (A,B))` → recover that state → xor md5 → (A,B).
  2. (A,B) are 2 consecutive outputs of `xs(worldSeed)` → recover the state → unmix → world seed.
  So recovering (L,H) from bedrock or ore veins gives the world seed with two runs of a two-output inverter.
- **Decoration and features:** outputs reach the world only as top bits (nextInt via top 31 bits, nextFloat top 24, nextBoolean top bit, nextLongJ top 32+32). This is Problem 1's setting (decoration seed → world seed).
- **Loot:** each loot table is its own sequence from world seed and table id; outputs are consumed by item rolls (counts, enchantments), i.e. small nextInt/nextFloat values.

## What this says about the three tasks

1. **State from 2 consecutive outputs** is the step every chain above ends in (twice for bedrock/ore veins). Highest practical value.
2. **State from many truncated outputs** is the per-world factory problem in disguise: bedrock and ore-vein blocks give many truncated observations of one (L,H). (Each block is a *different* first output, not consecutive ones, but all are affine in the same unknown up to the carry in posSeed^L + H.)
3. **World seed from chunk seeds at known positions** applies to decoration seeds; adjacent chunks give a·Δx + b·Δz differences.
