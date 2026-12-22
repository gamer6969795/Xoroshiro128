// Problem 2 GPU brute force: baseline (16 lookups/seed) vs pq-pack (one packed lookup pass per mixer output).
#include <cstdio>
#include <cstdint>
#include <vector>
#include <random>
#include <algorithm>
#define GOLD 0x9E3779B97F4A7C15ULL
#define SILV 0x6A09E667F3BCC909ULL
__host__ __device__ inline uint64_t mix(uint64_t z) {
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL; z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL; return z ^ (z >> 31); }
__device__ inline uint64_t full(const uint64_t* T, uint64_t lo, uint64_t hi) {   // exact 64-constraint check
  uint64_t a = 0;
  for (int i = 0; i < 8; i++) a ^= __ldg(&T[i * 256 + ((lo >> (8 * i)) & 255)]) ^ __ldg(&T[(8 + i) * 256 + ((hi >> (8 * i)) & 255)]);
  return a; }
__device__ inline void emit(uint64_t s, uint64_t* out, unsigned* n) { unsigned p = atomicAdd(n, 1u); if (p < 1024) out[p] = s; }

// Baseline: 16 x 256 u32 tables (low 32 constraints) in shared memory, 16 lookups per seed.
__global__ void k_base(uint64_t k0, unsigned per, const uint32_t* t32, const uint64_t* T, uint64_t tgt, uint64_t* out, unsigned* n) {
  extern __shared__ uint32_t sh[];
  for (int i = threadIdx.x; i < 16 * 256; i += blockDim.x) sh[i] = t32[i];
  __syncthreads();
  uint64_t x = (k0 + (uint64_t)(blockIdx.x * blockDim.x + threadIdx.x) * per) * GOLD, lo = mix(x);
  for (unsigned i = 0; i < per; i++) {
    uint64_t hi = mix(x + GOLD); uint32_t a = 0;
#pragma unroll
    for (int b = 0; b < 8; b++) a ^= sh[b * 256 + ((lo >> (8 * b)) & 255)] ^ sh[(8 + b) * 256 + ((hi >> (8 * b)) & 255)];
    if (a == (uint32_t)tgt && full(T, lo, hi) == tgt) emit(x ^ SILV, out, n);
    lo = hi; x += GOLD;
  }
}
// pq-pack: each table entry = 16 constraints of w-as-lo (low half) | 16 of w-as-hi (high half); CH-bit chunks.
template <int CH> __global__ void k_pq(uint64_t k0, unsigned per, const uint32_t* tpq, const uint64_t* T, uint64_t tgt, uint64_t* out, unsigned* n) {
  constexpr int NCH = (64 + CH - 1) / CH;
  extern __shared__ uint32_t sh[];
  for (int i = threadIdx.x; i < NCH << CH; i += blockDim.x) sh[i] = tpq[i];
  __syncthreads();
  auto look = [&](uint64_t w) { uint32_t a = 0;
#pragma unroll
    for (int c = 0; c < NCH; c++) a ^= sh[(c << CH) + ((w >> (CH * c)) & ((1u << CH) - 1))];
    return a; };
  const uint32_t t16 = (uint32_t)tgt & 0xFFFF;
  uint64_t x = (k0 + (uint64_t)(blockIdx.x * blockDim.x + threadIdx.x) * per) * GOLD, w = mix(x);
  uint32_t pq = look(w);
  for (unsigned i = 0; i < per; i++) {
    uint64_t w1 = mix(x + GOLD); uint32_t pq1 = look(w1);
    if (((pq ^ (pq1 >> 16)) & 0xFFFF) == t16 && full(T, w, w1) == tgt) emit(x ^ SILV, out, n);
    w = w1; pq = pq1; x += GOLD;
  }
}

