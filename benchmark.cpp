#pragma once
#include <cstdint>      // For uint64_t, uint32_t
#include <iostream>      // For printing results
#include <thread>        // For std::jthread
#include <chrono>        // For high-resolution timing

// --- Includes from LockFreeQueue.cpp ---
#include <vector>
#include <mutex>
#include <shared_mutex>
#include <condition_variable>
#include <cstddef>

// --- Includes from SPSCQueue.cpp ---
#include <atomic>
#include <optional>
#include <utility>
#include <type_traits>
#include <new>           // For std::hardware_destructive_interference_size


// ===================================================================
//
//               CONTENT FROM YOUR 'LockFreeQueue.cpp'
//
// ===================================================================

namespace dev {

template<typename T>
class threadsafe_queue {
private:
    std::vector<T> m_buffer;
    size_t m_head{0};
    size_t m_tail{0};
    size_t m_capacity;
    
    mutable std::mutex m_mutex;
    std::condition_variable not_empty_;
    std::condition_variable not_full_;

    bool is_empty_helper() {
        return m_head == m_tail;
    }

    size_t next(size_t idx) {
        return (idx + 1) % m_capacity;
    }

    bool is_full_helper() {
        return next(m_tail) == m_head;
    }

    std::size_t size_helper() {
        return m_tail < m_head ? (m_tail + m_capacity - m_head) : (m_tail - m_head);
    }

public:
    using value_type = T;
    using reference = T&;
    using const_reference = const T&;

    explicit threadsafe_queue(size_t capacity)
        : m_capacity{capacity + 1} // Doc notes one slot is lost
        , m_buffer(capacity + 1)
        , m_head{0}
        , m_tail{0} {}

    threadsafe_queue(const threadsafe_queue& other) = delete;
    threadsafe_queue& operator=(const threadsafe_queue&) = delete;

    void push(const_reference item) {
        std::unique_lock<std::mutex> unique_lck(m_mutex);
        not_full_.wait(unique_lck, [this] { return !is_full_helper(); });
        m_buffer[m_tail] = item;
        m_tail = next(m_tail);
        unique_lck.unlock();
        not_empty_.notify_one();
    }

    value_type pop() {
        std::unique_lock<std::mutex> unique_lck(m_mutex);
        not_empty_.wait(unique_lck, [this] { return !is_empty_helper(); });
        
        value_type item = std::move(m_buffer[m_head]); // Corrected logic
        m_head = next(m_head);
        
        unique_lck.unlock();
        not_full_.notify_one();
        return item; // Return the popped item
    }
};
} // namespace dev


// ===================================================================
//
//                CONTENT FROM YOUR 'SPSCQueue.cpp'
//
// ===================================================================

template<typename T, std::size_t N>
class SPSCQueue {
    private :
        static constexpr std::size_t m_capacity = 1 << N;
        T m_buffer[m_capacity];

        // Aligns the read/write index to a new cache line to prevent false sharing with the write/read index
        alignas(std::hardware_destructive_interference_size) std::atomic<std::size_t> m_read_index{0};
        alignas(std::hardware_destructive_interference_size) std::atomic<std::size_t> m_write_index{0};
    public :
        SPSCQueue() = default;
        ~SPSCQueue() = default;

        SPSCQueue(const SPSCQueue&) = delete;
        SPSCQueue& operator=(const SPSCQueue&) = delete;
        SPSCQueue(SPSCQueue&&) = delete;
        SPSCQueue& operator=(SPSCQueue&&) = delete;

        template<typename U>
        requires std::is_convertible_v<U, T>

        bool enqueue(U&& item) {
            const std::size_t current_write = m_write_index.load(std::memory_order_relaxed);
            const std::size_t next_write = (current_write + 1) & (m_capacity - 1);

            if (next_write == m_read_index.load(std::memory_order_acquire)) {
                return false; 
            }

            m_buffer[current_write] = std::forward<U>(item);
            m_write_index.store(next_write, std::memory_order_release);
            return true;
        }

