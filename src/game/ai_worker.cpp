#include "game/ai_worker.hpp"
#include "ai/search.hpp"
#include <chrono>
#include <utility>

namespace einstein {
AiWorker::AiWorker() : thread_(&AiWorker::run,this) {}

AiWorker::~AiWorker() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_=true;
        interrupted_=true;
    }
    wake_.notify_one();
    thread_.join();
}

void AiWorker::submit(const GameState& snapshot) {
    enqueue({snapshot,false});
}

void AiWorker::submitReview(const Board& board,Color next) {
    GameState snapshot;
    snapshot.board=board;
    snapshot.turn=next;
    enqueue({std::move(snapshot),true});
}

void AiWorker::enqueue(Job job) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        interrupted_=true;
        ++generation_;
        result_.reset();
        pending_=std::move(job);
    }
    wake_.notify_one();
}

void AiWorker::cancel() {
    std::lock_guard<std::mutex> lock(mutex_);
    ++generation_;
    interrupted_=true;
    pending_.reset();
    result_.reset();
}

std::optional<Decision> AiWorker::poll() {
    std::lock_guard<std::mutex> lock(mutex_);
    auto move=result_;
    result_.reset();
    return move;
}

void AiWorker::run() {
    std::unique_lock<std::mutex> lock(mutex_);
    for (;;) {
        wake_.wait(lock,[this]{ return stopping_ || pending_.has_value(); });
        if (stopping_) return;
        const auto id=generation_;
        const auto job=std::move(*pending_);
        const auto& s=job.state;
        pending_.reset();
        interrupted_=false;
        lock.unlock();
        Move move{};
        SearchStats stats;
        const auto start=std::chrono::steady_clock::now();
        bool found=false;
        try {
            if (job.review)
                stats=searchBeforeRoll(s.board,s.turn,&interrupted_);
            else if (s.level==AiLevel::Hard)
                found=searchChooseMove(s.board,s.turn,s.dice,96,850,move,&stats,
                                       defaultEvaluation,&interrupted_);
            else
                found=AiChooseMove(s.board,s.turn,s.dice,{s.level,3},move);
        } catch (const std::exception&) {
            // 对局控制器会使用本回合已验证的合法走法兜底。
            found=false;
        }
        stats.elapsedMs=std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now()-start).count();
        lock.lock();
        if (!stopping_ && id==generation_)
            result_=Decision{found ? move : Move{-1,-1,-1,-1},stats};
    }
}
}
