// SPDX-License-Identifier: GPL-3.0-or-later
#include "airtime_checkpoint.h"
#include "check.h"

#include <optional>

using namespace dualmesh;

namespace {

constexpr AirtimeWindow window{1, 1000};
constexpr AirtimeCheckpoint charged{window, {100, 4}, 250, 1100};

class FakeStore final : public AirtimeCheckpointStore {
public:
    AirtimeLoad load(uint32_t id, AirtimeCheckpoint &checkpoint) const override
    {
        if (unreadable) {
            return AirtimeLoad::Uncertain;
        }
        if (!saved || saved->window.subBandId != id) {
            return AirtimeLoad::Missing;
        }
        checkpoint = *saved;
        return AirtimeLoad::Present;
    }

    bool save(const AirtimeCheckpoint &checkpoint) override
    {
        if (interrupted) {
            return false;
        }
        saved = checkpoint;
        return true;
    }

    bool unreadable = false;
    bool interrupted = false;

private:
    std::optional<AirtimeCheckpoint> saved;
};

} // namespace

int main()
{
    FakeStore store;
    AirtimeCheckpoint loaded{};
    const auto recover = [&](AirtimeClockSample now) {
        const auto status = store.load(window.subBandId, loaded);
        return recoverAirtimeCheckpoint(window, now, status, loaded);
    };

    CHECK(recover({0, 4}) == AirtimeRecovery::Block);
    CHECK(store.save(charged));
    CHECK(recover({1099, 4}) == AirtimeRecovery::RetainCharge && loaded.chargedUs == 250);
    CHECK(recover({1100, 4}) == AirtimeRecovery::Expired);
    CHECK(recover({1100, 0}) == AirtimeRecovery::Block);
    CHECK(recover({1100, 5}) == AirtimeRecovery::Block);
    CHECK(recover({99, 4}) == AirtimeRecovery::Block);
    CHECK(recoverAirtimeCheckpoint({1, 999}, {1100, 4}, AirtimeLoad::Present, loaded) == AirtimeRecovery::Block);
    CHECK(recoverAirtimeCheckpoint({2, 1000}, {1100, 4}, AirtimeLoad::Present, loaded) == AirtimeRecovery::Block);

    store.interrupted = true;
    CHECK(!store.save({window, {300, 4}, 500, 1300}));
    CHECK(recover({300, 4}) == AirtimeRecovery::RetainCharge && loaded.chargedUs == 250);
    store.unreadable = true;
    CHECK(recover({1100, 4}) == AirtimeRecovery::Block);

    auto invalid = charged;
    invalid.expiresAtUs = 99;
    CHECK(recoverAirtimeCheckpoint(window, {1100, 4}, AirtimeLoad::Present, invalid) == AirtimeRecovery::Block);
    invalid.expiresAtUs = invalid.savedAt.elapsedUs;
    CHECK(recoverAirtimeCheckpoint(window, {1100, 4}, AirtimeLoad::Present, invalid) == AirtimeRecovery::Block);
    std::puts("Airtime checkpoint recovery tests passed");
}
