#include "SharedRegistry.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <new>

#if defined (_WIN32)
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
#else
  #include <fcntl.h>
  #include <sys/mman.h>
  #include <sys/stat.h>
  #include <unistd.h>
#endif

namespace eec::link {
namespace {

constexpr uint64_t kMagic = 0xEEC11AB5'00000001ull;
constexpr uint32_t kVersion = 2;   // 2: adds the crosstalk lane to every slot

Table* validate (void* mem) noexcept
{
    auto* t = static_cast<Table*> (mem);   // zero-filled pages are a valid empty table
    uint64_t expected = 0;
    if (! t->magic.compare_exchange_strong (expected, kMagic) && expected != kMagic)
        return nullptr;                    // another layout owns this name
    t->version.store (kVersion);
    return t;
}

#if defined (_WIN32)
Table* mapShared() noexcept
{
    HANDLE h = CreateFileMappingW (INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                   0, (DWORD) sizeof (Table), L"Local\\eeflabs.eec.v1");
    if (h == nullptr)
        return nullptr;
    void* p = MapViewOfFile (h, FILE_MAP_ALL_ACCESS, 0, 0, sizeof (Table));
    if (p == nullptr)
    {
        CloseHandle (h);
        return nullptr;
    }
    // The handle stays open for the process lifetime on purpose.
    auto* t = validate (p);
    if (t == nullptr)
        UnmapViewOfFile (p);
    return t;
}
#else
Table* mapShared() noexcept
{
    const int fd = shm_open ("/eeflabs.eec.v1", O_RDWR | O_CREAT, 0600);
    if (fd < 0)
        return nullptr;

    struct stat st {};
    if (fstat (fd, &st) != 0)
    {
        close (fd);
        return nullptr;
    }
    // macOS rejects ftruncate on an already-sized object, so only size it once.
    if (st.st_size < (off_t) sizeof (Table) && ftruncate (fd, (off_t) sizeof (Table)) != 0)
    {
        close (fd);
        return nullptr;
    }

    void* p = mmap (nullptr, sizeof (Table), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close (fd);
    if (p == MAP_FAILED)
        return nullptr;

    auto* t = validate (p);
    if (t == nullptr)
        munmap (p, sizeof (Table));
    return t;
}
#endif

} // namespace

Registry::Registry (Table* t, bool cross, std::unique_ptr<Table> ownedTable) noexcept
    : table (t), crossProcess (cross), owned (std::move (ownedTable)) {}

Registry::~Registry() = default;

Registry& Registry::shared()
{
    // Intentionally leaked: instances may outlive static destruction order.
    static Registry* instance = []
    {
        if (Table* t = mapShared())
            return new Registry (t, true, nullptr);
        auto local = std::make_unique<Table>();
        Table* p = local.get();
        return new Registry (p, false, std::move (local));
    }();
    return *instance;
}

std::unique_ptr<Registry> Registry::createLocal()
{
    auto local = std::make_unique<Table>();
    Table* p = local.get();
    return std::unique_ptr<Registry> (new Registry (p, false, std::move (local)));
}

int64_t Registry::nowMs() noexcept
{
    using namespace std::chrono;
    return duration_cast<milliseconds> (steady_clock::now().time_since_epoch()).count();
}

uint64_t Registry::makeToken() noexcept
{
    static std::atomic<uint32_t> counter { 1 };
#if defined (_WIN32)
    const uint64_t pid = (uint64_t) GetCurrentProcessId();
#else
    const uint64_t pid = (uint64_t) getpid();
#endif
    return (pid << 32) | (uint64_t) counter.fetch_add (1) | 1ull;
}

bool Registry::isLive (const Slot& s, int64_t now) const noexcept
{
    if (s.owner.load (std::memory_order_acquire) == 0)
        return false;
    const int64_t hb = s.heartbeatMs.load (std::memory_order_relaxed);
    return hb != 0 && now - hb <= kLiveMs;
}

int Registry::claim (SlotKind kind, uint64_t token, int64_t now) noexcept
{
    if (token == 0)
        return -1;

    for (int i = 0; i < kMaxSlots; ++i)
    {
        Slot& s = table->slots[i];
        uint64_t o = s.owner.load (std::memory_order_acquire);
        bool won = false;

        if (o == 0)
        {
            won = s.owner.compare_exchange_strong (o, token, std::memory_order_acq_rel);
        }
        else
        {
            // Stale owner (crashed host). Win the heartbeat first so a slot that
            // was *just* claimed (heartbeat still 0) can never be stolen.
            int64_t hb = s.heartbeatMs.load (std::memory_order_acquire);
            if (hb != 0 && now - hb > kLiveMs
                && s.heartbeatMs.compare_exchange_strong (hb, now, std::memory_order_acq_rel))
                won = s.owner.compare_exchange_strong (o, token, std::memory_order_acq_rel);
        }

        if (won)
        {
            s.kind.store ((int32_t) kind, std::memory_order_relaxed);
            s.channel.store (0, std::memory_order_relaxed);
            s.power.store (0.0f, std::memory_order_relaxed);
            s.powerStampMs.store (0, std::memory_order_relaxed);
            s.leakStampMs.store (0, std::memory_order_relaxed);
            s.leakWritePos.store (0, std::memory_order_relaxed);
            s.heartbeatMs.store (now, std::memory_order_release);
            return i;
        }
    }
    return -1;
}

void Registry::release (int slot, uint64_t token) noexcept
{
    if (! owns (slot, token))
        return;
    Slot& s = table->slots[slot];
    s.power.store (0.0f, std::memory_order_relaxed);
    s.powerStampMs.store (0, std::memory_order_relaxed);
    s.leakStampMs.store (0, std::memory_order_relaxed);
    s.channel.store (0, std::memory_order_relaxed);
    s.kind.store (0, std::memory_order_relaxed);
    s.heartbeatMs.store (0, std::memory_order_relaxed);
    s.owner.store (0, std::memory_order_release);
}

bool Registry::owns (int slot, uint64_t token) const noexcept
{
    return valid (slot) && token != 0
        && table->slots[slot].owner.load (std::memory_order_acquire) == token;
}

int Registry::assignAutoChannel (int slot, int64_t now) noexcept
{
    if (! valid (slot))
        return 0;
    const int32_t myKind = table->slots[slot].kind.load (std::memory_order_relaxed);

    bool used[kMaxChannelNumber + 1] = {};
    for (int i = 0; i < kMaxSlots; ++i)
    {
        if (i == slot)
            continue;
        const Slot& s = table->slots[i];
        if (! isLive (s, now) || s.kind.load (std::memory_order_relaxed) != myKind)
            continue;
        const int c = s.channel.load (std::memory_order_relaxed);
        if (c >= 1 && c <= kMaxChannelNumber)
            used[c] = true;
    }

    int pick = 1 + (slot % kMaxChannelNumber);   // all taken: wrap deterministically
    for (int c = 1; c <= kMaxChannelNumber; ++c)
        if (! used[c]) { pick = c; break; }

    setChannel (slot, pick);
    return pick;
}

void Registry::setChannel (int slot, int channel) noexcept
{
    if (valid (slot))
        table->slots[slot].channel.store (channel, std::memory_order_relaxed);
}

int Registry::channelOf (int slot) const noexcept
{
    return valid (slot) ? table->slots[slot].channel.load (std::memory_order_relaxed) : 0;
}

void Registry::heartbeat (int slot, int64_t now) noexcept
{
    if (valid (slot))
        table->slots[slot].heartbeatMs.store (now, std::memory_order_release);
}

void Registry::publish (int slot, float power, int64_t now) noexcept
{
    if (! valid (slot))
        return;
    Slot& s = table->slots[slot];
    s.power.store (power, std::memory_order_relaxed);
    s.powerStampMs.store (now, std::memory_order_release);
    s.heartbeatMs.store (now, std::memory_order_release);
}

Aggregate Registry::aggregate (int selfSlot, int64_t now) const noexcept
{
    Aggregate a;
    for (int i = 0; i < kMaxSlots; ++i)
    {
        const Slot& s = table->slots[i];
        if (! isLive (s, now))
            continue;
        const auto k = (SlotKind) s.kind.load (std::memory_order_relaxed);
        if (k == SlotKind::bus)
        {
            ++a.liveBuses;
            continue;
        }
        if (k != SlotKind::channel)
            continue;

        ++a.liveChannels;
        const int64_t stamp = s.powerStampMs.load (std::memory_order_acquire);
        if (stamp == 0 || now - stamp > kFreshMs)
            continue;
        const double p = (double) s.power.load (std::memory_order_relaxed);
        if (! (p >= 0.0 && p < 1.0e6))
            continue;                        // ignore garbage from a broken peer
        a.totalChannelPower += p;
        if (i != selfSlot)
            a.otherChannelPower += p;
    }
    return a;
}

// --------------------------------------------------------------------------

void Registry::writeLeak (int slot, const float* decimated, int n) noexcept
{
    if (! valid (slot) || decimated == nullptr || n <= 0)
        return;
    if (n > kLeakSamples)                       // keep the newest samples
    {
        decimated += n - kLeakSamples;
        n = kLeakSamples;
    }
    Slot& s = table->slots[slot];
    const uint32_t pos = s.leakWritePos.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
        s.leak[(pos + (uint32_t) i) % (uint32_t) kLeakSamples]
            .store (decimated[i], std::memory_order_relaxed);
    s.leakWritePos.store (pos + (uint32_t) n, std::memory_order_release);
    s.leakStampMs.store (nowMs(), std::memory_order_release);
}

int Registry::readLeak (int selfSlot, int selfChannel, int distance, float* out, int n,
                        int64_t now) const noexcept
{
    if (out == nullptr || n <= 0)
        return 0;
    n = std::min (n, kLeakSamples);
    for (int i = 0; i < n; ++i)
        out[i] = 0.0f;
    if (distance <= 0)
        return 0;

    int contributors = 0;
    for (int i = 0; i < kMaxSlots; ++i)
    {
        if (i == selfSlot)
            continue;
        const Slot& s = table->slots[i];
        if (! isLive (s, now))
            continue;
        if (s.kind.load (std::memory_order_relaxed) != (int32_t) SlotKind::channel)
            continue;
        const int c = s.channel.load (std::memory_order_relaxed);
        if (c <= 0 || std::abs (c - selfChannel) > distance)
            continue;
        const int64_t stamp = s.leakStampMs.load (std::memory_order_acquire);
        if (stamp == 0 || now - stamp > kFreshMs)
            continue;

        const uint32_t pos = s.leakWritePos.load (std::memory_order_acquire);
        if (pos < (uint32_t) n)
            continue;                            // not enough history yet
        for (int j = 0; j < n; ++j)
        {
            const float v = s.leak[(pos - (uint32_t) n + (uint32_t) j) % (uint32_t) kLeakSamples]
                                .load (std::memory_order_relaxed);
            if (v == v && std::abs (v) < 64.0f)  // reject NaN / runaway peers
                out[j] += v;
        }
        ++contributors;
    }
    return contributors;
}

Client::Client (Registry& r, SlotKind k) noexcept
    : reg (r), kind (k), token (Registry::makeToken())
{
    slot.store (reg.claim (kind, token, Registry::nowMs()));
}

Client::~Client()
{
    reg.release (slot.load(), token);
}

int Client::assignAutoChannel (int64_t now) noexcept
{
    const int s = slot.load();
    return reg.owns (s, token) ? reg.assignAutoChannel (s, now) : 0;
}

void Client::setChannel (int channel) noexcept
{
    const int s = slot.load();
    if (reg.owns (s, token))
        reg.setChannel (s, channel);
}

void Client::publish (float power, int64_t now) noexcept
{
    const int s = slot.load (std::memory_order_acquire);
    if (reg.owns (s, token))
        reg.publish (s, power, now);
}

Aggregate Client::aggregate (int64_t now) const noexcept
{
    return reg.aggregate (slot.load (std::memory_order_acquire), now);
}

void Client::writeLeak (const float* decimated, int n) noexcept
{
    const int s = slot.load (std::memory_order_acquire);
    if (reg.owns (s, token))
        reg.writeLeak (s, decimated, n);
}

int Client::readLeak (int selfChannel, int distance, float* out, int n, int64_t now) const noexcept
{
    return reg.readLeak (slot.load (std::memory_order_acquire), selfChannel, distance, out, n, now);
}

void Client::maintain (int64_t now, int wantedChannel) noexcept
{
    int s = slot.load();
    if (! reg.owns (s, token))
    {
        s = reg.claim (kind, token, now);
        slot.store (s, std::memory_order_release);
        if (s < 0)
            return;
    }
    reg.heartbeat (s, now);
    if (wantedChannel > 0 && reg.channelOf (s) != wantedChannel)
        reg.setChannel (s, wantedChannel);
}

} // namespace eec::link
