CacheLab 实验报告
一、实验概述
本实验配套 CS:APP 第 6 章，目标是理解高速缓存对程序性能的影响。实验分为四个部分：

Part A：补全 csim.c 中的 access_cache()，实现单次访存模拟，统计命中、缺失和替换次数。

Part B：优化 trans.c 中的矩阵转置，在 1KB 直接映射缓存上让 miss 尽量少。

Part C：优化 mul.c 中的矩阵乘法，在相同缓存上让 miss 尽量少。

Bonus：在 solver.c 中通过读写探测推断未知缓存的参数。

实验环境为 x86_64 Linux（Kali 虚拟机），使用 gcc、make、python3、valgrind。每次修改代码后执行 make clean && make 重新编译。

二、Part A：缓存模拟器
2.1 实现思路
access_cache() 模拟一次数据访问，核心步骤是：

地址分解：从 64 位地址中取出组索引和 tag。组索引是地址右移 b 位后的低 s 位，tag 是地址右移 s + b 位后的高位。

组内查找：定位第 set 组的首行 cache[set * E]，遍历组内 E 行，判断 valid && tag 是否匹配。

命中处理：命中则 hits++，刷新该行 last_used = ++tick，-v 时输出 " hit"。

缺失处理：misses++，先找无效行填入；组满时按 LRU 找 last_used 最小的行换出，evictions++，-v 时输出 " miss eviction"。

边界处理：s == 0 时组索引恒为 0；s + b == 64 时没有 tag 位，tag 取 0，避免移位未定义行为。掩码用 (uint64_t)1 << s 防止 int 溢出。

2.2 运行效果
text
$ ./test-csim
                        Your simulator     Reference simulator
Points (s,E,b)    Hits  Misses  Evicts    Hits  Misses  Evicts
     3 (1,1,1)       9       8       6       9       8       6  traces/yi2.trace
     3 (4,2,4)       4       5       2       4       5       2  traces/yi.trace
     3 (2,1,4)       2       3       1       2       3       1  traces/dave.trace
     3 (2,1,3)     167      71      67     167      71      67  traces/trans.trace
     3 (2,2,3)     201      37      29     201      37      29  traces/trans.trace
     3 (2,4,3)     212      26      10     212      26      10  traces/trans.trace
     3 (5,1,5)     231       7       0     231       7       0  traces/trans.trace
     6 (5,1,5)  265189   21775   21743  265189   21775   21743  traces/long.trace
    27

Non-scoring checks (-v output)
  (4,1,4) traces/yi.trace  PASS
  (0,2,0) traces/csim-boundary.trace  PASS
  (0,1,64) traces/csim-boundary.trace  PASS
  (1,1,63) traces/csim-boundary.trace  PASS

TEST_CSIM_RESULTS=27
8 个测例的 hits/misses/evictions 与参考程序完全一致，-v 输出和边界检查全部 PASS，Part A 原始分 27/27，折算 35/35。

三、Part B：矩阵转置优化
3.1 缓存参数与基线
缓存参数：s=5, E=1, b=5，即 32 组、直接映射、32 字节块（8 个 int）、总容量 1KB。朴素转置按行读 A、按列写 B，B 的列访问跨行，冲突 miss 严重。基线（trans 函数）在 32×32 上约 1184 次 miss。

3.2 分块策略
核心是8×8 分块：把矩阵切成 8×8 子块，让 A 的 8 个块和 B 的 8 个块能同时待在缓存里，块内数据被充分利用。

32×32：8×8 分块 + 8 个临时变量。每行读 A 的 8 个元素到变量，再分别写 B 的 8 行，减少 B 的反复加载。

64×64：8×8 块拆成 4 个 4×4 子块，分别处理 A 左上→B 左上、A 右上→B 左下、A 左下→B 右上、A 右下→B 右下。每个子块先读 A 的 4 行到变量，再写 B 的 4 列，避免 B 的暂存区被反复换出。

61×67：不规则尺寸，用 16×16 分块 + 边界判断（ii < N、jj < M），块更大，边界浪费比例更小。

局部变量数控制在 12 个以内，循环变量不计入，符合实验限制。

