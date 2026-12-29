// The ultrawide fix itself. Runs on the game thread after UGameEngine::Tick.
#pragma once
#include "ue.hpp"
#include <cmath>
#include <cstdarg>
#include <set>

namespace fix {
using namespace ue;

struct Config {
    bool enabled = true, cameras = true, interface_ = true, logWidgets = false;
    int scanPerFrame = 65536;
    std::set<std::string> fullWidth{"WB_Fade_C", "WB_CinemaScope_C", "WB_CinematicPauseMenu_C", "WB_SimplePauseMenu_C", "WB_PauseMenu_Option2_C"};
    std::set<std::string> ignore;
};
inline Config cfg;
inline FILE* logFile = nullptr;
inline void Log(const char* f, ...) {
    if (!logFile) return;
    va_list a; va_start(a, f); vfprintf(logFile, f, a); va_end(a);
    fputc('\n', logFile); fflush(logFile);
}

constexpr float TARGET = 16.0f / 9.0f;
enum Kind : uint8_t { None = 0, Camera = 1, Widget = 2, Panel = 4, CanvasSlot = 8, Paper = 16, FullWidth = 32, Ignored = 64, Known = 128 };

struct Vec2 { double x, y; };
struct Anchors { Vec2 min, max; };
struct Margin { float l, t, r, b; };

struct Functions {
    void *setConstraint{}, *setAxis{}, *inViewport{}, *setSize{}, *setAlign{}, *setAnchors{}, *setOffsets{}, *vpSize{}, *vpScale{}, *layoutCDO{};
};
inline Functions fn;

struct Tracked { int32_t index; void* obj; void* cls; bool shown; float w, h; };
struct State {
    bool ready = false, failed = false, touched = false, is2D = false;
    int retry = 0, cursor = 0;
    uint32_t frame = 0;
    float slateW = 0, slateH = 0, boxW = 0, boxH = 0;
    std::unordered_map<void*, std::pair<uint32_t, uint8_t>> kinds;
    std::unordered_map<void*, Tracked> cameras, widgets;
    std::set<std::string> logged;
};
inline State S;

inline uint8_t KindOf(void* cls) {
    auto& e = S.kinds[cls];
    uint32_t id = NameId(cls);
    if ((e.second & Known) && e.first == id) return e.second;
    uint8_t k = Known;
    for (void* c = cls; c; c = At<void*>(c, off::Super)) {
        std::string n = ObjName(c);
        if (n == "CameraComponent") k |= Camera;
        else if (n == "UserWidget") k |= Widget;
        else if (n == "PanelWidget") k |= Panel;
        else if (n == "CanvasPanelSlot") k |= CanvasSlot;
        else if (n == "PaperCharacter") k |= Paper;
        if (cfg.fullWidth.count(n)) k |= FullWidth;
        if (cfg.ignore.count(n)) k |= Ignored;
    }
    e = {id, k};
    return k;
}

inline void* Need(void* cls, const char* name, int parms) {
    void* f = cls ? FindFunction(cls, name) : nullptr;
    int size = f ? At<uint16_t>(f, off::FuncParmsSize) : -1;
    if (size == parms) return f;
    Log("ERROR: function %s: expected %d parameter bytes, found %d", name, parms, size);
    S.failed = true;
    return nullptr;
}
inline void NeedProperty(void* cls, const char* name) {
    if (cls && FindProperty(cls, name).offset >= 0) return;
    Log("ERROR: property %s not found", name);
    S.failed = true;
}

inline void Init() {
    void *cam = nullptr, *uw = nullptr, *lib = nullptr, *slot = nullptr, *panel = nullptr, *tree = nullptr;
    for (int32_t i = 0; i < G.objects->numElements; ++i) {
        auto* it = Item(i);
        if (!it || !it->object || (it->flags & ITEM_SKIP)) continue;
        void* cls = ClassOf(it->object);
        if (!cls || ClassOf(cls) != cls) continue;  // only native UClass objects: the class of UClass is itself
        std::string n = ObjName(it->object);
        if (n == "CameraComponent") cam = it->object;
        else if (n == "UserWidget") uw = it->object;
        else if (n == "WidgetLayoutLibrary") lib = it->object;
        else if (n == "CanvasPanelSlot") slot = it->object;
        else if (n == "PanelWidget") panel = it->object;
        else if (n == "WidgetTree") tree = it->object;
    }
    if (!cam || !uw || !lib || !slot || !panel || !tree) return;  // still loading
    fn.setConstraint = Need(cam, "SetConstraintAspectRatio", 1);
    fn.setAxis = Need(cam, "SetAspectRatioAxisConstraint", 1);
    fn.inViewport = Need(uw, "IsInViewport", 1);
    fn.setSize = Need(uw, "SetDesiredSizeInViewport", 16);
    fn.setAlign = Need(uw, "SetAlignmentInViewport", 16);
    fn.setAnchors = Need(uw, "SetAnchorsInViewport", 32);
    fn.setOffsets = Need(slot, "SetOffsets", 16);
    fn.vpSize = Need(lib, "GetViewportSize", 24);
    fn.vpScale = Need(lib, "GetViewportScale", 12);
    fn.layoutCDO = At<void*>(lib, off::ClassCDO);
    for (auto* p : {"bConstrainAspectRatio", "AspectRatioAxisConstraint", "bOverrideAspectRatioAxisConstraint"}) NeedProperty(cam, p);
    NeedProperty(uw, "WidgetTree"); NeedProperty(uw, "Slot"); NeedProperty(slot, "LayoutData"); NeedProperty(slot, "Content");
    NeedProperty(panel, "Slots"); NeedProperty(tree, "RootWidget");
    if (!fn.layoutCDO) S.failed = true;
    S.ready = !S.failed;
    Log(S.ready ? "Ready. The fix is active." : "The game changed too much for this version. The fix stays off.");
}

inline bool GetBool(void* o, const char* name) {
    auto p = FindProperty(ClassOf(o), name);
    return p.offset >= 0 && (At<uint8_t>(o, p.offset + p.byteOffset) & p.mask);
}

inline bool Alive(const Tracked& t) {
    auto* it = Item(t.index);
    return it && it->object == t.obj && !(it->flags & ITEM_SKIP) && ClassOf(t.obj) == t.cls;
}

inline void Discover() {
    int n = G.objects->numElements;
    int budget = cfg.scanPerFrame > 0 ? std::min(cfg.scanPerFrame, n) : n;
    for (; budget > 0; --budget) {
        if (S.cursor >= n) S.cursor = 0;
        int i = S.cursor++;
        auto* it = Item(i);
        if (!it || !it->object || (it->flags & ITEM_SKIP)) continue;
        void* o = it->object; void* cls = ClassOf(o);
        if (!cls || (At<uint32_t>(o, off::ObjFlags) & RF_CDO_OR_ARCHETYPE)) continue;
        uint8_t k = KindOf(cls);
        if (!(k & (Camera | Widget))) continue;
        auto& map = (k & Camera) ? S.cameras : S.widgets;
        auto [e, added] = map.try_emplace(o, Tracked{i, o, cls, false, 0, 0});
        if (!added && (e->second.index != i || e->second.cls != cls)) e->second = {i, o, cls, false, 0, 0};
    }
}

inline void FixCamera(void* cam) {
    if (GetBool(cam, "bConstrainAspectRatio") != S.is2D) {
        uint8_t v = S.is2D;
        Call(cam, fn.setConstraint, &v);
    }
    auto* axis = Ptr<uint8_t>(cam, "AspectRatioAxisConstraint");
    if (*axis != 0 || !GetBool(cam, "bOverrideAspectRatioAxisConstraint")) {
        uint8_t keepVerticalFov = 0;  // AspectRatio_MaintainYFOV
        Call(cam, fn.setAxis, &keepVerticalFov);
    }
}

// Fades and cinema bars nested in a 16:9 screen are stretched back over the whole monitor.
inline void Widen(void* w, float side, int depth = 0) {
    if (!w || depth > 64) return;
    uint8_t k = KindOf(ClassOf(w));
    if (k & FullWidth) {
        void* slot = GetObj(w, "Slot");
        if (slot && (KindOf(ClassOf(slot)) & CanvasSlot)) {
            Margin m{-side, 0, -side, 0};
            if (memcmp(Ptr<Margin>(slot, "LayoutData"), &m, sizeof m)) Call(slot, fn.setOffsets, &m);
        }
    }
    if (k & Panel)
        if (auto* a = Ptr<Array>(w, "Slots"))
            for (int i = 0; i < a->num; ++i)
                if (a->data[i]) Widen(GetObj(a->data[i], "Content"), side, depth + 1);
}

inline void FixWidget(Tracked& t) {
    uint8_t k = KindOf(t.cls);
    if (k & Ignored) return;
    if (GetObj(t.obj, "Slot")) { t.shown = false; return; }  // child of another widget
    uint8_t shown = 0;
    Call(t.obj, fn.inViewport, &shown);
    if (!shown) { t.shown = false; return; }
    bool refresh = !t.shown || t.w != S.slateW || t.h != S.slateH || (S.frame + t.index) % 30 == 0;
    if (refresh || (S.frame + t.index) % 8 == 0)
        if (void* tree = GetObj(t.obj, "WidgetTree")) Widen(GetObj(tree, "RootWidget"), (S.slateW - S.boxW) * 0.5f);
    if (!refresh) return;
    if (cfg.logWidgets) {
        std::string n = ObjName(t.cls);
        if (S.logged.insert(n).second) Log("On screen: %s (%s)", n.c_str(), (k & FullWidth) ? "full width" : "16:9");
    }
    t.shown = true; t.w = S.slateW; t.h = S.slateH;
    if (k & FullWidth) return;
    Vec2 size{S.boxW, S.boxH}, mid{0.5, 0.5};
    Anchors a{mid, mid};
    Call(t.obj, fn.setSize, &size);
    Call(t.obj, fn.setAlign, &mid);
    Call(t.obj, fn.setAnchors, &a);
}

inline void Update(void* engine) {
    if (!cfg.enabled || S.failed || !engine) return;
    if (!S.ready) {
        if (S.retry++ % 60 == 0) Init();
        if (!S.ready) return;
    }
    void* world = GetObj(GetObj(engine, "GameViewport"), "World");
    if (!world) return;

    struct { void* ctx; Vec2 ret; } size{world, {0, 0}};
    Call(fn.layoutCDO, fn.vpSize, &size);
    if (size.ret.x <= 0 || size.ret.y <= 0) return;
    float aspect = float(size.ret.x / size.ret.y);
    bool wide = aspect > TARGET + 0.01f;
    if (!wide && !S.touched) return;  // 16:9 or narrower: leave the game alone
    struct { void* ctx; float ret; } scale{world, 0};
    Call(fn.layoutCDO, fn.vpScale, &scale);
    if (!(scale.ret > 0)) return;

    float w = float(size.ret.x) / scale.ret, h = float(size.ret.y) / scale.ret;
    if (std::fabs(w - S.slateW) > 0.01f || std::fabs(h - S.slateH) > 0.01f)
        Log("Screen %.0fx%.0f, aspect %.3f, UI scale %.3f", size.ret.x, size.ret.y, aspect, scale.ret);
    S.slateW = w; S.slateH = h;
    S.boxW = wide ? h * TARGET : w; S.boxH = wide ? h : w / TARGET;
    S.touched = true; ++S.frame;

    bool now2D = false;
    auto* players = Ptr<Array>(GetObj(world, "OwningGameInstance"), "LocalPlayers");
    if (players && players->num > 0 && players->data[0]) {
        void* player = players->data[0];
        if (cfg.cameras)
            if (auto* axis = Ptr<uint8_t>(player, "AspectRatioAxisConstraint")) *axis = 0;
        if (void* pc = GetObj(player, "PlayerController")) {
            void* pawn = GetObj(pc, "AcknowledgedPawn");
            now2D = (pawn && (KindOf(ClassOf(pawn)) & Paper)) || GetObj(pc, "mpPlayer2D");
        }
    }
    if (now2D != S.is2D) Log(now2D ? "2D ship section: keeping 16:9" : "3D section: full width");
    S.is2D = now2D;

    Discover();
    for (auto it = S.cameras.begin(); it != S.cameras.end();) {
        if (!Alive(it->second)) { it = S.cameras.erase(it); continue; }
        if (cfg.cameras) FixCamera(it->first);
        ++it;
    }
    for (auto it = S.widgets.begin(); it != S.widgets.end();) {
        if (!Alive(it->second)) { it = S.widgets.erase(it); continue; }
        if (cfg.interface_) FixWidget(it->second);
        ++it;
    }
}
}  // namespace fix
