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
static uint8_t* metaClass; static void* slotClass;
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
    else if (n == "GetCachedGeometry") memcpy(p, (uint8_t*)o + 0x400, 20);
    else if (n == "SpawnObject") { auto* w = New(At<void*>(p, 0), "Spawned"); At<void*>(p, 16) = w; At<double>(w, 0x310) = At<double>(w, 0x318) = 1; At<double>(w, 0x340) = At<double>(w, 0x348) = 0.5; At<float>(w, 0x360) = 1; }
    else if (n == "AddChildToCanvas") { auto& a = At<Array>(o, 0x100); void* sl = New(slotClass, "NewSlot"); At<void*>(sl, 0x30) = At<void*>(p, 0); auto** d = new void*[a.num + 1]; memcpy(d, a.data, a.num * 8); d[a.num] = sl; a = {d, a.num + 1, a.num + 1}; At<void*>(p, 8) = sl; }
    else if (n == "SetColorAndOpacity") memcpy((uint8_t*)o + 0x370, p, 16);
    else if (n == "SetRenderTransform") memcpy((uint8_t*)o + 0x300, p, 52);
    else if (n == "SetZOrder") At<int>(o, 0x80) = *(int*)p;
    else if (n == "SetVisibility") At<uint8_t>(o, 0x364) = *(uint8_t*)p;
    else if (n == "SetRenderTranslation") memcpy((uint8_t*)o + 0x300, p, 16);
    else if (n == "SetRenderScale") memcpy((uint8_t*)o + 0x310, p, 16);
    else if (n == "SetOffsets") memcpy((uint8_t*)o + 0x38, p, 16);
    else if (n == "SetDesiredSizeInViewport") memcpy((uint8_t*)o + 0x500, p, 16);
}
static int bad = 0; static void* made(int i) { return i < arr.numElements ? items[i].object : nullptr; }
static uint8_t patchByte = 1;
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
    for (const char* n : {"RenderTransform", "RenderTransformPivot"}) Prop(uw, n, n[15] ? 0x340 : 0x300);
    Func(uw, "SetRenderTranslation", 16); Func(uw, "SetRenderScale", 16); Func(uw, "GetCachedGeometry", 0x38);
    auto *imgC = Class("Image"), *brush = Class("SlateBrush"), *tex = Class("Texture2D"); Prop(imgC, "Brush", 0x180); Prop(brush, "ResourceObject", 0x20); Prop(brush, "TintColor", 0x30);
    Prop(imgC, "RenderTransform", 0x300); Prop(imgC, "RenderTransformPivot", 0x340);
    At<void*>(FindProperty(imgC, "Brush").raw, off::StructType) = brush;
    slotClass = cs; auto* gs = Class("GameplayStatics"); Func(gs, "SpawnObject", 24); Func(cp, "AddChildToCanvas", 16);
    Func(imgC, "SetColorAndOpacity", 16); Func(imgC, "SetRenderTransform", 56); Func(imgC, "SetRenderOpacity", 4); Func(imgC, "SetVisibility", 1); Func(imgC, "SetRenderScale", 16); Func(cs, "SetAnchors", 32); Func(cs, "SetZOrder", 4);
    Prop(imgC, "RenderOpacity", 0x360); Prop(imgC, "Visibility", 0x364); Prop(imgC, "ColorAndOpacity", 0x370);
    G.constrainMask = &patchByte; G.constrainField = 0x269;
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
    // Backgrounds: a difficulty menu with velvet, a box drawn on a full-size texture, a band and a button, plus a movie player.
    vpW = 3440; onScreen[0] = onScreen[1] = nullptr;
    auto geo = [&](uint8_t* w, float gw, float gh, float x, float y) { float g[5] = {gw, gh, float(4 / 3.0), x, y}; memcpy(w + 0x400, g, 20); At<float>(w, 0x360) = 1; for (int c = 0; c < 4; ++c) At<float>(w, 0x370 + c * 4) = 1; At<double>(w, 0x310) = At<double>(w, 0x318) = 1; At<double>(w, 0x340) = At<double>(w, 0x348) = 0.5; };
    auto image = [&](const char* n, const char* r, float gw, float gh, float x, float y) { auto* w = New(imgC, n); geo(w, gw, gh, x, y); if (r) At<void*>(w, 0x1A0) = New(tex, r); return w; };
    auto screen = [&](const char* c, std::vector<uint8_t*> kids) {
        auto *w = New(Class(c, uw), c), *tr = New(wt, "T2"), *rt = New(cp, "R2"); geo(rt, 1920, 1080, 440, 0); geo(w, 1920, 1080, 440, 0);
        At<void*>(w, 0x100) = tr; At<void*>(tr, 0x30) = rt; auto** d = new void*[kids.size()];
        for (size_t i = 0; i < kids.size(); ++i) { auto* sl = New(cs, "S2"); At<void*>(sl, 0x30) = kids[i]; d[i] = sl; }
        At<Array>(rt, 0x100) = {d, int(kids.size()), int(kids.size())}; return w; };
    auto *velvet = image("Image_1", "T_Velvet", 1920, 1080, 440, 0), *box = image("Image_2", "T_ChocorateBox", 1920, 1080, 440, 0), *mask = image("Image_3", "T_UI_Difficulty_BGMask", 1920, 1080, 440, 0);
    auto *band = image("Image_4", nullptr, 1920, 80, 440, 1300), *button = image("BG_Button", "T_BG", 300, 80, 500, 900), *film = image("Image_5", "MI_Film", 1920, 1080, 440, 0), *hudFrame = image("Scope", "T_Scope", 1920, 1080, 440, 0);
    auto *inner = screen("WB_Difficulty_Body_C", {velvet, box, mask, band, button}); auto *menu = screen("WB_Difficulty_Menu_C", {inner});
    onScreen[0] = menu; onScreen[2] = screen("WB_MoviePlayer_C", {film}); onScreen[3] = screen("WB_PlayerHUD_X_C", {hudFrame});
    auto sx = [](uint8_t* w) { return At<double>(w, 0x310); }; auto sy = [](uint8_t* w) { return At<double>(w, 0x318); };
    const double f = 3440 / 2560.0;
    for (int i = 0; i < 3; ++i) fix::Update(E);
    CHECK(fabs(sx(velvet) - f) < 0.001 && sx(velvet) == sy(velvet)); CHECK(sx(box) == 1); CHECK(fabs(sx(mask) - f) < 0.001);
    CHECK(fabs(sx(band) - f) < 0.001 && sy(band) == 1); CHECK(sx(button) == 1); CHECK(sx(film) == 1 && sy(film) == 1); CHECK(sx(hudFrame) == 1);
    CHECK(patchByte == 0);
    std::vector<uint8_t*> sides; for (int i = 0; i < arr.numElements; ++i) if (made(i) && ObjName(made(i)) == "Spawned") sides.push_back((uint8_t*)made(i));
    CHECK(sides.size() == 2);  // one pair, for the video only, and never created again
    CHECK(At<double>(sides[0], 0x300) == -1920 && At<double>(sides[1], 0x300) == 1920 && sx(sides[0]) == 1 && sy(sides[0]) == 1);
    CHECK(At<void*>(sides[0], 0x1A0) == nullptr && At<float>(sides[0], 0x370) == 0 && At<float>(sides[0], 0x378) == 0 && At<float>(sides[0], 0x37C) == 1);  // solid black
    CHECK(At<int>(((void**)At<Array>(At<void*>(At<void*>(onScreen[2], 0x100), 0x30), 0x100).data)[1], 0x80) == -1000); CHECK(sides[0][0x364] == 3);
    At<float>(film, 0x37C) = 0.5; fix::Update(E); CHECK(At<float>(sides[1], 0x37C) == 0.5);  // fades with the video
    film[0x364] = 1; fix::Update(E); CHECK(sides[0][0x364] == 1 && sides[1][0x364] == 1); film[0x364] = 0; fix::Update(E);
    for (int i = 0; i < 9; ++i) fix::Update(E);
    CHECK(sides[0][0x364] == 3); CHECK(calls["SpawnObject"] == 2);
    vpW = 5120; for (int i = 0; i < 9; ++i) fix::Update(E); CHECK(fabs(sx(velvet) - 2) < 0.001); CHECK(sx(film) == 1);
    At<double>(velvet, 0x310) = 1.7; for (int i = 0; i < 9; ++i) fix::Update(E); CHECK(sx(velvet) == 1.7); At<double>(velvet, 0x310) = 2;  // animated by the game
    vpW = 2560; for (int i = 0; i < 9; ++i) fix::Update(E); CHECK(sx(velvet) == 1 && sx(film) == 1 && patchByte == 1);
    // HUD: parts go to the real edges and markers stay.
    vpW = 3440; for (void*& w : onScreen) w = nullptr;
    auto part = [&](const char* n, float x, float w16) { auto* w = New(uw, n); geo(w, w16, 100, 440 + x * 4 / 3, 50); return w; };
    auto *life = part("LifeGauge", 40, 400), *ammo = part("WeaponQuick", 1500, 380), *mid = part("Notice", 800, 320), *lock = part("WB_Lockon", 200, 50), *foe = part("Bubble", 300, 60);
    auto* hudW = screen("WB_PlayerHUD_New_C2", {life, ammo, mid, lock, foe}); At<void*>(hudW, off::ObjClass) = Class("WB_PlayerHUD_New_C", uw);
    auto slotOf = [&](int i) { return (uint8_t*)At<Array>(At<void*>(At<void*>(hudW, 0x100), 0x30), 0x100).data[i]; };
    uint8_t* kids[] = {life, ammo, mid, lock, foe}; float at[] = {40, -420, 800, 200, 300};
    for (int i = 0; i < 5; ++i) { At<void*>(kids[i], 0x28) = slotOf(i); At<float>(slotOf(i), 0x38) = at[i]; At<float>(slotOf(i), 0x40) = 77; }
    auto x = [&](int i) { return At<float>(slotOf(i), 0x38); };
    onScreen[0] = hudW; for (int i = 0; i < 3; ++i) fix::Update(E);
    CHECK(fabs(x(0) - (40 - 330)) < 0.1 && fabs(x(1) - (-420 + 330)) < 0.1 && x(2) == 800 && x(3) == 200); CHECK(At<float>(slotOf(0), 0x40) == 77);  // width kept
    for (int i = 0; i < 40; ++i) fix::Update(E);
    CHECK(fabs(x(0) + 290) < 0.1);
    At<float>(slotOf(0), 0x38) = 60; fix::Update(E); CHECK(fabs(x(0) - (60 - 330)) < 0.1);  // the game places it again
    for (int i = 0; i < 20; ++i) { At<float>(slotOf(4), 0x38) = 300 + float(i); fix::Update(E); }
    CHECK(x(4) == 319);  // follows an enemy
    At<void*>(P, 0x108) = New(paper, "R2"); fix::Update(E); CHECK(fabs(x(0) - 60) < 0.1); At<void*>(P, 0x108) = nullptr;
    vpW = 2560; for (int i = 0; i < 2; ++i) fix::Update(E); CHECK(fabs(x(0) - 60) < 0.1 && fabs(x(1) + 420) < 0.1);
    puts(bad ? "FAILED" : "all checks passed"); return bad;
}