int main() {
  std::mt19937_64 r(2026); uint64_t rows[128]; for (auto& v : rows) v = r();
  const uint64_t kPlant = 123456789, xP = kPlant * GOLD;
  uint64_t lo = mix(xP), hi = mix(xP + GOLD), tgt = 0;
  for (int b = 0; b < 64; b++) { if ((lo >> b) & 1) tgt ^= rows[63 - b]; if ((hi >> b) & 1) tgt ^= rows[127 - b]; }
  std::vector<uint64_t> T(16 * 256); std::vector<uint32_t> t32(16 * 256);
  for (int byte = 0; byte < 16; byte++) for (int v = 0; v < 256; v++) { uint64_t a = 0;
    for (int t = 0; t < 8; t++) if ((v >> t) & 1) a ^= rows[(byte < 8 ? 0 : 64) + 63 - ((byte & 7) * 8 + t)];
    T[byte * 256 + v] = a; t32[byte * 256 + v] = (uint32_t)a; }
  auto pqtab = [&](int ch) { int nch = (64 + ch - 1) / ch; std::vector<uint32_t> t(nch << ch);
    for (int c = 0; c < nch; c++) for (int v = 0; v < (1 << ch); v++) { uint64_t p = 0, q = 0;
      for (int b = 0; b < ch; b++) { int bit = c * ch + b; if (bit < 64 && ((v >> b) & 1)) { p ^= rows[63 - bit]; q ^= rows[127 - bit]; } }
      t[(c << ch) + v] = (uint32_t)(p & 0xFFFF) | (uint32_t)(q & 0xFFFF) << 16; }
    return t; };
  auto up = [](const void* h, size_t b) { void* d; cudaMalloc(&d, b); cudaMemcpy(d, h, b, cudaMemcpyHostToDevice); return d; };
  uint64_t* dT = (uint64_t*)up(T.data(), T.size() * 8); uint32_t* d32 = (uint32_t*)up(t32.data(), t32.size() * 4);
  auto t8 = pqtab(8), t11 = pqtab(11);
  uint32_t* d8 = (uint32_t*)up(t8.data(), t8.size() * 4); uint32_t* d11 = (uint32_t*)up(t11.data(), t11.size() * 4);
  uint64_t* dout; unsigned* dn; cudaMalloc(&dout, 1024 * 8); cudaMalloc(&dn, 4);
  cudaFuncSetAttribute(k_pq<11>, cudaFuncAttributeMaxDynamicSharedMemorySize, (int)(t11.size() * 4));
  cudaDeviceProp pr; cudaGetDeviceProperties(&pr, 0);
  const int THR = 256, BLK = pr.multiProcessorCount * 8; const unsigned PER = 1u << 12;
  const uint64_t perLaunch = (uint64_t)THR * BLK * PER, total = perLaunch * (((1ULL << 36) + perLaunch - 1) / perLaunch);
  printf("GPU: %s (%d SMs), %.3g seeds per run, planted Weyl index %llu\n", pr.name, pr.multiProcessorCount, (double)total, (unsigned long long)kPlant);
  const char* names[3] = {"baseline (16 lookups)", "pq-pack 8-bit chunks (8 lookups)", "pq-pack 11-bit chunks (6 lookups)"};
  double gs[3];
  for (int v = 0; v < 3; v++) {
    double best = 1e30; unsigned cnt = 0; std::vector<uint64_t> found;
    for (int rep = 0; rep < 4; rep++) {                         // rep 0 = warm-up
      cudaMemset(dn, 0, 4); cudaEvent_t a, b; cudaEventCreate(&a); cudaEventCreate(&b); cudaEventRecord(a);
      for (uint64_t k0 = 0; k0 < total; k0 += perLaunch) {
        if (v == 0) k_base<<<BLK, THR, 16 * 256 * 4>>>(k0, PER, d32, dT, tgt, dout, dn);
        if (v == 1) k_pq<8><<<BLK, THR, t8.size() * 4>>>(k0, PER, d8, dT, tgt, dout, dn);
        if (v == 2) k_pq<11><<<BLK, THR, t11.size() * 4>>>(k0, PER, d11, dT, tgt, dout, dn);
      }
      cudaEventRecord(b); cudaEventSynchronize(b); float ms; cudaEventElapsedTime(&ms, a, b);
      if (rep) best = std::min(best, (double)ms);
      cudaMemcpy(&cnt, dn, 4, cudaMemcpyDeviceToHost);
    }
    cudaError_t e = cudaGetLastError(); if (e) { printf("CUDA error: %s\n", cudaGetErrorString(e)); return 1; }
    found.resize(std::min(cnt, 1024u)); cudaMemcpy(found.data(), dout, found.size() * 8, cudaMemcpyDeviceToHost);
    bool ok = std::count(found.begin(), found.end(), xP ^ SILV) == 1;
    gs[v] = total / best / 1e6;
    printf("%-36s %8.1f GSPS  solutions %u  planted seed %s  speedup %.2fx\n", names[v], gs[v], cnt, ok ? "FOUND" : "MISSING!", gs[v] / gs[0]);
  }
}
