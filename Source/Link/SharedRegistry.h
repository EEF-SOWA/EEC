#pragma once
#include <atomic>
#include <cstdint>
#include <memory>

namespace eec::link {

// ---------------------------------------------------------------------------
// Cross-instance registry. Every EEC / EEC Bus instance owns one slot and
// publishes its signal power once per block; channels read the summed power
// of the others ("bus load") and the bus reads how many channels feed it.
//
// The table lives in named shared memory, so instances in different plugin
// binaries (VST3 vs AU, channel vs bus) and in out-of-process hosts still see
// each other. If shared memory is unavailable (sandboxed hosts) the registry
// silently falls back to a process-local table.
//
// All operations are lock-free atomics; publish()/aggregate() are safe on the
// audio thread. Time is passed in explicitly so tests control staleness.
// ---------------------------------------------------------------------------

inline constexpr int kMaxSlots = 128;
inline constexpr int kMaxChannelNumber = 72;
inline constexpr int64_t kLiveMs = 5000;     // heartbeat older than this = dead owner
inline constexpr int64_t kFreshMs = 500;     // power older than this = not processing

enum class SlotKind : int32_t { none = 0, channel = 1, bus = 2 };

// Crosstalk lane: each channel publishes its output decimated by kLeakDecim
// (a cheap boxcar low-pass, 12 kHz at 48 kHz) so the neighbouring strips can
// inject the leakage a console's stray capacitance produces. kLeakSamples is
// ~43 ms of history at 48 kHz — far more than one processing block.
inline constexpr int kLeakDecim = 4;
inline constexpr int kLeakSamples = 512;

struct alignas (64) Slot
{
    std::atomic<uint64_t> owner { 0 };
    std::atomic<int64_t>  heartbeatMs { 0 };
    std::atomic<int64_t>  powerStampMs { 0 };
    std::atomic<int32_t>  kind { 0 };
    std::atomic<int32_t>  channel { 0 };
    std::atomic<float>    power { 0.0f };
    std::atomic<int64_t>  leakStampMs { 0 };
    std::atomic<uint32_t> leakWritePos { 0 };      // total decimated samples written
    std::atomic<float>    leak[kLeakSamples] {};   // ring of decimated output
};

struct Table
{
    std::atomic<uint64_t> magic { 0 };
    std::atomic<uint32_t> version { 0 };
    Slot slots[kMaxSlots];
};

static_assert (std::atomic<uint64_t>::is_always_lock_free, "registry needs lock-free 64-bit atomics");
static_assert (std::atomic<int64_t>::is_always_lock_free,  "registry needs lock-free 64-bit atomics");
static_assert (std::atomic<float>::is_always_lock_free,    "registry needs lock-free float atomics");

struct Aggregate
{
    int liveChannels = 0;
    int liveBuses = 0;
    double otherChannelPower = 0.0;   // fresh channels, excluding the caller
    double totalChannelPower = 0.0;
};

class Registry
{
public:
    static Registry& shared();                       // process-wide view
    static std::unique_ptr<Registry> createLocal();  // private table (tests)

    ~Registry();
    Registry (const Registry&) = delete;
    Registry& operator= (const Registry&) = delete;

    bool isCrossProcess() const noexcept { return crossProcess; }

    int  claim (SlotKind kind, uint64_t token, int64_t now) noexcept;   // slot or -1
    void release (int slot, uint64_t token) noexcept;
    bool owns (int slot, uint64_t token) const noexcept;

    int  assignAutoChannel (int slot, int64_t now) noexcept;
    void setChannel (int slot, int channel) noexcept;
    int  channelOf (int slot) const noexcept;

    void heartbeat (int slot, int64_t now) noexcept;
    void publish (int slot, float power, int64_t now) noexcept;
    Aggregate aggregate (int selfSlot, int64_t now) const noexcept;

    // Audio thread. writeLeak() stores n <= kLeakSamples decimated samples
    // (oldest first); readLeak() copies the newest n samples of every live
    // channel whose console number is within 'distance' of selfChannel
    // (self excluded) and returns how many lanes contributed.
    void writeLeak (int slot, const float* decimated, int n) noexcept;
    int  readLeak (int selfSlot, int selfChannel, int distance, float* out, int n,
                   int64_t now) const noexcept;

    static int64_t nowMs() noexcept;
    static uint64_t makeToken() noexcept;

private:
    Registry (Table* t, bool cross, std::unique_ptr<Table> ownedTable) noexcept;
    bool isLive (const Slot& s, int64_t now) const noexcept;
    bool valid (int slot) const noexcept { return slot >= 0 && slot < kMaxSlots; }

    Table* table = nullptr;
    bool crossProcess = false;
    std::unique_ptr<Table> owned;
};

// RAII membership for one plugin instance.
class Client
{
public:
    Client (Registry& r, SlotKind k) noexcept;
    ~Client();
    Client (const Client&) = delete;
    Client& operator= (const Client&) = delete;

    bool isConnected() const noexcept { return slot.load() >= 0; }
    bool isCrossProcess() const noexcept { return reg.isCrossProcess(); }

    int  assignAutoChannel (int64_t now) noexcept;
    void setChannel (int channel) noexcept;

    // Audio thread: no-ops when the slot has been lost.
    void publish (float power, int64_t now) noexcept;
    Aggregate aggregate (int64_t now) const noexcept;
    void writeLeak (const float* decimated, int n) noexcept;
    int  readLeak (int selfChannel, int distance, float* out, int n, int64_t now) const noexcept;

    // Message thread: heartbeat, or re-claim if the slot was reclaimed as stale.
    void maintain (int64_t now, int wantedChannel) noexcept;

private:
    Registry& reg;
    SlotKind kind;
    uint64_t token;
    std::atomic<int> slot { -1 };
};

} // namespace eec::link
