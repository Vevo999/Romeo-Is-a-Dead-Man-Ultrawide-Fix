// Runs the fix against a small fake Unreal object graph that uses the real memory layout.
#include "../src/fix.hpp"
#include <cstdio>
#include <deque>
#include <map>
using namespace ue;

static uint8_t pool[0x40], block[1 << 17]; static size_t top = 2;
static uint32_t Name(const std::string& s) {
    static std::map<std::string, uint32_t> m; if (m.count(s)) return m[s];
    uint32_t id = uint32_t(top / 2); *(uint16_t*)(block + top) = uint16_t(s.size() << 6);
    memcpy(block + top + 2, s.data(), s.size()); top += 2 + s.size(); top += top & 1; return m[s] = id;
}
static ObjectItem items[4096]; static ObjectItem* chunks[] = {items}; static ObjectArray arr{chunks, nullptr, 4096, 0, 1, 1};
static void* vtable[100]; static std::map<std::string, int> calls;
static uint8_t* New(void* cls, const std::string& name, bool add = true) {
    auto* o = (uint8_t*)calloc(1, 0x600); At<void*>(o, 0) = vtable; At<void*>(o, off::ObjClass) = cls; At<uint32_t>(o, off::ObjName) = Name(name);
    if (add) { At<int>(o, 0xC) = arr.numElements; items[arr.numElements++] = {o, 0, 0, 0, 0}; } return o;
}
static uint8_t* metaClass;
static uint8_t* Class(const char* n, void* super = nullptr) { auto* c = New(metaClass, n); At<void*>(c, off::Super) = super; At<void*>(c, off::ClassCDO) = New(c, std::string("Default__") + n); At<uint32_t>(At<void*>(c, off::ClassCDO), 8) = 0x10; return c; }
static void Prop(uint8_t* c, const char* n, int o, int mask = 0xFF) { auto* p = (uint8_t*)calloc(1, 0x80); At<uint32_t>(p, off::PropName) = Name(n); At<int>(p, off::PropOffset) = o; p[off::BoolMask] = uint8_t(mask); At<void*>(p, off::PropNext) = At<void*>(c, off::ChildProps); At<void*>(c, off::ChildProps) = p; }
static void Func(uint8_t* c, const char* n, int parms) { auto* f = New(nullptr, n, false); At<uint16_t>(f, off::FuncParmsSize) = uint16_t(parms); At<void*>(f, off::FieldNext) = At<void*>(c, off::Children); At<void*>(c, off::Children) = f; }
static double vpW = 3440, vpH = 1440; static void* onScreen[8];
static void ProcessEvent(void* o, void* f, void* p) {
    auto n = ObjName(f); ++calls[n];
    if (n == "GetViewportSize") { At<double>(p, 8) = vpW; At<double>(p, 16) = vpH; }
    else if (n == "GetViewportScale") At<float>(p, 8) = float(vpH / 1080);
    else if (n == "SetConstraintAspectRatio") At<uint8_t>(o, 0x269) = (At<uint8_t>(o, 0x269) & ~1) | *(uint8_t*)p;
    else if (n == "SetAspectRatioAxisConstraint") { At<uint8_t>(o, 0x269) |= 8; At<uint8_t>(o, 0x26A) = *(uint8_t*)p; }
    else if (n == "IsInViewport") { for (void* w : onScreen) if (w == o) *(uint8_t*)p = 1; }
    else if (n == "SetOffsets") memcpy((uint8_t*)o + 0x38, p, 16);
    else if (n == "SetDesiredSizeInViewport") memcpy((uint8_t*)o + 0x500, p, 16);
}
static int bad = 0;
#define CHECK(x) do { if (!(x)) { ++bad; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

