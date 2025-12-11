# SPSC Lock-Free Queue

![Language](https://img.shields.io/badge/language-C++-00599C.svg)

## Project Description

This project implements and benchmarks a **Single Producer Single Consumer (SPSC) Lock-Free Queue** in C++.

An SPSC queue is a highly optimized data structure designed for scenarios where exactly one thread pushes data (produces) and exactly one distinct thread pops data (consumes). By leveraging **atomic operations** and memory ordering instead of heavy mutexes or locks, this queue achieves ultra-low latency and high throughput, making it ideal for high-frequency trading, audio processing, or real-time systems.

### Key Features
* **Lock-Free Concurrency:** Uses atomic instructions (e.g., `std::atomic`) to ensure thread safety without the performance penalty of locks.
* **Single Producer / Single Consumer:** Optimized specifically for 1-to-1 thread communication.
* **High Performance:** Minimizes cache coherence traffic and context switching.
* **Benchmarking:** Includes a `benchmark.cpp` to measure throughput and latency under load.

---

## Project Structure

* **`benchmark.cpp`**: The main source file containing the queue logic (or inclusion) and the performance benchmarking harness.
* **`README.md`**: Project documentation.

---

## Technologies Used

* **Language:** C++ (C++11 or later required for `std::atomic`)
* **Libraries:** Standard Template Library (STL)
* **Threading:** POSIX Threads (pthread) or C++ standard threading.

---

## Getting Started

### Prerequisites

Ensure you have a C++ compiler installed:
* **g++** (GCC) or **clang++**.

### Installation

1.  **Clone the repository:**
    ```bash
    git clone https://github.com/YuvrajDoshi01/SPSC-Lock-Free-queue.git
    cd SPSC-Lock-Free-queue
    ```

---

## Compilation & Build Instructions

Since the project consists of a single C++ source file, you can compile it directly using `g++`.

**Compile for Performance:**
```bash
g++ -O3 -pthread benchmark.cpp -o spsc_benchmark
```

* **`-O3`**: Enables maximum optimization (critical for benchmarking lock-free code).
* **`-pthread`**: Links the threading library.
* **`-o spsc_benchmark`**: Names the output executable.

---

## Usage

Once compiled, run the benchmark to see the performance metrics (throughput/latency):

```bash
./spsc_benchmark
```

*The output will likely display the time taken to process a set number of operations or the number of operations completed per second.*

---

## Concepts & References

* **Ring Buffer:** The underlying data structure is typically a circular buffer.
* **Memory Ordering:** Relies on `memory_order_acquire` and `memory_order_release` to synchronize the producer and consumer indices without a full memory fence.
* **False Sharing:** Implementations often add padding between the "head" and "tail" indices to prevent cache line contention.

