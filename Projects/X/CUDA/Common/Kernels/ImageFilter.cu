// =================================================================================================
// Title:      ImageFilter.cu
// Author:     G. Friedrich
// Purpose:    Image filter kernels of the ImageFilter demo.
// Notes:      Pixels are 32 bit values 0x00RRGGBB (byte order B, G, R, X in memory), rows are not
//             padded. Every kernel reads "in" and writes "out" (never the same buffer) and runs one
//             thread per pixel on a 2D grid. Pixels outside the image are clamped to the border.
// =================================================================================================

__device__ __forceinline__ float3 Load(const unsigned int* in, int w, int h, int x, int y)
{
  x = min(max(x, 0), w - 1);
  y = min(max(y, 0), h - 1);
  unsigned int p = in[y * w + x];
  return make_float3((float)((p >> 16) & 0xFF), (float)((p >> 8) & 0xFF), (float)(p & 0xFF));
}

__device__ __forceinline__ unsigned int Pack(float r, float g, float b)
{
  unsigned int ur = (unsigned int)fminf(fmaxf(r + 0.5f, 0.0f), 255.0f);
  unsigned int ug = (unsigned int)fminf(fmaxf(g + 0.5f, 0.0f), 255.0f);
  unsigned int ub = (unsigned int)fminf(fmaxf(b + 0.5f, 0.0f), 255.0f);
  return (ur << 16) | (ug << 8) | ub;
}

__device__ __forceinline__ float Luma(float3 c)
{
  return 0.299f * c.x + 0.587f * c.y + 0.114f * c.z;
}

// Separable Gaussian blur, one direction per launch: dx, dy = (1, 0) or (0, 1).
// weights holds radius + 1 values (center first), normalized on the host.
extern "C" __global__ void blur_pass(const unsigned int* in, unsigned int* out, int w, int h,
                                     const float* weights, int radius, int dx, int dy)
{
  int x = blockIdx.x * blockDim.x + threadIdx.x;
  int y = blockIdx.y * blockDim.y + threadIdx.y;
  if (x >= w || y >= h) return;
  float3 c = Load(in, w, h, x, y);
  float wt = weights[0];
  float r = c.x * wt, g = c.y * wt, b = c.z * wt;
  for (int i = 1; i <= radius; i++) {
    wt = weights[i];
    float3 c1 = Load(in, w, h, x - i * dx, y - i * dy);
    float3 c2 = Load(in, w, h, x + i * dx, y + i * dy);
    r += (c1.x + c2.x) * wt;
    g += (c1.y + c2.y) * wt;
    b += (c1.z + c2.z) * wt;
  }
  out[y * w + x] = Pack(r, g, b);
}

// 3x3 convolution: k holds 9 coefficients row by row. bias is added after the convolution.
// If gray != 0, the result is converted to gray (used by emboss).
extern "C" __global__ void conv3x3(const unsigned int* in, unsigned int* out, int w, int h,
                                   const float* k, float bias, int gray)
{
  int x = blockIdx.x * blockDim.x + threadIdx.x;
  int y = blockIdx.y * blockDim.y + threadIdx.y;
  if (x >= w || y >= h) return;
  float r = 0.0f, g = 0.0f, b = 0.0f;
  for (int j = -1; j <= 1; j++) {
    for (int i = -1; i <= 1; i++) {
      float kv = k[(j + 1) * 3 + (i + 1)];
      float3 c = Load(in, w, h, x + i, y + j);
      r += c.x * kv;
      g += c.y * kv;
      b += c.z * kv;
    }
  }
  if (gray) {
    float l = Luma(make_float3(r, g, b)) + bias;
    out[y * w + x] = Pack(l, l, l);
  } else {
    out[y * w + x] = Pack(r + bias, g + bias, b + bias);
  }
}

// Sobel edge detection on the luminance, gain scales the gradient magnitude.
extern "C" __global__ void sobel(const unsigned int* in, unsigned int* out, int w, int h,
                                 float gain)
{
  int x = blockIdx.x * blockDim.x + threadIdx.x;
  int y = blockIdx.y * blockDim.y + threadIdx.y;
  if (x >= w || y >= h) return;
  float l00 = Luma(Load(in, w, h, x - 1, y - 1));
  float l10 = Luma(Load(in, w, h, x,     y - 1));
  float l20 = Luma(Load(in, w, h, x + 1, y - 1));
  float l01 = Luma(Load(in, w, h, x - 1, y));
  float l21 = Luma(Load(in, w, h, x + 1, y));
  float l02 = Luma(Load(in, w, h, x - 1, y + 1));
  float l12 = Luma(Load(in, w, h, x,     y + 1));
  float l22 = Luma(Load(in, w, h, x + 1, y + 1));
  float gx = (l20 + 2.0f * l21 + l22) - (l00 + 2.0f * l01 + l02);
  float gy = (l02 + 2.0f * l12 + l22) - (l00 + 2.0f * l10 + l20);
  float m = sqrtf(gx * gx + gy * gy) * gain;
  out[y * w + x] = Pack(m, m, m);
}

// Point operations: mode 0 = gray, 1 = invert, 2 = sepia, 3 = posterize (amount = levels).
extern "C" __global__ void point_op(const unsigned int* in, unsigned int* out, int w, int h,
                                    int mode, float amount)
{
  int x = blockIdx.x * blockDim.x + threadIdx.x;
  int y = blockIdx.y * blockDim.y + threadIdx.y;
  if (x >= w || y >= h) return;
  float3 c = Load(in, w, h, x, y);
  unsigned int p;
  if (mode == 0) {
    float l = Luma(c);
    p = Pack(l, l, l);
  } else if (mode == 1) {
    p = Pack(255.0f - c.x, 255.0f - c.y, 255.0f - c.z);
  } else if (mode == 2) {
    p = Pack(0.393f * c.x + 0.769f * c.y + 0.189f * c.z,
             0.349f * c.x + 0.686f * c.y + 0.168f * c.z,
             0.272f * c.x + 0.534f * c.y + 0.131f * c.z);
  } else {
    float s = 255.0f / (amount - 1.0f);
    p = Pack(rintf(c.x / s) * s, rintf(c.y / s) * s, rintf(c.z / s) * s);
  }
  out[y * w + x] = p;
}

// Pixelate: every block of size x size pixels gets the color of its center pixel.
extern "C" __global__ void pixelate(const unsigned int* in, unsigned int* out, int w, int h,
                                    int size)
{
  int x = blockIdx.x * blockDim.x + threadIdx.x;
  int y = blockIdx.y * blockDim.y + threadIdx.y;
  if (x >= w || y >= h) return;
  int sx = (x / size) * size + size / 2;
  int sy = (y / size) * size + size / 2;
  float3 c = Load(in, w, h, sx, sy);
  out[y * w + x] = Pack(c.x, c.y, c.z);
}
