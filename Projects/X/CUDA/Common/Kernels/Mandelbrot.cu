// =================================================================================================
// Title:      Mandelbrot.cu
// Author:     G. Friedrich
// Purpose:    Mandelbrot kernels of the Mandelbrot demo, in single and double precision.
// Notes:      out receives one 0x00RRGGBB pixel per thread (top down rows).
//             (cx, cy) is the complex value of the image center, scale the step per pixel.
//             y0 is the first row of the strip computed by this launch. The host computes the
//             image in strips, so that no launch runs long enough to trigger the Windows
//             watchdog (TDR) of a display GPU.
// =================================================================================================

__device__ unsigned int Palette(float t)
{
  // Smooth cosine palette, t grows with the escape time
  const float twopi = 6.2831853f;
  float r = 0.5f + 0.5f * __cosf(twopi * (t + 0.00f));
  float g = 0.5f + 0.5f * __cosf(twopi * (t + 0.15f));
  float b = 0.5f + 0.5f * __cosf(twopi * (t + 0.30f));
  return ((unsigned int)(r * 255.0f) << 16) | ((unsigned int)(g * 255.0f) << 8) |
          (unsigned int)(b * 255.0f);
}

extern "C" __global__ void mandel_f32(unsigned int* out, int w, int h, double cx, double cy,
                                      double scale, int maxIter, int y0)
{
  int x = blockIdx.x * blockDim.x + threadIdx.x;
  int y = y0 + blockIdx.y * blockDim.y + threadIdx.y;
  if (x >= w || y >= h) return;
  float cr = (float)(cx + (x - 0.5 * w) * scale);
  float ci = (float)(cy - (y - 0.5 * h) * scale);
  float zr = 0.0f, zi = 0.0f, zr2 = 0.0f, zi2 = 0.0f;
  int i = 0;
  while (i < maxIter && zr2 + zi2 <= 256.0f) {
    zi = 2.0f * zr * zi + ci;
    zr = zr2 - zi2 + cr;
    zr2 = zr * zr;
    zi2 = zi * zi;
    i++;
  }
  unsigned int c = 0;
  if (i < maxIter) {
    float nu = (float)i + 1.0f - __log2f(0.5f * __log2f(zr2 + zi2));
    c = Palette(0.6f + 0.3f * __log2f(nu + 1.0f));
  }
  out[y * w + x] = c;
}

extern "C" __global__ void mandel_f64(unsigned int* out, int w, int h, double cx, double cy,
                                      double scale, int maxIter, int y0)
{
  int x = blockIdx.x * blockDim.x + threadIdx.x;
  int y = y0 + blockIdx.y * blockDim.y + threadIdx.y;
  if (x >= w || y >= h) return;
  double cr = cx + (x - 0.5 * w) * scale;
  double ci = cy - (y - 0.5 * h) * scale;
  double zr = 0.0, zi = 0.0, zr2 = 0.0, zi2 = 0.0;
  int i = 0;
  while (i < maxIter && zr2 + zi2 <= 256.0) {
    zi = 2.0 * zr * zi + ci;
    zr = zr2 - zi2 + cr;
    zr2 = zr * zr;
    zi2 = zi * zi;
    i++;
  }
  unsigned int c = 0;
  if (i < maxIter) {
    float nu = (float)i + 1.0f - __log2f(0.5f * __log2f((float)(zr2 + zi2)));
    c = Palette(0.6f + 0.3f * __log2f(nu + 1.0f));
  }
  out[y * w + x] = c;
}
