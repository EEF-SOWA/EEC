#include "Check.h"
#include "Link/SharedRegistry.h"

#include <vector>

using namespace eec::link;

namespace {

void testAutoChannels()
{
    auto reg = Registry::createLocal();
    const int64_t now = 1'000'000;
    std::vector<int> slots;
    std::vector<uint64_t> tokens;
    for (int i = 0; i < 10; ++i)
    {
        const uint64_t tok = 1000 + (uint64_t) i;
        const int s = reg->claim (SlotKind::channel, tok, now);
        EEC_CHECK (s >= 0, "claim %d failed", i);
        EEC_CHECK (reg->assignAutoChannel (s, now) == i + 1, "channel %d got %d", i + 1, reg->channelOf (s));
        slots.push_back (s);
        tokens.push_back (tok);
    }

    reg->release (slots[2], tokens[2]);
    const int s = reg->claim (SlotKind::channel, 5000, now);
    EEC_CHECK (reg->assignAutoChannel (s, now) == 3, "freed channel 3 not reused (got %d)", reg->channelOf (s));

    // Bus numbering is independent of channel numbering.
    const int b = reg->claim (SlotKind::bus, 6000, now);
    EEC_CHECK (reg->assignAutoChannel (b, now) == 1, "bus numbering not independent");
}

void testReleaseRequiresToken()
{
    auto reg = Registry::createLocal();
    const int s = reg->claim (SlotKind::channel, 42, 10);
    reg->release (s, 43);
    EEC_CHECK (reg->owns (s, 42), "foreign token released a slot");
    reg->release (s, 42);
    EEC_CHECK (! reg->owns (s, 42), "owner could not release");
}

void testStaleReclaim()
{
    auto reg = Registry::createLocal();
    int64_t now = 1'000'000;
    for (int i = 0; i < kMaxSlots; ++i)
        EEC_CHECK (reg->claim (SlotKind::channel, 100 + (uint64_t) i, now) == i, "fill slot %d", i);
    EEC_CHECK (reg->claim (SlotKind::channel, 9999, now) == -1, "table should be full");

    // Everyone but slot 0 keeps beating; slot 0's host "crashed".
    now += kLiveMs + 10;
    for (int i = 1; i < kMaxSlots; ++i)
        reg->heartbeat (i, now);
    EEC_CHECK (reg->claim (SlotKind::channel, 9999, now) == 0, "stale slot not reclaimed");
    EEC_CHECK (! reg->owns (0, 100), "old owner still owns reclaimed slot");
}

void testAggregate()
{
    auto reg = Registry::createLocal();
    int64_t now = 1'000'000;
    const int a = reg->claim (SlotKind::channel, 1, now);
    const int b = reg->claim (SlotKind::channel, 2, now);
    const int c = reg->claim (SlotKind::channel, 3, now);
    const int bus = reg->claim (SlotKind::bus, 4, now);
    (void) bus;
    reg->publish (a, 0.25f, now);
    reg->publish (b, 0.5f, now);
    reg->publish (c, 1.0f, now - kFreshMs - 1);   // stale power, live heartbeat
    reg->heartbeat (c, now);

    const auto g = reg->aggregate (a, now);
    EEC_CHECK (g.liveChannels == 3, "live channels %d", g.liveChannels);
    EEC_CHECK (g.liveBuses == 1, "live buses %d", g.liveBuses);
    EEC_CHECK (std::abs (g.otherChannelPower - 0.5) < 1e-6, "other power %f", g.otherChannelPower);
    EEC_CHECK (std::abs (g.totalChannelPower - 0.75) < 1e-6, "total power %f", g.totalChannelPower);

    reg->publish (b, -1.0f, now);                 // garbage peer
    EEC_CHECK (reg->aggregate (a, now).otherChannelPower == 0.0, "negative power accepted");
}

void testClientLifecycle()
{
    auto reg = Registry::createLocal();
    {
        Client c1 (*reg, SlotKind::channel);
        Client c2 (*reg, SlotKind::channel);
        EEC_CHECK (c1.isConnected() && c2.isConnected(), "clients not connected");
        const int64_t now = Registry::nowMs();
        EEC_CHECK (c1.assignAutoChannel (now) == 1 && c2.assignAutoChannel (now) == 2, "client auto channels");
        c1.publish (0.1f, now);
        EEC_CHECK (std::abs (c2.aggregate (now).otherChannelPower - 0.1) < 1e-6, "client aggregate");
    }
    EEC_CHECK (reg->aggregate (-1, Registry::nowMs()).liveChannels == 0, "clients leaked their slots");
}

void testSharedMapping()
{
    // Not required to be cross-process (sandboxes), but it must always work.
    auto& r = Registry::shared();
    Client c (r, SlotKind::channel);
    EEC_CHECK (c.isConnected(), "shared registry unusable");
    std::printf ("  shared registry cross-process: %s\n", r.isCrossProcess() ? "yes" : "no (local fallback)");
}

} // namespace

void runRegistryTests()
{
    std::printf ("[registry]\n");
    testAutoChannels();
    testReleaseRequiresToken();
    testStaleReclaim();
    testAggregate();
    testClientLifecycle();
    testSharedMapping();
}
