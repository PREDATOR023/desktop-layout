#include "game/snapshot_worker.hpp"

#include <chrono>
#include <cstdint>
#include <random>
#include <vector>

namespace ritmada {

SnapshotWorker::~SnapshotWorker() {
    stop();
}

void SnapshotWorker::start(const ProcessMemory* mem, const OffsetRegistry& initial_offsets) {
    stop();
    if (!mem) {
        return;
    }

    mem_ = mem;
    {
        std::lock_guard<std::mutex> lock(offsets_mutex_);
        offsets_ = initial_offsets;
    }
    {
        std::lock_guard<std::mutex> lock(snapshot_mutex_);
        latest_snapshot_.reset();
    }

    poll_hz_.store(0.0f, std::memory_order_relaxed);
    running_.store(true, std::memory_order_release);
    worker_thread_ = std::thread(&SnapshotWorker::run_loop, this);
}

void SnapshotWorker::stop() {
    running_.store(false, std::memory_order_release);
    if (worker_thread_.joinable()) {
        worker_thread_.join();
    }
}

void SnapshotWorker::update_offsets(const OffsetRegistry& offsets) {
    std::lock_guard<std::mutex> lock(offsets_mutex_);
    offsets_ = offsets;
}

std::shared_ptr<const FrameSnapshot> SnapshotWorker::latest() const {
    std::lock_guard<std::mutex> lock(snapshot_mutex_);
    return latest_snapshot_;
}

float SnapshotWorker::poll_hz() const {
    return poll_hz_.load(std::memory_order_relaxed);
}

bool SnapshotWorker::is_running() const {
    return running_.load(std::memory_order_acquire);
}

void SnapshotWorker::run_loop() {
    std::vector<WorldEntity> cached_world;
    bool has_active_effect = false;
    std::uint64_t tick_count = 0;

    auto window_start = std::chrono::steady_clock::now();
    std::uint64_t window_ticks = 0;
    std::mt19937 sleep_rng(std::random_device{}());
    std::uniform_int_distribution<int> sleep_dist(3000, 6000);

    while (running_.load(std::memory_order_acquire)) {
        OffsetRegistry offsets_copy{};
        {
            std::lock_guard<std::mutex> lock(offsets_mutex_);
            offsets_copy = offsets_;
        }

        const bool scan_world = ((tick_count % 4ULL) == 0ULL) || has_active_effect;
        FrameSnapshot snap = capture_frame_snapshot(*mem_, offsets_copy, scan_world);

        if (scan_world) {
            cached_world = snap.world_entities;
            has_active_effect = false;
            for (const auto& we : cached_world) {
                if (we.kind == WorldEntityKind::PlantedC4 ||
                    we.kind == WorldEntityKind::SmokeCloud ||
                    we.kind == WorldEntityKind::InfernoFire) {
                    has_active_effect = true;
                    break;
                }
            }
        } else {
            snap.world_entities = cached_world;
        }

        auto published = std::make_shared<const FrameSnapshot>(std::move(snap));
        {
            std::lock_guard<std::mutex> lock(snapshot_mutex_);
            latest_snapshot_ = std::move(published);
        }

        ++tick_count;
        ++window_ticks;

        const auto now = std::chrono::steady_clock::now();
        const double elapsed_s = std::chrono::duration<double>(now - window_start).count();
        if (elapsed_s >= 0.25) {
            poll_hz_.store(static_cast<float>(static_cast<double>(window_ticks) / elapsed_s),
                           std::memory_order_relaxed);
            window_start = now;
            window_ticks = 0;
        }

        std::this_thread::sleep_for(std::chrono::microseconds(sleep_dist(sleep_rng)));
    }
}

} // namespace ritmada
