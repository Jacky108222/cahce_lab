#include "solver.h"
#include <stdint.h>

void solve(void)
{
    int b, policy, write_allocate;
    int k, i, j, r;
    int step;
    int answer_s, answer_E;
    int e_list[9] = {1, 2, 3, 4, 5, 6, 8, 12, 16};
    int wa_ok, lru_ok;
    int lo, hi, mid;

    /* 1. 推 b */
    cache_flush();
    cache_load(0);
    b = 7;
    for (k = 1; k <= 7; k++) {
        if (cache_load((uint32_t)1 << k) == 0) {
            b = k;
            break;
        }
    }

    /* 2. 推 write_allocate */
    cache_flush();
    cache_store(0);
    write_allocate = cache_load(0);

    /* 3. 推 s：扫描地址差 2^k，读入 16 个不同的同组块 */
    answer_s = 1;
    for (k = b + 1; k <= b + 9 && k <= 30; k++) {
        cache_flush();
        cache_load(0);
        for (i = 1; i <= 16; i++)
            cache_load((uint32_t)i * ((uint32_t)1 << k));
        if (cache_load(0) == 0) {
            answer_s = k - b;
            break;
        }
    }
    if (answer_s < 1) answer_s = 1;
    if (answer_s > 9) answer_s = 9;

    /* 4. 推 E：用 step = 2^(answer_s + b) 构造同组地址，二分 */
    step = 1 << (answer_s + b);
    lo = 1;
    hi = 16;
    while (lo < hi) {
        mid = (lo + hi + 1) / 2;
        cache_flush();
        for (i = 0; i < mid; i++)
            cache_load((uint32_t)i * step);
        if (cache_load(0) == 1) {
            lo = mid;
        } else {
            hi = mid - 1;
        }
    }
    answer_E = lo;

    /* 如果二分结果不在合法集合里，取最接近的合法值 */
    {
        int best = 1, best_diff = 100;
        for (j = 0; j < 9; j++) {
            int diff = e_list[j] - answer_E;
            if (diff < 0) diff = -diff;
            if (diff < best_diff) {
                best_diff = diff;
                best = e_list[j];
            }
        }
        answer_E = best;
    }

    /* 5. 推 policy（E > 1 时） */
    policy = POLICY_LRU;
    if (answer_E > 1) {
        step = 1 << (answer_s + b);

        cache_flush();
        for (i = 0; i < answer_E; i++)
            cache_load((uint32_t)i * step);
        cache_load(0);
        cache_load((uint32_t)answer_E * step);

        wa_ok = cache_load(0);
        lru_ok = cache_load((uint32_t)1 * step);

        if (wa_ok == 1 && lru_ok == 0) {
            policy = POLICY_LRU;
        } else if (wa_ok == 0 && lru_ok == 1) {
            policy = POLICY_FIFO;
        } else {
            int lru_votes = 0, fifo_votes = 0;
            for (r = 0; r < 5; r++) {
                cache_flush();
                for (i = 0; i < answer_E; i++)
                    cache_load((uint32_t)i * step);
                cache_load(0);
                cache_load((uint32_t)answer_E * step);

                wa_ok = cache_load(0);
                lru_ok = cache_load((uint32_t)1 * step);

                if (wa_ok == 1 && lru_ok == 0) lru_votes++;
                else if (wa_ok == 0 && lru_ok == 1) fifo_votes++;
            }
            if (lru_votes > fifo_votes) policy = POLICY_LRU;
            else if (fifo_votes > lru_votes) policy = POLICY_FIFO;
            else policy = POLICY_RANDOM;
        }
    }

    report(b, answer_s, answer_E, policy, write_allocate);
}