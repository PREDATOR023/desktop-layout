#pragma once

#include "config/offsets.hpp"
#include "game/entity_snapshot.hpp"
#include "memory/process_memory.hpp"

#include <atomic>
#include <memory>
#include <mutex>
#include <thread>

namespace ritmada {

class SnapshotWorker {
public:
    SnapshotWorker() = default;
    ~SnapshotWorker();

    SnapshotWorker(const SnapshotWorker&) = delete;
    SnapshotWorker& operator=(const SnapshotWorker&) = delete;

    void start(const ProcessMemory* mem, const OffsetRegistry& initial_offsets);
    void stop();
    void update_offsets(const OffsetRegistry& offsets);

    std::shared_ptr<const FrameSnapshot> latest() const;
    float poll_hz() const;
    bool is_running() const;

private:
    void run_loop();

    const ProcessMemory* mem_ = nullptr;
    std::atomic<bool> running_{false};
    std::atomic<float> poll_hz_{0.0f};
    std::thread worker_thread_;

    mutable std::mutex offsets_mutex_;
    OffsetRegistry offsets_{};

    mutable std::mutex snapshot_mutex_;
    std::shared_ptr<const FrameSnapshot> latest_snapshot_;
};

} // namespace ritmada
