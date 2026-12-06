// =================================================================================================
// Title:      NeuralNet.cu
// Author:     G. Friedrich
// Purpose:    Kernels of the NeuralNet demo: a 2-32-32-1 perceptron (tanh hidden layers, sigmoid
//             output) trained with full batch gradient descent and Adam, plus a kernel that draws
//             the decision map.
// Notes:      Only the inner loops over k are unrolled: unrolling both loops of the 32 x 32 layer
//             makes the PTX more than 1 MB large.
//             Parameter layout (NP floats): W1[H][2], b1[H], W2[H][H], b2[H], W3[H], b3.
//             Samples are (x, y, label) triples, label 0 or 1.
//             train_step: one thread per sample computes forward and backward pass. The gradients
//             are summed per warp with shuffles, per block in shared memory and over all blocks
//             with global atomics into grads[]. grads[NP] receives the mean loss and grads[NP + 1]
//             the accuracy.
//             adam_update: one thread per parameter, also clears grads[] for the next step and
//             copies loss and accuracy to stats[0..1].
// =================================================================================================

#define H   32
#define OW1 0
#define OB1 (OW1 + 2 * H)
#define OW2 (OB1 + H)
#define OB2 (OW2 + H * H)
#define OW3 (OB2 + H)
#define OB3 (OW3 + H)
#define NP  (OB3 + 1)

__device__ __forceinline__ void Accum(float* sGrad, int index, float value)
{
  #pragma unroll
  for (int ofs = 16; ofs > 0; ofs >>= 1) value += __shfl_down_sync(0xFFFFFFFFu, value, ofs);
  if ((threadIdx.x & 31) == 0) atomicAdd(&sGrad[index], value);
}

extern "C" __global__ void train_step(const float* params, float* grads, const float* data, int n)
{
  __shared__ float sP[NP];
  __shared__ float sG[NP + 2];
  for (int i = threadIdx.x; i < NP; i += blockDim.x) sP[i] = params[i];
  for (int i = threadIdx.x; i < NP + 2; i += blockDim.x) sG[i] = 0.0f;
  __syncthreads();

  // Threads beyond n take part in the warp sums with a weight of zero
  int s = blockIdx.x * blockDim.x + threadIdx.x;
  float valid = (s < n) ? 1.0f : 0.0f;
  s = min(s, n - 1);
  float x0 = data[3 * s], x1 = data[3 * s + 1], t = data[3 * s + 2];

  // Forward pass
  float h1[H], h2[H];
  #pragma unroll
  for (int j = 0; j < H; j++)
    h1[j] = tanhf(sP[OW1 + 2 * j] * x0 + sP[OW1 + 2 * j + 1] * x1 + sP[OB1 + j]);
  #pragma unroll 1
  for (int j = 0; j < H; j++) {
    float a = sP[OB2 + j];
    #pragma unroll
    for (int k = 0; k < H; k++) a += sP[OW2 + j * H + k] * h1[k];
    h2[j] = tanhf(a);
  }
  float z = sP[OB3];
  #pragma unroll
  for (int k = 0; k < H; k++) z += sP[OW3 + k] * h2[k];
  float y = 1.0f / (1.0f + __expf(-z));

  // Binary cross entropy, mean over all samples: dL/dz = (y - t) / n
  float inv = valid / (float)n;
  float yc = fminf(fmaxf(y, 1e-7f), 1.0f - 1e-7f);
  float loss = -(t * __logf(yc) + (1.0f - t) * __logf(1.0f - yc)) * inv;
  float hit = ((y > 0.5f) == (t > 0.5f)) ? inv : 0.0f;
  float dz = (y - t) * inv;

  // Backward pass
  Accum(sG, NP, loss);
  Accum(sG, NP + 1, hit);
  Accum(sG, OB3, dz);
  float d2[H];
  #pragma unroll
  for (int k = 0; k < H; k++) {
    Accum(sG, OW3 + k, dz * h2[k]);
    d2[k] = dz * sP[OW3 + k] * (1.0f - h2[k] * h2[k]);
  }
  float d1[H];
  #pragma unroll
  for (int k = 0; k < H; k++) d1[k] = 0.0f;
  #pragma unroll 1
  for (int j = 0; j < H; j++) {
    Accum(sG, OB2 + j, d2[j]);
    #pragma unroll
    for (int k = 0; k < H; k++) {
      Accum(sG, OW2 + j * H + k, d2[j] * h1[k]);
      d1[k] += d2[j] * sP[OW2 + j * H + k];
    }
  }
  #pragma unroll
  for (int k = 0; k < H; k++) {
    float d = d1[k] * (1.0f - h1[k] * h1[k]);
    Accum(sG, OB1 + k, d);
    Accum(sG, OW1 + 2 * k, d * x0);
    Accum(sG, OW1 + 2 * k + 1, d * x1);
  }
  __syncthreads();
  for (int i = threadIdx.x; i < NP + 2; i += blockDim.x) atomicAdd(&grads[i], sG[i]);
}

