#include "awakening/cli/commands.h"
#include "awakening/cli/completion.h"
#include "awakening/plugin/runtime.h"

namespace {
using namespace awakening;
constexpr MhwRngPluginDescriptor Info{kMhwRngApiVersion, "awakening", "Safi Awakening", "0.1.4",
                                      "Target actual smithy offers; player confirms"};

struct Plugin {
    Runtime runtime;
    MhwRngPluginId id = 0;
    MhwRngHookHandle draws = 0, life = 0, refresh = 0;

    void stop() {
        runtime.rules.clear();
        const auto* host = runtime.host;
        if (!host) {
            return;
        }
        if (draws) {
            host->UnregisterSlotHookHandle(id, draws);
        }
        if (refresh) {
            MhwRng_HostUnregisterMainThreadTick(host, id, refresh);
        }
        if (life) {
            host->UnregisterLifecycleHook(id, life);
        }
        draws = life = refresh = 0;
        runtime.host = nullptr;
    }

    bool start(const MhwRngHostApi* host, MhwRngPluginId owner) {
        if (!host || host->apiVersion != kMhwRngApiVersion ||
            host->structSize < offsetof(MhwRngHostApi, UnregisterLifecycleHook) +
                                   sizeof(host->UnregisterLifecycleHook) ||
            !host->GetEngineMode || !host->GetCondSlotInfo || !host->ChatPrint ||
            !host->RegisterSlotHookEx || !host->UnregisterSlotHookHandle ||
            !host->RegisterLifecycleHook || !host->UnregisterLifecycleHook ||
            !game::supportedImage(host->exeBase, host->exeEnd)) {
            return false;
        }
        runtime.host = host;
        id = owner;
        runtime.rules.clear();
        MhwRngHookDesc desc{
            sizeof(desc),          game::FinalDraw,      0x7fffffff, kMhwRngHookPre | kMhwRngHookPost,
            awakening::beforeDraw, awakening::afterDraw, &runtime};
        draws = host->RegisterSlotHookEx(owner, &desc);
        if (!draws) {
            return false;
        }
        life = host->RegisterLifecycleHook(owner, awakening::lifecycle, &runtime);
        if (!life) {
            return false;
        }
        refresh = MhwRng_HostRegisterMainThreadTick(host, owner, awakening::tick, &runtime);
        if (!refresh) {
            return false;
        }
        if (!MhwRng_RegisterSubcommandBi(
                host, owner, "awaken", "$rng awaken help", "冥赤龙觉醒：指定下一轮候选或规划最终组合",
                "Target one Safi awakening roll or plan a build", awakening::command, &runtime)) {
            return false;
        }
        MhwRng_RegisterSubcommandCompleter(host, owner, "awaken", cli::complete);
        MhwRng_RegisterPluginInfoBi(host, owner, "冥赤龙觉醒", "Safi Awakening",
                                    "铁匠铺下一轮候选与目标规划", "Smithy offers and goal planning");
        return true;
    }
};

Plugin plugin;
} // namespace

MHW_RNG_PLUGIN_EXPORT const MhwRngPluginDescriptor* MhwRngPlugin_GetInfo() {
    return &Info;
}

MHW_RNG_PLUGIN_EXPORT bool MhwRngPlugin_Init(const MhwRngHostApi* host, MhwRngPluginId owner) {
    if (plugin.start(host, owner)) {
        return true;
    }
    plugin.stop();
    return false;
}

MHW_RNG_PLUGIN_EXPORT void MhwRngPlugin_Shutdown() {
    plugin.stop();
}
