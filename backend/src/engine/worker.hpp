#pragma once

// One background thread that runs jobs one after another.
//
// Why: reading 300 PDFs or crawling a site takes seconds or minutes. The
// HTTP request that adds a source must answer at once ("202 Accepted,
// status: indexing"), and the real work continues here. One thread keeps
// it simple: jobs never run at the same time as each other.

#include <condition_variable>
#include <deque>
#include <exception>
#include <functional>
#include <mutex>
#include <stop_token>
#include <thread>

namespace search::engine {

class Worker {
public:
    using Job = std::function<void(std::stop_token)>;

    Worker() : thread_([this](std::stop_token stop) { run(stop); }) {}

    /// Asks the thread to stop (a running job sees it through its
    /// stop_token) and waits for it. std::jthread joins by itself.
    ~Worker() {
        thread_.request_stop();
        wake_.notify_all();
    }

    Worker(const Worker&) = delete;
    Worker& operator=(const Worker&) = delete;

    void push(Job job) {
        {
            std::lock_guard lock(mutex_);
            jobs_.push_back(std::move(job));
        }
        wake_.notify_one();
    }

    /// Returns when the queue is empty and no job is running.
    void wait_idle() {
        std::unique_lock lock(mutex_);
        idle_.wait(lock, [this] { return jobs_.empty() && !busy_; });
    }

private:
    void run(std::stop_token stop) {
        while (true) {
            Job job;
            {
                std::unique_lock lock(mutex_);
                // Sleeps until there is a job or a stop request.
                wake_.wait(lock, stop, [this] { return !jobs_.empty(); });
                if (stop.stop_requested()) {
                    return;
                }
                job = std::move(jobs_.front());
                jobs_.pop_front();
                busy_ = true;
            }
            try {
                job(stop);
            } catch (...) {
                // A job reports its own errors (e.g. marks its source as
                // failed). Anything that still escapes must not kill the
                // thread, or every later job would be lost.
            }
            {
                std::lock_guard lock(mutex_);
                busy_ = false;
            }
            idle_.notify_all();
        }
    }

    std::mutex mutex_;
    std::condition_variable_any wake_;
    std::condition_variable_any idle_;
    std::deque<Job> jobs_;
    bool busy_ = false;
    std::jthread thread_;  // last: starts after everything above exists
};

}  // namespace search::engine
