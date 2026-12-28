<div align="right">

[中文](random_numbers.md) | **English**

</div>

# A Closer Look: Modern Random Number Generation with C++ `#include <random>`

> Documents: [README (home)](../README.en.md) · [Benchmark report](../report.en.md) · [Project specification](specification.en.md) · [Test method](test_method.en.md) · **Random numbers** · [File guide](../FILES.en.md)

This document takes apart the `<random>` library introduced in C++11. For high-precision hardware benchmarking, traditional random number generation (such as C's `rand()`) no longer meets the needs of measuring modern processors at the microarchitecture level, including the cache, branch prediction and page faults.

Through its highly cohesive, loosely coupled **mathematical and engineering design**, C++ `<random>` provides a trustworthy foundation for benchmarks on large data.

---

## 1. Core design: separate engine and distribution

The key to the success of `<random>` is that it splits random number generation into two **fully independent** components: the **engine** and the **distribution**.

```

┌────────────────────────────────┐
│            Engine              │  <-- provides a high-quality stream of raw random bits
└────────────────────────────────┘
            │
            ▼ (raw 32/64-bit data with no pattern)
┌────────────────────────────────┐
│         Distribution           │  <-- maps the bit stream to the chosen mathematical distribution
└────────────────────────────────┘

```

### Engine
An engine is a pure state machine that does one thing: **produce raw binary data (bits) efficiently**. It does not care about the shape, type or range of the final data. It only uses a specific mathematical algorithm to ensure that the bits it produces, 0s and 1s, are statistically independent and uncorrelated.

### Distribution
A distribution is a workshop that shapes the raw material. It calls the engine for raw bits and turns them into the required shape with mathematical methods such as rejection sampling and inverse transform sampling.
* **Benefit for benchmarking**: whether you switch to a uniform, normal or discrete weighted distribution, **the period and high-dimensional uniformity of the underlying random numbers are not weakened at all**. The three kinds of data used in this project are described in [test_method.en.md](test_method.en.md#three-kinds-of-test-data), and the limits on reproducing them across compilers in [README.en.md](../README.en.md#notes-on-interpreting-the-results).

---

## 2. The three main engine families

`<random>` includes three families of engines based on entirely different mathematics. Their hardware characteristics and uses are as follows:

| Engine family | Representative classes (32 / 64-bit) | Mathematical principle | Hardware and benchmarking characteristics |
| :--- | :--- | :--- | :--- |
| **Linear congruential** | `minstd_rand`<br>`minstd_rand0` | $X_{n+1} = (aX_n + c) \bmod m$ | **Very fast, with very little memory** (only one integer of state).<br>Its random quality is lower, with lattice patterns in high dimensions, so it is **not suitable** for benchmarks on large data. |
| **Mersenne Twister** | `mt19937`<br>`mt19937_64` | Linear recurrence over the finite field $GF(2)$ | **The industry standard.** Its period is $2^{19937}-1$, with excellent uniformity in high dimensions.<br>Its state array is larger (about 2.5KB), but **it runs very efficiently and is the first choice for hardware benchmarks.** |
| **Subtract with carry** | Base: `ranlux24_base`, `ranlux48_base`<br>LUX: `ranlux24`, `ranlux48` | An improved lagged subtraction generator | The base engines discard no output; `ranlux24` and `ranlux48` implement the LUX discard mechanism through `discard_block_engine`. `ranlux48` uses the 389/11 discard block parameters (LUX level 4). It is slower and suits simulations where random quality matters. |

---

> **Note:** `ranlux48_base` contains only the subtract-with-carry core and does not apply the LUX discard mechanism. When LUX quality is needed, use `std::ranlux48` (that is, `discard_block_engine<ranlux48_base, 389, 11>`).

## 3. The truth about `std::random_device`

Many examples use `std::random_device` to seed an engine, for example `std::mt19937_64 eng(rd());`.

### How it works
`std::random_device` is designed as a **true random number generator (TRNG)**. It asks the operating system kernel for physical random data, such as CPU temperature fluctuations, hardware noise, mouse movement, or Intel's `RDRAND` instruction.

### Three pitfalls in hardware benchmarking
* **Extreme slowness**: collecting physical noise is very expensive in hardware. If it is called directly to generate large amounts of data, the CPU is forced to wait for hardware interrupts.
* **Entropy starvation**: on Linux, calling `random_device` heavily can drain the kernel's entropy pool, causing the system to block or fall back to pseudorandom numbers, which seriously disturbs timing.
* **Loss of repeatability**: because it is physically random, the data differs on every run, which **violates the benchmark principle of controlling variables**.
* **Best practice**: this project **never uses** `random_device` to generate data. It always uses a manually declared array of [fixed seeds](test_method.en.md#1-fixed-random-seeds) (such as `42`, `100`), so that experiments can be reproduced exactly.

---

## 4. How distributions remove modulo bias

Older code often uses `rand() % 100` to limit the range of random numbers. This must never be done in a precise benchmark:

* **What is modulo bias?** If the engine's range of outputs is not a multiple of 100, truncating with `% 100` makes the numbers at the start of the range slightly more likely than those at the end, which breaks the mathematical definition of a uniform distribution.
* **The `std::uniform_int_distribution` solution**:
  The distributions in `<random>` use an efficient **rejection sampling** algorithm internally. When the engine's output falls into the part that cannot be divided evenly, the distribution discards it and samples again, which **guarantees true uniformity**. This is essential for triggering hash collisions precisely.

---

## 5. Advanced technique: serialising the state

All engines in `<random>` natively support the standard input and output streams (`<<` and `>>`). Because an engine is a fully deterministic mathematical state machine, its internal state can be frozen and restored at any time:

```cpp
// 1. Serialise: back up the current state to a file
std::ofstream save_file("engine_state.txt");
save_file << my_mt19937_64_engine; 

// 2. Deserialise: restore it exactly on another machine or in a later run
std::ifstream load_file("engine_state.txt");
load_file >> restored_engine; // both engines now produce exactly the same stream of random bits
```

This is very valuable for **very large, distributed hardware benchmarks that run over several days**. Even if a run is interrupted, loading the state file lets it continue seamlessly with the same reliability.
