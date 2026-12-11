/*
 * mul.c - Matrix multiply C = A * B
 *
 * Each multiply function must have a prototype of the form:
 * void mul(int M, int N, int A[N][M], int B[M][N], int C[N][N]);
 *
 * A multiply function is evaluated by counting the number of misses
 * on a 1KB direct mapped cache with a block size of 32 bytes.
 */
#include <stdio.h>
#include "cachelab.h"

int is_correct(int M, int N, int A[N][M], int B[M][N], int C[N][N]);

char mul_submit_desc[] = "Multiply submission";
void mul_submit(int M, int N, int A[N][M], int B[M][N], int C[N][N])
{
    int i, j, k, ii;
    int a0, a1, a2, a3, a4, a5, a6, a7;
    int c0, c1, c2, c3, c4, c5, c6, c7;

    for (i = 0; i < N; i += 8) {
        for (j = 0; j < N; j += 8) {
            for (ii = i; ii < i + 8 && ii < N; ii++) {
                c0 = c1 = c2 = c3 = c4 = c5 = c6 = c7 = 0;

                for (k = 0; k < M; k += 8) {
                    a0 = A[ii][k+0];
                    a1 = A[ii][k+1];
                    a2 = A[ii][k+2];
                    a3 = A[ii][k+3];
                    a4 = A[ii][k+4];
                    a5 = A[ii][k+5];
                    a6 = A[ii][k+6];
                    a7 = A[ii][k+7];

                    c0 += a0*B[k+0][j+0] + a1*B[k+1][j+0] + a2*B[k+2][j+0] + a3*B[k+3][j+0]
                        + a4*B[k+4][j+0] + a5*B[k+5][j+0] + a6*B[k+6][j+0] + a7*B[k+7][j+0];
                    c1 += a0*B[k+0][j+1] + a1*B[k+1][j+1] + a2*B[k+2][j+1] + a3*B[k+3][j+1]
                        + a4*B[k+4][j+1] + a5*B[k+5][j+1] + a6*B[k+6][j+1] + a7*B[k+7][j+1];
                    c2 += a0*B[k+0][j+2] + a1*B[k+1][j+2] + a2*B[k+2][j+2] + a3*B[k+3][j+2]
                        + a4*B[k+4][j+2] + a5*B[k+5][j+2] + a6*B[k+6][j+2] + a7*B[k+7][j+2];
                    c3 += a0*B[k+0][j+3] + a1*B[k+1][j+3] + a2*B[k+2][j+3] + a3*B[k+3][j+3]
                        + a4*B[k+4][j+3] + a5*B[k+5][j+3] + a6*B[k+6][j+3] + a7*B[k+7][j+3];
                    c4 += a0*B[k+0][j+4] + a1*B[k+1][j+4] + a2*B[k+2][j+4] + a3*B[k+3][j+4]
                        + a4*B[k+4][j+4] + a5*B[k+5][j+4] + a6*B[k+6][j+4] + a7*B[k+7][j+4];
                    c5 += a0*B[k+0][j+5] + a1*B[k+1][j+5] + a2*B[k+2][j+5] + a3*B[k+3][j+5]
                        + a4*B[k+4][j+5] + a5*B[k+5][j+5] + a6*B[k+6][j+5] + a7*B[k+7][j+5];
                    c6 += a0*B[k+0][j+6] + a1*B[k+1][j+6] + a2*B[k+2][j+6] + a3*B[k+3][j+6]
                        + a4*B[k+4][j+6] + a5*B[k+5][j+6] + a6*B[k+6][j+6] + a7*B[k+7][j+6];
                    c7 += a0*B[k+0][j+7] + a1*B[k+1][j+7] + a2*B[k+2][j+7] + a3*B[k+3][j+7]
                        + a4*B[k+4][j+7] + a5*B[k+5][j+7] + a6*B[k+6][j+7] + a7*B[k+7][j+7];
                }

                C[ii][j+0] = c0;
                C[ii][j+1] = c1;
                C[ii][j+2] = c2;
                C[ii][j+3] = c3;
                C[ii][j+4] = c4;
                C[ii][j+5] = c5;
                C[ii][j+6] = c6;
                C[ii][j+7] = c7;
            }
        }
    }
}

char mul_desc[] = "Simple i-j-k multiply";
void mul(int M, int N, int A[N][M], int B[M][N], int C[N][N])
{
    int i, j, k;
    for (i = 0; i < N; i++)
        for (j = 0; j < N; j++) {
            C[i][j] = 0;
            for (k = 0; k < M; k++)
                C[i][j] += A[i][k] * B[k][j];
        }
}

void registerFunctions()
{
    registerMulFunction(mul_submit, mul_submit_desc);
    registerMulFunction(mul, mul_desc);
}

int is_correct(int M, int N, int A[N][M], int B[M][N], int C[N][N])
{
    int i, j, k;
    int sum;
    for (i = 0; i < N; i++) {
        for (j = 0; j < N; j++) {
            sum = 0;
            for (k = 0; k < M; k++)
                sum += A[i][k] * B[k][j];
            if (C[i][j] != sum)
                return 0;
        }
    }
    return 1;
}