        std ::optional<T> dequeue() {
            const std::size_t current_read = m_read_index.load(std::memory_order_relaxed);

            if (current_read == m_write_index.load(std::memory_order_acquire)) {
                return std::nullopt; 
            }

            std::optional<T> result = std::move(m_buffer[current_read]);
            const std::size_t next_read = (current_read + 1) & (m_capacity - 1);
            m_read_index.store(next_read, std::memory_order_release);
            return result;
        }
};

// ===================================================================
//
//                    BENCHMARK LOGIC
//
// ===================================================================

// A simple struct, similar to a market data packet
struct MarketData {
    uint64_t item_id;
    double   price;
    uint32_t volume;
};

// --- Test Parameters ---
constexpr long NUM_ITEMS = 50000000; // 5 Million items
constexpr int QUEUE_POWER = 12; // 2^12 = 4096 element queue
constexpr size_t QUEUE_SIZE = 1 << QUEUE_POWER;

// A simple function to prevent the compiler from optimizing away our work
template<typename T>
void pretend_to_use(T&& item) {
    // This volatile write ensures the compiler
    // cannot optimize away the pop/dequeue loops.
    volatile T copy = item;
}

int main() {
    std::cout << "Starting queue benchmark..." << std::endl;
    std::cout << "Items to process: " << NUM_ITEMS << std::endl;
    std::cout << "Queue size: " << QUEUE_SIZE << std::endl;
    std::cout << "------------------------------------------" << std::endl;

    //
    // Test 1: Mutex-Based Queue (from LockFreeQueue.cpp)
    //
    {
        dev::threadsafe_queue<MarketData> q(QUEUE_SIZE);
        
        auto start_time = std::chrono::high_resolution_clock::now();

        // Producer thread
        // *** FIX 1: Replaced std::jthread with std::thread ***
        std::thread producer([&]() {
            for (long i = 0; i < NUM_ITEMS; ++i) {
                q.push({ (uint64_t)i, 100.0, 1000 });
            }
        });

        // Consumer thread (this main thread)
        for (long i = 0; i < NUM_ITEMS; ++i) {
            MarketData data = q.pop();
            pretend_to_use(data);
        }
        
        // *** FIX 2: Added manual .join() for std::thread ***
        producer.join();

        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
        
        std::cout << "Test 1 (Mutex Queue) complete." << std::endl;
        std::cout << "Time taken: " << duration.count() << " milliseconds" << std::endl;
    }

    std::cout << "------------------------------------------" << std::endl;

    //
    // Test 2: SPSC Lock-Free Queue (from SPSCQueue.cpp)
    //
    {
        // Must be static so the producer thread can safely access it.
        static SPSCQueue<MarketData, QUEUE_POWER> q;
        
        auto start_time = std::chrono::high_resolution_clock::now();

        // Producer thread
        // *** FIX 1: Replaced std::jthread with std::thread ***
        std::thread producer([&]() {
            for (long i = 0; i < NUM_ITEMS; ++i) {
                // Spin-loop until the enqueue succeeds
                // *** FIX 3: Explicitly construct MarketData ***
                while (!q.enqueue(MarketData{ (uint64_t)i, 100.0, 1000 })) {
                    // This is a "busy-wait" spin
                }
            }
        });

        // Consumer thread (this main thread)
        for (long i = 0; i < NUM_ITEMS; ++i) {
            std::optional<MarketData> data;
            // Spin-loop until the dequeue succeeds
            while (!(data = q.dequeue())) {
                // Busy-wait spin
            }
            pretend_to_use(*data);
        }
        
        // *** FIX 2: Added manual .join() for std::thread ***
        producer.join();

        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
        
        std::cout << "Test 2 (Lock-Free Queue) complete." << std::endl;
        std::cout << "Time taken: " << duration.count() << " milliseconds" << std::endl;
    }
    
    std::cout << "------------------------------------------" << std::endl;
    std::cout << "Benchmark finished." << std::endl;

    return 0;
}