int main() {
    G.objects = &arr; G.namePool = pool; At<void*>(pool, 0x10) = block; G.processEventIndex = 76; vtable[76] = (void*)ProcessEvent;
    metaClass = New(nullptr, "Class"); At<void*>(metaClass, off::ObjClass) = metaClass;
    auto *eng = Class("GameEngine"), *vpc = Class("GameViewportClient"), *wld = Class("World"), *gi = Class("GameInstance"), *lp = Class("LocalPlayer"), *pcc = Class("SevPlayerControllerCharacter"), *paper = Class("PaperCharacter");
    auto *cam = Class("CameraComponent"), *cine = Class("CineCameraComponent", cam), *uw = Class("UserWidget"), *lib = Class("WidgetLayoutLibrary"), *ps = Class("PanelSlot"), *cs = Class("CanvasPanelSlot", ps), *pw = Class("PanelWidget"), *cp = Class("CanvasPanel", pw), *wt = Class("WidgetTree");
    Prop(eng, "GameViewport", 0x100); Prop(vpc, "World", 0x78); Prop(wld, "OwningGameInstance", 0x100); Prop(gi, "LocalPlayers", 0x38); Prop(lp, "PlayerController", 0x30); Prop(lp, "AspectRatioAxisConstraint", 0xB8); Prop(pcc, "AcknowledgedPawn", 0x100); Prop(pcc, "mpPlayer2D", 0x108);
    Prop(cam, "bConstrainAspectRatio", 0x269, 1); Prop(cam, "bOverrideAspectRatioAxisConstraint", 0x269, 8); Prop(cam, "AspectRatioAxisConstraint", 0x26A);
    Func(cam, "SetConstraintAspectRatio", 1); Func(cam, "SetAspectRatioAxisConstraint", 1);
    Prop(uw, "WidgetTree", 0x100); Prop(uw, "Slot", 0x28); Prop(ps, "Content", 0x30); Prop(cs, "LayoutData", 0x38); Prop(pw, "Slots", 0x100); Prop(wt, "RootWidget", 0x30);
    Func(uw, "IsInViewport", 1); Func(uw, "SetDesiredSizeInViewport", 16); Func(uw, "SetAlignmentInViewport", 16); Func(uw, "SetAnchorsInViewport", 32); Func(cs, "SetOffsets", 16); Func(lib, "GetViewportSize", 24); Func(lib, "GetViewportScale", 12);
    auto *E = New(eng, "E"), *V = New(vpc, "V"), *W = New(wld, "W"), *I = New(gi, "I"), *L = New(lp, "L"), *P = New(pcc, "P"), *C = New(cine, "Cam");
    At<void*>(E, 0x100) = V; At<void*>(V, 0x78) = W; At<void*>(W, 0x100) = I; void* players[] = {L}; At<Array>(I, 0x38) = {players, 1, 1}; At<void*>(L, 0x30) = P; L[0xB8] = 1; C[0x269] = 1;
    auto *hudC = Class("WB_PlayerHUD_New_C", uw), *fadeC = Class("WB_Fade_C", uw);
    auto *hud = New(hudC, "Hud"), *fade = New(fadeC, "Fade"), *top = New(fadeC, "TopFade"), *T = New(wt, "T"), *root = New(cp, "Root"), *slot = New(cs, "Slot");
    At<void*>(hud, 0x100) = T; At<void*>(T, 0x30) = root; void* slots[] = {slot}; At<Array>(root, 0x100) = {slots, 1, 1}; At<void*>(slot, 0x30) = fade; At<void*>(fade, 0x28) = slot;
    onScreen[0] = hud; onScreen[1] = top;

    vpW = 2560; for (int i = 0; i < 5; ++i) fix::Update(E);
    CHECK(fix::S.ready); CHECK(calls["SetConstraintAspectRatio"] == 0 && calls["IsInViewport"] == 0 && L[0xB8] == 1);  // 16:9 untouched
    vpW = 3440; fix::Update(E);
    CHECK(L[0xB8] == 0); CHECK(!(C[0x269] & 1)); CHECK(C[0x269] & 8);
    CHECK(At<double>(hud, 0x500) == 1920 && At<double>(hud, 0x508) == 1080); CHECK(At<double>(top, 0x500) == 0);
    CHECK(fabs(At<float>(slot, 0x38) + 330) < 0.01 && At<float>(slot, 0x3C) == 0 && fabs(At<float>(slot, 0x40) + 330) < 0.01);
    int before = calls["SetConstraintAspectRatio"]; for (int i = 0; i < 60; ++i) fix::Update(E);
    CHECK(calls["SetConstraintAspectRatio"] == before); CHECK(calls["SetDesiredSizeInViewport"] <= 4);
    At<void*>(P, 0x108) = New(paper, "Romeo2D"); fix::Update(E); CHECK(C[0x269] & 1);   // 2D ship keeps bars
    At<void*>(P, 0x108) = nullptr; fix::Update(E); CHECK(!(C[0x269] & 1));
    vpW = 5120; fix::Update(E); CHECK(fabs(At<float>(slot, 0x38) + 960) < 0.01);        // 32:9
    items[At<int>(C, 0xC)].object = nullptr; memset(C, 0xDD, 0x600); fix::Update(E); CHECK(fix::S.cameras.empty()); // destroyed object
    vpW = 2560; for (int i = 0; i < 31; ++i) fix::Update(E); CHECK(At<float>(slot, 0x38) == 0 && At<double>(hud, 0x500) == 1920); // back to 16:9
    onScreen[0] = nullptr; fix::Update(E); int n = calls["SetAnchorsInViewport"]; onScreen[0] = hud; fix::Update(E); CHECK(calls["SetAnchorsInViewport"] == n + 1);
    puts(bad ? "FAILED" : "all checks passed"); return bad;
}