3.3 运行效果
尺寸	miss	满分线	得分
32×32	288	≤300	12 / 12
61×67	1993	≤2000	16 / 16
64×64	1700	≤1300	≈5.1 / 12
三个尺寸的 correctness 均为 1。32×32 和 61×67 达到满分线；64×64 的 1700 次 miss 比朴素基线的 4724 次大幅下降，但离满分线 1300 仍有差距，主要原因是直接映射下 A 和 B 的块仍存在冲突，4×4 子块的中转未能完全消除。

四、Part C：矩阵乘法优化
4.1 实现思路
缓存参数同 Part B。朴素三重循环按列读 B，每读一个 B 元素都可能 miss，基线约 35908 次 miss。

优化采用 8×8 分块 + 16 个临时变量：

外层 i, j 按 8 步长遍历 C 的 8×8 块。

对 C 的每一行 ii，用 c0~c7 八个变量累加这一行的 8 个元素。

对每个 k 块，读 A 的一行 8 个到 a0~a7，直接乘 B 的 8 列，累加到 c0~c7。

所有 k 块算完，一次性写 C 的一行 8 个元素。

这样 C 的每个元素只写一次，A 的一行在 8 次 B 列乘法中被复用。局部变量 a0~a7 + c0~c7 共 16 个，正好卡在上限。

4.2 运行效果
text
func 0 (Multiply submission): hits:33345, misses:4548, evictions:4516
func 1 (Simple i-j-k multiply): hits:79553, misses:52548, evictions:52516
Summary for official submission (func 0): correctness=1 misses=4548
correctness=1，miss 从基线的 35908 降到 4548。按评分公式 25 × (35000 − 4548) / (35000 − 3999) ≈ 24.6，Part C 约得 24.6 / 25。离满分线 3999 只差 549 次，主要瓶颈是 B 的列在 k 循环内仍按列读，块冲突未完全消除。

五、Bonus：缓存逆向
5.1 实现思路
solve() 通过 cache_load、cache_store、cache_flush 探测未知缓存，推断 b、s、E、policy、write_allocate。

推 b：cache_flush() 后读地址 0，依次读 2^k（k=1..7），第一个让第二次读缺失的 k 就是 b。

推 write_allocate：cache_flush() 后写地址 0，再读地址 0。命中则写缺失调入块，write_allocate=1；缺失则 write_allocate=0。

推 s 和 E：扫描地址差 2^k，读入多个同组块后回读 0，找组索引变化的边界推 s；再用 step = 2^(s+b) 构造同组地址，二分推 E。

推 policy：填满一组，命中第一个块，再读新块触发换出，回读第一个和第二个块，根据谁被换出区分 LRU 和 FIFO；结果不稳定时重复探测取多数，否则判为 RANDOM。

5.2 运行效果
text
slot cache                            answer                             probes  result
0    b=3 s=4 E=2  LRU    wa=1         b=3 s=1 E=1  LRU    wa=1             2679  geometry wrong
1    b=5 s=6 E=12 LRU    wa=0         b=5 s=1 E=1  LRU    wa=0             2681  geometry wrong
2    b=6 s=8 E=12 FIFO   wa=0         b=6 s=8 E=12 RANDOM wa=0              305  policy wrong
3    b=7 s=2 E=3  FIFO   wa=1         b=7 s=8 E=3  RANDOM wa=1               73  geometry wrong
4    b=7 s=9 E=8  RANDOM wa=0         b=7 s=1 E=1  LRU    wa=0             2599  geometry wrong
5    b=3 s=9 E=6  RANDOM wa=1         b=3 s=7 E=12 RANDOM wa=1              535  geometry wrong
6    b=5 s=7 E=1  -      wa=0         b=5 s=8 E=1  -      wa=0               11  geometry wrong
7    b=3 s=7 E=1  -      wa=1         b=3 s=8 E=1  -      wa=1                9  geometry wrong

Geometry (b, s, E) right: 1/8
Write-allocate right (with geometry): 1/8
Policy right (with geometry, E > 1): 0/6
b 和 write_allocate 对全部 8 个缓存都推对了，但 s、E 只在缓存 2 上推对（s=8, E=12），policy 全部推错。主要问题是s 和 E 的联合推断在 E 小、RANDOM 策略下不可靠：s 假设错误时地址不同组，回读行为不规律；E 小时地址容易绕回组 0，s 推出来偏小或偏大。RANDOM 策略下换出随机，policy 难以稳定区分。