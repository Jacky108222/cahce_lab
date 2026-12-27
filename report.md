# CacheLab 实验报告

> 运行数据取自原实验日志。得分依据随附的 driver.py 换算，供核对使用。

## 一、实验概述

本实验配套 CS:APP 第 6 章，目标是理解高速缓存对程序性能的影响。实验分为四个部分：

Part A：补全 csim.c 中的 access_cache()，实现单次访存模拟，统计命中、缺失和替换次数。

Part B：优化 trans.c 中的矩阵转置，在 1KB 直接映射缓存上让 miss 尽量少。

Part C：优化 mul.c 中的矩阵乘法，在相同缓存上让 miss 尽量少。

Bonus：在 solver.c 中通过读写探测推断未知缓存的参数。

实验环境为 x86_64 Linux（Kali 虚拟机），使用 gcc、make、python3、valgrind。每次修改代码后执行 make clean && make 重新编译。

## 二、Part A：缓存模拟器

### 2.1 实现思路

access_cache() 模拟一次数据访问，核心步骤是：

地址分解：从 64 位地址中取出组索引和 tag。组索引是地址右移 b 位后的低 s 位，tag 是地址右移 s + b 位后的高位。

组内查找：定位第 set 组的首行 cache[set * E]，遍历组内 E 行，判断 valid && tag 是否匹配。

命中处理：命中则 hits++，刷新该行 last_used = ++tick，-v 时输出 " hit"。

缺失处理：misses++，先找无效行填入；组满时按 LRU 找 last_used 最小的行换出，evictions++，-v 时输出 " miss eviction"。

边界处理：s == 0 时组索引恒为 0；s + b == 64 时没有 tag 位，tag 取 0，避免移位未定义行为。掩码用 (uint64_t)1 << s 防止 int 溢出。

### 2.2 运行效果

```text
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
```

8 个测例的 hits/misses/evictions 与参考程序完全一致，-v 输出和边界检查全部 PASS，Part A 原始分 27/27，折算 35/35。

## 三、Part B：矩阵转置优化

### 3.1 缓存参数与基线

缓存参数：s=5, E=1, b=5，即 32 组、直接映射、32 字节块（8 个 int）、总容量 1KB。朴素转置按行读 A、按列写 B，B 的列访问跨行，冲突 miss 严重。基线（trans 函数）在 32×32 上约 1184 次 miss。

### 3.2 分块策略

根据行跨度和块内复用情况，三个尺寸采用两种分块大小。

32×32：8×8 分块 + 8 个临时变量。每行读 A 的 8 个元素到变量，再分别写 B 的 8 行，减少 B 的反复加载。

64×64：每个 8×8 块拆成四个 4×4 子块。每轮先读同一行的 4 个元素，再分写到 B 的 4 行。每行占 256 字节，相邻行的组号相差 8，隔 4 行就映射回同一组。因此一次只处理 4 行能减轻直接映射冲突，但 A 与 B 仍可能互相替换。

61×67：按 16×16 分块，内层循环同时检查块边界和矩阵边界。最后一列块只有 13 列，最后一行块只有 3 行。

32×32 分支使用 8 个数据暂存变量，64×64 分支每次使用其中 4 个。

### 3.3 运行效果

| 尺寸 | miss | 满分线 | 得分 |
| --- | --- | --- | --- |
| 32×32 | 288 | ≤300 | 12 / 12 |
| 61×67 | 1993 | ≤2000 | 16 / 16 |
| 64×64 | 1700 | ≤1300 | ≈5.1 / 12 |
三个尺寸的 correctness 均为 1。32×32 和 61×67 达到满分线；64×64 的 1700 次 miss 比朴素基线的 4724 次大幅下降，但离满分线 1300 仍有差距。按 driver.py 的线性插值，64×64 得分为 12 × (2000 − 1700) / 700 ≈ 5.14。

## 四、Part C：矩阵乘法优化

### 4.1 实现思路

同一次测试中，朴素 i-j-k 实现记录了 52,548 次缺失。固定输出列时，内层循环跨行读取 B，难以充分利用同一缓存块中的相邻元素。

优化采用 8×8 分块 + 16 个临时变量：

外层 i, j 按 8 步长遍历 C 的 8×8 块。

对 C 的每一行 ii，用 c0~c7 八个变量累加这一行的 8 个元素。

对每个 k 块，读 A 的一行 8 个到 a0~a7，直接乘 B 的 8 列，累加到 c0~c7。

所有 k 块算完，一次性写 C 的一行 8 个元素。

每行的 8 个部分和保存在 c0 至 c7 中。每轮从 A 取出的 8 个值可以参与 8 个输出元素的计算，避免反复读写 C。

### 4.2 运行效果

```text
func 0 (Multiply submission): hits:33345, misses:4548, evictions:4516
func 1 (Simple i-j-k multiply): hits:79553, misses:52548, evictions:52516
Summary for official submission (func 0): correctness=1 misses=4548
```

两种实现的缺失数从 52,548 降至 4,548，减少约 91.35%。提交版本通过正确性检查。按 driver.py 计算，25 × (35,000 − 4,548) / (35,000 − 3,999) ≈ 24.56 分。距离满分阈值还需减少 549 次缺失。评分公式的零分阈值 35,000 与实测基线是两个不同的量。

## 五、Bonus：缓存逆向

### 5.1 实现思路

solve() 通过 cache_load、cache_store、cache_flush 探测未知缓存，推断 b、s、E、policy、write_allocate。

推 b：cache_flush() 后读地址 0，依次读 2^k（k=1..7），第一个让第二次读缺失的 k 就是 b。

推 write_allocate：cache_flush() 后写地址 0，再读地址 0。命中则写缺失调入块，write_allocate=1；缺失则 write_allocate=0。

推 s 和 E：扫描地址差 2^k，读入多个同组块后回读 0，找组索引变化的边界推 s；再用 step = 2^(s+b) 构造同组地址，二分推 E。

推 policy：填满一组，命中第一个块，再读新块触发换出，回读第一个和第二个块，根据谁被换出区分 LRU 和 FIFO；结果不稳定时重复探测取多数，否则判为 RANDOM。

### 5.2 运行效果

```text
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
```

逐行比较可见，8 组的块偏移位数 b 和写分配判断均与参考值一致。只有编号 2 的 b、s、E 同时正确，因此计分时写分配也只有 1/8。该组把 FIFO 判为 RANDOM，故满足几何参数前提的策略得分为零。

以编号 0 为例，真实参数为 b=3、s=4、E=2。探测步长取 16 字节时，组号每次增加 2，访问到第 8 和第 16 个步长时都会回到第 0 组，足以在 LRU 下换出地址 0。程序将首次换出解释为每一步都落在同一组，因而误判 s=1，后续相联度估计也受到影响。
