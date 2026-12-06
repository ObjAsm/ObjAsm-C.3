// =================================================================================================
// Title:      Basic.cu
// Author:     G. Friedrich
// Purpose:    Simple kernels for the DeviceInfo and Benchmark demos.
// Notes:      Compile with Make_PTX.cmd. The PTX is embedded as a resource in the demos.
// =================================================================================================

#define TILE 16

// y[i] = a * x[i] + y[i]
extern "C" __global__ void saxpy(int n, float a, const float* __restrict__ x, float* __restrict__ y)
{
  for (int i = blockIdx.x * blockDim.x + threadIdx.x; i < n; i += blockDim.x * gridDim.x)
    y[i] = a * x[i] + y[i];
}

// Partial sums: every block writes the sum of its part of the input to out[blockIdx.x].
// blockDim.x must be 256.
extern "C" __global__ void reduce_sum(const float* __restrict__ in, float* __restrict__ out, int n)
{
  __shared__ float s[256];
  float sum = 0.0f;
  for (int i = blockIdx.x * blockDim.x + threadIdx.x; i < n; i += blockDim.x * gridDim.x)
    sum += in[i];
  s[threadIdx.x] = sum;
  __syncthreads();
  for (int k = blockDim.x / 2; k > 0; k >>= 1) {
    if (threadIdx.x < k) s[threadIdx.x] += s[threadIdx.x + k];
    __syncthreads();
  }
  if (threadIdx.x == 0) out[blockIdx.x] = s[0];
}

// C = A * B for square row major matrices. n must be a multiple of TILE, blocks are TILE x TILE.
extern "C" __global__ void sgemm(int n, const float* __restrict__ A, const float* __restrict__ B,
                                 float* __restrict__ C)
{
  __shared__ float As[TILE][TILE];
  __shared__ float Bs[TILE][TILE];
  int row = blockIdx.y * TILE + threadIdx.y;
  int col = blockIdx.x * TILE + threadIdx.x;
  float sum = 0.0f;
  for (int t = 0; t < n; t += TILE) {
    As[threadIdx.y][threadIdx.x] = A[row * n + t + threadIdx.x];
    Bs[threadIdx.y][threadIdx.x] = B[(t + threadIdx.y) * n + col];
    __syncthreads();
    #pragma unroll
    for (int k = 0; k < TILE; k++) sum += As[threadIdx.y][k] * Bs[k][threadIdx.x];
    __syncthreads();
  }
  C[row * n + col] = sum;
}
