#pragma once
#include "game/state.hpp"
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <thread>

namespace einstein {
// 一个常驻线程复用搜索引擎的 thread_local 缓存，只接受最新任务。
struct Decision { Move move; SearchStats stats; };
class AiWorker {
public:
    AiWorker();
    ~AiWorker();
    AiWorker(const AiWorker&) = delete;
    AiWorker& operator=(const AiWorker&) = delete;
    void submit(const GameState& snapshot);
    void submitReview(const Board& board,Color next);
    void cancel();
    std::optional<Decision> poll();

private:
    struct Job { GameState state; bool review; };
    void enqueue(Job job);
    void run();
    std::mutex mutex_;
    std::condition_variable wake_;
    std::optional<Job> pending_;
    std::optional<Decision> result_;
    std::uint64_t generation_ = 0;
    std::atomic<bool> interrupted_{false};
    bool stopping_ = false;
    std::thread thread_;
};
}