// Adam: b1t = beta1^t, b2t = beta2^t of the current step t (computed on the host)
extern "C" __global__ void adam_update(float* params, float* grads, float* m, float* v,
                                       float lr, float b1t, float b2t, float* stats)
{
  int i = blockIdx.x * blockDim.x + threadIdx.x;
  if (i < NP) {
    float g = grads[i];
    float mi = 0.9f * m[i] + 0.1f * g;
    float vi = 0.999f * v[i] + 0.001f * g * g;
    m[i] = mi;
    v[i] = vi;
    float mh = mi / (1.0f - b1t);
    float vh = vi / (1.0f - b2t);
    params[i] -= lr * mh / (sqrtf(vh) + 1e-8f);
    grads[i] = 0.0f;
  } else if (i == NP) {
    stats[0] = grads[NP];
    stats[1] = grads[NP + 1];
    grads[NP] = 0.0f;
    grads[NP + 1] = 0.0f;
  }
}

// Decision map: probability of class 1 for every pixel, blended between two colors with a dark
// line at p = 0.5. Pixel (px, py) is the point ((px - w / 2) * scale, (h / 2 - py) * scale).
extern "C" __global__ void render_map(const float* params, unsigned int* out, int w, int h,
                                      float scale)
{
  __shared__ float sP[NP];
  int tid = threadIdx.y * blockDim.x + threadIdx.x;
  for (int i = tid; i < NP; i += blockDim.x * blockDim.y) sP[i] = params[i];
  __syncthreads();
  int px = blockIdx.x * blockDim.x + threadIdx.x;
  int py = blockIdx.y * blockDim.y + threadIdx.y;
  if (px >= w || py >= h) return;
  float x0 = (px - 0.5f * w) * scale;
  float x1 = (0.5f * h - py) * scale;
  float h1[H];
  #pragma unroll
  for (int j = 0; j < H; j++)
    h1[j] = tanhf(sP[OW1 + 2 * j] * x0 + sP[OW1 + 2 * j + 1] * x1 + sP[OB1 + j]);
  float z = sP[OB3];
  #pragma unroll 1
  for (int j = 0; j < H; j++) {
    float a = sP[OB2 + j];
    #pragma unroll
    for (int k = 0; k < H; k++) a += sP[OW2 + j * H + k] * h1[k];
    z += sP[OW3 + j] * tanhf(a);
  }
  float p = 1.0f / (1.0f + __expf(-z));
  // Class 0 = warm, class 1 = cold, darker near the decision boundary
  float r = 250.0f + (150.0f - 250.0f) * p;
  float g = 200.0f + (190.0f - 200.0f) * p;
  float b = 150.0f + (250.0f - 150.0f) * p;
  float e = fminf(fabsf(p - 0.5f) * 12.0f, 1.0f);
  float f = 0.45f + 0.55f * e;
  out[py * w + px] = ((unsigned int)(r * f) << 16) | ((unsigned int)(g * f) << 8) |
                      (unsigned int)(b * f);
}
