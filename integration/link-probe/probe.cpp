// SPDX-License-Identifier: GPL-3.0-or-later

#include <Arduino.h>
#include <Mesh.h>
#include <helpers/ArduinoHelpers.h>
#include <helpers/SimpleMeshTables.h>
#include <helpers/StaticPoolPacketManager.h>
#include <cstring>

namespace {

class DisabledRadio final : public mesh::Radio {
public:
    int recvRaw(uint8_t *, int) override { return 0; }
    uint32_t getEstAirtimeFor(int) override { return 0; }
    float packetScore(float, int) override { return 0.0f; }
    bool startSendRaw(const uint8_t *, int) override { return false; }
    bool isSendComplete() override { return false; }
    void onSendFinished() override {}
    bool isInRecvMode() const override { return false; }
};

class LinkProbeMesh final : public mesh::Mesh {
public:
    LinkProbeMesh(mesh::Radio &radio, mesh::MillisecondClock &clock, mesh::RNG &rng, mesh::RTCClock &rtc,
                  mesh::PacketManager &pool, mesh::MeshTables &tables)
        : Mesh(radio, clock, rng, rtc, pool, tables)
    {
    }
};

// This synthetic seed only exercises the linked signing implementation.
class TestSeed final : public mesh::RNG {
public:
    void random(uint8_t *bytes, size_t size) override { std::memset(bytes, 0x42, size); }
};

LinkProbeMesh &meshCore()
{
    static DisabledRadio radio;
    static ArduinoMillis clock;
    static TestSeed seed;
    static VolatileRTCClock rtc;
    static StaticPoolPacketManager pool(4);
    static SimpleMeshTables tables;
    static LinkProbeMesh runtime(radio, clock, seed, rtc, pool, tables);
    return runtime;
}

} // namespace

// The linker keeps the real Meshtastic entry points for the size comparison.
// Arduino calls these wrappers, which never start the Meshtastic runtime or RF.
extern "C" void __wrap__Z5setupv()
{
    Serial.begin(115200);
    auto &runtime = meshCore();
    runtime.begin();
    mesh::LocalIdentity identity(runtime.getRNG());
    const uint8_t message[] = {0x57, 0x49, 0x4f};
    uint8_t signature[SIGNATURE_SIZE];
    identity.sign(signature, message, sizeof(message));
    Serial.printf("dualmesh_link_probe lora_tx=disabled meshcore_sign_verify=%s\n",
                  identity.verify(signature, message, sizeof(message)) ? "pass" : "fail");
}

extern "C" void __wrap__Z4loopv()
{
    meshCore().loop();
    delay(25);
}
