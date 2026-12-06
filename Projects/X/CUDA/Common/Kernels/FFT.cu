// =================================================================================================
// Title:      FFT.cu
// Author:     G. Friedrich
// Purpose:    Kernels of the FFT demo: test signal, radix-2 FFT and spectrum columns.
// Notes:      The FFT is the iterative radix-2 Cooley-Tukey algorithm: fft_prepare applies the
//             Hann window and writes the samples in bit reversed order, then fft_stage runs once
//             for every butterfly size (half = 1, 2, 4, ... n / 2). Every thread computes one
//             butterfly, so a stage needs n / 2 threads.
// =================================================================================================

__device__ __forceinline__ unsigned int Hash(unsigned int x)
{
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 16;
  return x;
}

__device__ __forceinline__ float Tone(double f, double t)
{
  // sin(2 pi f t) with the phase reduced in double precision, so that late samples stay exact
  double x = 2.0 * f * t;
  x -= 2.0 * floor(0.5 * x);
  return sinpif((float)x);
}

// Test signal: 4 tones of known amplitude and optional Gaussian white noise
extern "C" __global__ void make_signal(float* out, int n, float fs, unsigned int seed, float noise)
{
  int i = blockIdx.x * blockDim.x + threadIdx.x;
  if (i >= n) return;
  double t = (double)i / (double)fs;
  float s = 1.000f * Tone(440.0, t)
          + 0.300f * Tone(1000.0, t)
          + 0.050f * Tone(5000.0, t)
          + 0.002f * Tone(12345.0, t);
  if (noise > 0.0f) {
    // Box-Muller transform of two hashed uniform numbers
    float u1 = ((float)(Hash(2u * i + seed * 0x9E3779B9u) >> 8) + 1.0f) * (1.0f / 16777217.0f);
    float u2 = (float)(Hash(2u * i + 1u + seed * 0x9E3779B9u) >> 8) * (1.0f / 16777216.0f);
    s += noise * sqrtf(-2.0f * __logf(u1)) * cospif(2.0f * u2);
  }
  out[i] = s;
}

// Hann window and bit reversed order: out[rev(i)] = (in[i] * w(i), 0)
extern "C" __global__ void fft_prepare(const float* in, float2* out, int n, int logn)
{
  int i = blockIdx.x * blockDim.x + threadIdx.x;
  if (i >= n) return;
  float w = 0.5f - 0.5f * cospif(2.0f * (float)i / (float)n);
  unsigned int r = __brev((unsigned int)i) >> (32 - logn);
  out[r] = make_float2(in[i] * w, 0.0f);
}

// One radix-2 stage, half = distance of the butterfly partners
extern "C" __global__ void fft_stage(float2* data, int n, int half)
{
  int k = blockIdx.x * blockDim.x + threadIdx.x;
  if (k >= (n >> 1)) return;
  int pos = k & (half - 1);
  int i = ((k - pos) << 1) + pos;
  int j = i + half;
  float s, c;
  sincospif(-(float)pos / (float)half, &s, &c);         // Twiddle exp(-i pi pos / half)
  float2 a = data[i];
  float2 b = data[j];
  float2 t = make_float2(b.x * c - b.y * s, b.x * s + b.y * c);
  data[i] = make_float2(a.x + t.x, a.y + t.y);
  data[j] = make_float2(a.x - t.x, a.y - t.y);
}

// Magnitude in dB of the first "bins" values. scale = 2 / sum of the window = amplitude scale.
extern "C" __global__ void fft_db(const float2* in, float* out, int bins, float scale)
{
  int k = blockIdx.x * blockDim.x + threadIdx.x;
  if (k >= bins) return;
  float m = hypotf(in[k].x, in[k].y) * scale;
  out[k] = 20.0f * log10f(fmaxf(m, 1e-12f));
}

// Peak of the bins that fall on each screen column, so no peak is lost when bins > width
extern "C" __global__ void spectrum_columns(const float* db, float* cols, int bins, int width)
{
  int c = blockIdx.x * blockDim.x + threadIdx.x;
  if (c >= width) return;
  int b0 = (int)(((long long)c * bins) / width);
  int b1 = (int)(((long long)(c + 1) * bins) / width);
  if (b1 <= b0) b1 = b0 + 1;
  float m = -1000.0f;
  for (int b = b0; b < b1; b++) m = fmaxf(m, db[b]);
  cols[c] = m;
}
