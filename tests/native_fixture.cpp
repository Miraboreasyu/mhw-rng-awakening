#include "native_fixture.h"
#include <algorithm>
#include <filesystem>
#include <fstream>

namespace awakening::test {
namespace {
// Both the workspace and standalone builds place the test host beside its matching plugin.
HMODULE loadFixturePlugin() {
    std::array<wchar_t, 32768> executable{};
    const auto length =
        GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
    if (!length || length >= executable.size()) {
        return nullptr;
    }
    const auto folder = std::filesystem::path(executable.data()).parent_path();
    return LoadLibraryW((folder / L"rng_awakening.dll").c_str());
}
} // namespace

unsigned checks = 0;
NativeFixture* NativeFixture::mock_ = nullptr;

Resource::Resource(size_t count, size_t stride) : rows(count, Bytes(stride)), pointers(count) {
    for (size_t i = 0; i < count; ++i) {
        pointers[i] = reinterpret_cast<Address>(rows[i].data());
    }
    put(address() + 0xb8, Word(count));
    put(address() + 0xc8, reinterpret_cast<Address>(pointers.data()));
}

Address Resource::address() const {
    return reinterpret_cast<Address>(object.data());
}

void NativeFixture::mapOriginalText() {
    image_ = reinterpret_cast<Address>(
        VirtualAlloc(nullptr, 0x5200000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    REQUIRE(image_);
    wchar_t path[32768]{};
    auto length = GetEnvironmentVariableW(L"MHW_TEXT_BIN", path, 32768);
    REQUIRE(length && length < 32768);
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    REQUIRE(file.good() && file.tellg() == 48304640);
    file.seekg(0);
    file.read(reinterpret_cast<char*>(image_ + 0x1000), 48304640);
    REQUIRE(file.good());
    DWORD old = 0;
    REQUIRE(
        VirtualProtect(reinterpret_cast<void*>(image_ + 0x1000), 48304640, PAGE_EXECUTE_READ, &old));
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(image_ + 0x1000), 48304640);
}

void NativeFixture::setupResources() {
    put(image_ + 0x5013950, reinterpret_cast<Address>(manager_.data()));
    put(reinterpret_cast<Address>(manager_.data()) + 0xa8, reinterpret_cast<Address>(save_.data()));
    put(image_ + 0x5012ac0, abilities_.address());
    put(image_ + 0x5012ae0, weights_.address());
    put(image_ + 0x5012ad8, upgrades_.address());
    put(image_ + 0x3e93278, Word(5));
    for (Word id = 0; id < 184; ++id) {
        auto row = ability(AbilityId(id));
        put(row + 0xc, id);
        put(row + 0x10, Word(id && id < 19 ? (id - 1) % 5 + 1 : 9));
        put(row + 0x18, static_cast<unsigned char>(1));
        put(row + 0x19, static_cast<unsigned char>(1));
        put(row + 0x24 + 11, static_cast<unsigned char>(id > 0 && id < 19));
    }
    put(ability(0) + 0x10, Word(0));
    put(ability(5) + 0x14, static_cast<unsigned char>(1));
    put(ability(5) + 0x16, AbilityId(6));
    put(ability(6) + 0x10, Word(6));
    put(ability(6) + 0xc, Word(5));
    put(ability(2) + 0x16, AbilityId(3));
    put(ability(3) + 0x16, AbilityId(4));
    for (size_t row = 0; row < weights_.rows.size(); ++row) {
        for (unsigned grade = 0; grade < 5; ++grade) {
            put(weights_.pointers[row] + 8 + grade * 2, std::int16_t(20));
            put(upgrades_.pointers[row] + 8 + grade * 2, std::int16_t(100));
        }
    }
    put(image_ + 0x5013418, reinterpret_cast<Address>(book_.data()));
    put(reinterpret_cast<Address>(book_.data()) + 0xd8, Word(messages_.size()));
    put(reinterpret_cast<Address>(book_.data()) + 0xf8, reinterpret_cast<Address>(messages_.data()));
    messages_[10] = reinterpret_cast<Address>(name_.c_str());
}

void NativeFixture::setupHost() {
    api_.apiVersion = kMhwRngApiVersion;
    api_.structSize = sizeof(api_);
    api_.exeBase = image_;
    api_.exeEnd = image_ + 0x5200000;
    api_.GetEngineMode = []() { return mock_->mode; };
    api_.GetLanguage = []() { return mock_->language; };
    api_.ChatPrint = [](const char* text) { mock_->chat.emplace_back(text); };
    api_.ChatPrintAsync = api_.ChatPrint;
    api_.GetCondSlotInfo = [](Word site, Word, MhwRngSlotSnapshot* result) {
        if (site != game::FinalDraw) {
            return false;
        }
        result->hasPluginHook = static_cast<std::uint8_t>(mock_->hookCount);
        return true;
    };
    api_.RegisterSlotHookEx = [](MhwRngPluginId, const MhwRngHookDesc* hook) -> Word {
        mock_->hooks_ = *hook;
        return 1;
    };
    api_.UnregisterSlotHookHandle = [](MhwRngPluginId, Word) {};
    api_.RegisterLifecycleHook = [](MhwRngPluginId, MhwRngLifecycleFn fn, void* data) -> Word {
        mock_->life_ = fn;
        mock_->lifeData_ = data;
        return 2;
    };
    api_.UnregisterLifecycleHook = [](MhwRngPluginId, Word) {};
    api_.RegisterMainThreadTick = [](MhwRngPluginId, MhwRngMainThreadTickFn fn, void* data) -> Word {
        mock_->tick_ = fn;
        mock_->tickData_ = data;
        return 3;
    };
    api_.UnregisterMainThreadTick = [](MhwRngPluginId, Word) {};
    api_.RegisterSubcommand = [](MhwRngPluginId, const char* name, const char*, const char*,
                                 MhwRngSubcommandFn fn, void* data) {
        mock_->command_ = fn;
        mock_->commandData_ = data;
        return std::strcmp(name, "awaken") == 0;
    };
    api_.RegisterSubcommandCompleter = [](MhwRngPluginId owner, const char* name,
                                         MhwRngSubcommandCompleteFn fn, void*) {
        REQUIRE(owner == 7 && mock_->command_ && std::strcmp(name, "awaken") == 0);
        mock_->complete_ = fn;
        return true;
    };
    module_ = loadFixturePlugin();
    REQUIRE(module_);
    using Init = bool (*)(const MhwRngHostApi*, MhwRngPluginId);
    auto init = reinterpret_cast<Init>(GetProcAddress(module_, "MhwRngPlugin_Init"));
    shutdown_ = reinterpret_cast<void (*)()>(GetProcAddress(module_, "MhwRngPlugin_Shutdown"));
    REQUIRE(init && shutdown_ && init(&api_, 7));
    REQUIRE(hooks_.rva == game::FinalDraw && hooks_.preFn && hooks_.postFn && command_ && tick_ &&
            complete_);
}

NativeFixture::NativeFixture() {
    mock_ = this;
    mapOriginalText();
    setupResources();
    setupHost();
    reset(2, 17, {1, 0, 0, 0, 0, 0});
}

NativeFixture::~NativeFixture() {
    shutdown_();
    FreeLibrary(module_);
    VirtualFree(reinterpret_cast<void*>(image_), 0, MEM_RELEASE);
    mock_ = nullptr;
}

void NativeFixture::selectWeapon(Word index) {
    index_ = index;
    put(ui() + 0x3178, index_);
    put(equip() + 0x18, Word(1));
    put(equip() + 0x20, Word(11));
    put(equip() + 0x24, Word(247));
    auto stack = reinterpret_cast<Address>(stack_.data());
    put(stack + 0x80, image_ + 0x52bf80);
    put(stack + 0x88, ui());
    put(stack + 0x30, equip());
    put(stack + 0xc8, Word(3));
    regs_ = {};
    regs_.rdi = ui();
    regs_.callerRsp = stack;
    regs_.callerRip = image_ + game::FinalDraw;
    draw_ = {};
    draw_.exeBase = image_;
    draw_.exeEnd = api_.exeEnd;
    draw_.structSize = sizeof(draw_);
    draw_.sourceKind = kMhwRngSrcMtNrandPrivate;
    draw_.callSiteRva = draw_.origReturnRva = game::FinalDraw;
    draw_.rngInstance = ui() + 0x3350;
    draw_.callerRegs = &regs_;
    draw_.returnAddrSlot = reinterpret_cast<const void*>(stack);
}

void NativeFixture::reset(Word seed, Word savedSeed, const EquipWords& slots) {
    std::fill(ui_.begin(), ui_.end(), static_cast<unsigned char>(0));
    std::fill(save_.begin(), save_.end(), static_cast<unsigned char>(0));
    selectWeapon(0);
    setSkills(slots);
    put(equip() + 0x28, savedSeed);
    setSource(-1);
    using Init = void(__fastcall*)(void*, Word);
    reinterpret_cast<Init>(image_ + 0x2174dc0)(reinterpret_cast<void*>(ui() + 0x3350), seed);
}

void NativeFixture::command(std::initializer_list<const char*> args) {
    chat.clear();
    command_(int(args.size()), args.begin(), "", commandData_);
}

std::vector<std::string> NativeFixture::complete(std::initializer_list<const char*> prior,
                                                 const char* prefix) {
    std::vector<std::string> matches;
    const auto sink = +[](const char* candidate, void* context) {
        static_cast<std::vector<std::string>*>(context)->emplace_back(candidate);
    };
    complete_("awaken", static_cast<int>(prior.size()), prior.begin(), prefix, sink, &matches,
              nullptr);
    return matches;
}

bool NativeFixture::contains(const char* needle) const {
    return std::any_of(chat.begin(), chat.end(),
                       [&](const auto& line) { return line.find(needle) != std::string::npos; });
}

void NativeFixture::tick() {
    tick_(0, tickData_);
}

void NativeFixture::configureSparseWeights(bool sparse) {
    for (Word id = 1; id < 19; ++id) {
        bool allowed = !sparse || id == 5 || id == 10 || id == 15 || id == 16;
        put(ability(AbilityId(id)) + 0x24 + 11, static_cast<unsigned char>(allowed));
    }
    put(ability(16) + 0x10, Word(sparse ? 5 : 1));
    for (auto row : weights_.pointers) {
        for (unsigned grade = 1; grade <= 5; ++grade) {
            put(row + 8 + (grade - 1) * 2, std::int16_t(sparse ? (grade == 5 ? 100 : 0) : 20));
        }
    }
}

void NativeFixture::upgradeChance(std::int16_t percent) {
    for (auto row : upgrades_.pointers) {
        put(row + 0x10, percent);
    }
}

void NativeFixture::confirm(unsigned candidate, int destination) {
    REQUIRE(candidate < 3 && destination >= -1 && destination < 5);
    put(ui() + 0x3368, Word(candidate));
    put(ui() + 0x3360, destination);
    const auto selected = get<AbilityId>(ui() + 0x334a + 2 * get<Word>(ui() + 0x3368));
    const int slot = get<int>(ui() + 0x3360);
    using Apply = void(__fastcall*)(void*, AbilityId, int);
    using Advance = void(__fastcall*)(void*);
    reinterpret_cast<Apply>(image_ + 0xb1c860)(reinterpret_cast<void*>(equip()), selected, slot);
    reinterpret_cast<Advance>(image_ + 0xb1c480)(reinterpret_cast<void*>(equip()));
    using AcceptedSeed = Word(__fastcall*)(void*);
    using Init = void(__fastcall*)(void*, Word);
    const Word seed =
        reinterpret_cast<AcceptedSeed>(image_ + 0xb1bab0)(reinterpret_cast<void*>(equip()));
    reinterpret_cast<Init>(image_ + 0x2174dc0)(reinterpret_cast<void*>(ui() + 0x3350), seed);
    reinterpret_cast<Advance>(image_ + 0xb1c630)(reinterpret_cast<void*>(equip()));
}

void NativeFixture::generate() {
    Word count = 0;
    using Generate = void(__fastcall*)(void*, Word*);
    auto menu = reinterpret_cast<void*>(ui());
    reinterpret_cast<Generate>(image_ + 0x52bb40)(menu, &count);
    reinterpret_cast<Generate>(image_ + 0x52b660)(menu, &count);
    REQUIRE(count == 3);
}

Word NativeFixture::nativeDraw(RandomWords& copy) const {
    using Native = Word(__fastcall*)(RandomWords*);
    return reinterpret_cast<Native>(image_ + 0x2174e30)(&copy);
}

Word NativeFixture::previewDraw() const {
    auto copy = randomWords();
    return nativeDraw(copy);
}

void NativeFixture::finalize() {
    using Native = void(__fastcall*)(void*);
    reinterpret_cast<Native>(image_ + 0x52b8c0)(reinterpret_cast<void*>(ui()));
}

unsigned NativeFixture::runPre() {
    draw_.callFlags = kMhwRngDrawFlagHasRegs;
    MhwRngHookDecision decision{};
    hooks_.preFn(&draw_, &decision, hooks_.userData);
    return decision.action;
}

unsigned NativeFixture::runPost(Word vanilla, bool conflict) {
    draw_.callFlags = kMhwRngDrawFlagHasRegs | kMhwRngDrawFlagHasVanilla | kMhwRngDrawFlagPostDraw |
                      kMhwRngDrawFlagCanModify;
    draw_.vanillaValue0 = draw_.finalValue0 = vanilla;
    if (conflict) {
        ++draw_.finalValue0;
        draw_.callFlags |= kMhwRngDrawFlagOverridden;
    }
    MhwRngHookDecision decision{};
    hooks_.postFn(&draw_, &decision, hooks_.userData);
    return decision.action;
}

Bytes NativeFixture::gearBytes() const {
    const auto* data = reinterpret_cast<const unsigned char*>(equip());
    return {data, data + 0x98};
}
} // namespace awakening::test
