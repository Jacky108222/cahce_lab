/*
 * trans.c - Matrix transpose B = A^T
 *
 * Each transpose function must have a prototype of the form:
 * void trans(int M, int N, int A[N][M], int B[M][N]);
 *
 * A transpose function is evaluated by counting the number of misses
 * on a 1KB direct mapped cache with a block size of 32 bytes.
 */
#include <stdio.h>
#include "cachelab.h"

int is_transpose(int M, int N, int A[N][M], int B[M][N]);

char transpose_submit_desc[] = "Transpose submission";
void transpose_submit(int M, int N, int A[N][M], int B[M][N])
{
    int i, j, k;
    int a0, a1, a2, a3, a4, a5, a6, a7;

    if (N == 32 && M == 32) {
        /* 32×32：8×8 分块 + 8 个临时变量 */
        for (i = 0; i < 32; i += 8) {
            for (j = 0; j < 32; j += 8) {
                for (k = 0; k < 8; k++) {
                    a0 = A[i+k][j+0];
                    a1 = A[i+k][j+1];
                    a2 = A[i+k][j+2];
                    a3 = A[i+k][j+3];
                    a4 = A[i+k][j+4];
                    a5 = A[i+k][j+5];
                    a6 = A[i+k][j+6];
                    a7 = A[i+k][j+7];

                    B[j+0][i+k] = a0;
                    B[j+1][i+k] = a1;
                    B[j+2][i+k] = a2;
                    B[j+3][i+k] = a3;
                    B[j+4][i+k] = a4;
                    B[j+5][i+k] = a5;
                    B[j+6][i+k] = a6;
                    B[j+7][i+k] = a7;
                }
            }
        }
    } else if (N == 64 && M == 64) {
        /* 64×64：8×8 块拆 4 个 4×4 子块，各自独立处理（1700 miss 版本） */
        for (i = 0; i < 64; i += 8) {
            for (j = 0; j < 64; j += 8) {
                /* 1. A 左上 4×4 → B 左上 4×4 */
                for (k = 0; k < 4; k++) {
                    a0 = A[i+k][j+0];
                    a1 = A[i+k][j+1];
                    a2 = A[i+k][j+2];
                    a3 = A[i+k][j+3];
                    B[j+0][i+k] = a0;
                    B[j+1][i+k] = a1;
                    B[j+2][i+k] = a2;
                    B[j+3][i+k] = a3;
                }

                /* 2. A 右上 4×4 → B 左下 4×4 */
                for (k = 0; k < 4; k++) {
                    a0 = A[i+k][j+4];
                    a1 = A[i+k][j+5];
                    a2 = A[i+k][j+6];
                    a3 = A[i+k][j+7];
                    B[j+4][i+k] = a0;
                    B[j+5][i+k] = a1;
                    B[j+6][i+k] = a2;
                    B[j+7][i+k] = a3;
                }

                /* 3. A 左下 4×4 → B 右上 4×4 */
                for (k = 0; k < 4; k++) {
                    a0 = A[i+k+4][j+0];
                    a1 = A[i+k+4][j+1];
                    a2 = A[i+k+4][j+2];
                    a3 = A[i+k+4][j+3];
                    B[j+0][i+k+4] = a0;
                    B[j+1][i+k+4] = a1;
                    B[j+2][i+k+4] = a2;
                    B[j+3][i+k+4] = a3;
                }

                /* 4. A 右下 4×4 → B 右下 4×4 */
                for (k = 0; k < 4; k++) {
                    a0 = A[i+k+4][j+4];
                    a1 = A[i+k+4][j+5];
                    a2 = A[i+k+4][j+6];
                    a3 = A[i+k+4][j+7];
                    B[j+4][i+k+4] = a0;
                    B[j+5][i+k+4] = a1;
                    B[j+6][i+k+4] = a2;
                    B[j+7][i+k+4] = a3;
                }
            }
        }
    } else {
        /* 61×67：16×16 分块 + 边界判断 */
        for (i = 0; i < N; i += 16) {
            for (j = 0; j < M; j += 16) {
                for (int ii = i; ii < i + 16 && ii < N; ii++) {
                    for (int jj = j; jj < j + 16 && jj < M; jj++) {
                        B[jj][ii] = A[ii][jj];
                    }
                }
            }
        }
    }
}

char trans_desc[] = "Simple row-wise scan transpose";
void trans(int M, int N, int A[N][M], int B[M][N])
{
    int i, j, tmp;
    for (i = 0; i < N; i++) {
        for (j = 0; j < M; j++) {
            tmp = A[i][j];
            B[j][i] = tmp;
        }
    }
}

void registerFunctions()
{
    registerTransFunction(transpose_submit, transpose_submit_desc);
    registerTransFunction(trans, trans_desc);
}

int is_transpose(int M, int N, int A[N][M], int B[M][N])
{
    int i, j;
    for (i = 0; i < N; i++) {
        for (j = 0; j < M; ++j) {
            if (A[i][j] != B[j][i]) {
                return 0;
            }
        }
    }
    return 1;
}