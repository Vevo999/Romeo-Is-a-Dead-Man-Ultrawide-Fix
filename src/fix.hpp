// The ultrawide fix itself. Runs on the game thread after UGameEngine::Tick.
#pragma once
#include "ue.hpp"
#include <cmath>
#include <algorithm>
#include <cstdarg>
#include <set>

namespace fix {
using namespace ue;

struct Config {
    bool enabled = true, cameras = true, interface_ = true, logWidgets = false;
    int scanPerFrame = 65536;
    std::set<std::string> fullWidth{"WB_Fade_C", "WB_CinemaScope_C", "WB_CinematicPauseMenu_C", "WB_SimplePauseMenu_C", "WB_PauseMenu_Option2_C"};
    std::set<std::string> ignore;
    bool backgrounds = true;    // zoom 16:9 menu backgrounds until they cover the screen
    float hudShift = 1.0f;      // how far the HUD parts go to the real screen edges, 0 = stay in the 16:9 area
    std::set<std::string> hudClasses{"WB_PlayerHUD_New_C", "WB_PlayerHUD_Horror_C"};
    // HUD parts that follow something in the scene or belong to the center.
    std::set<std::string> hudKeep{"lockon", "3dicon", "damage", "enemy", "reticle", "speech", "compass", "marker", "target", "keepout"};
    float videoZoom = 1.0f;     // highest zoom for pre-recorded videos, 1 = show the whole 16:9 video
    std::set<std::string> videoNames{"movie", "video", "media", "mp_", "mv_"};
    std::set<std::string> backgroundNames{"bg", "back", "black", "fade", "mask", "noise", "blur", "vignette"};
};
inline Config cfg;
inline FILE* logFile = nullptr;
inline void Log(const char* f, ...) {
    if (!logFile) return;
    va_list a; va_start(a, f); vfprintf(logFile, f, a); va_end(a);
    fputc('\n', logFile); fflush(logFile);
}

constexpr float TARGET = 16.0f / 9.0f;
enum Kind : uint16_t { None = 0, Camera = 1, Widget = 2, Panel = 4, CanvasSlot = 8, Paper = 16, FullWidth = 32, Ignored = 64, Known = 128, Image = 256, Hud = 512, Movie = 1024, Canvas = 2048, HudRoot = 4096 };

struct Vec2 { double x, y; };
struct Anchors { Vec2 min, max; };
struct Margin { float l, t, r, b; };

struct Functions {
    void *setConstraint{}, *setAxis{}, *inViewport{}, *setSize{}, *setAlign{}, *setAnchors{}, *setOffsets{}, *vpSize{}, *vpScale{}, *layoutCDO{}, *geometry{}, *setScale{}, *setTranslation{};
    // Black video sides. Optional: all of them or none.
    void *imageClass{}, *spawnCDO{}, *spawn{}, *addToCanvas{}, *setTransform{}, *setColor{}, *setOpacity{}, *setVisibility{}, *slotAnchors{}, *slotZ{};
};
inline Functions fn;

struct Tracked { int32_t index; void* obj; void* cls; bool shown; float w, h; int age = 0; bool video = false; };
struct Sides { Tracked side[2]; float opacity[2]; uint32_t seen = 0; void* owner = nullptr; };
struct HudPart {
    Tracked ref; int side = 0; bool known = false, dynamic = false;
    float base[2] = {}, applied = 0;  // canvas offsets (left, right) without the shift, and the shift
    int moves = 0; uint32_t lastMove = 0;
};
struct State {
    bool ready = false, failed = false, touched = false, is2D = false;
    int retry = 0, cursor = 0;
    uint32_t frame = 0;
    float slateW = 0, slateH = 0, boxW = 0, boxH = 0;
    std::unordered_map<void*, std::pair<uint32_t, uint16_t>> kinds;
    std::unordered_map<void*, Tracked> cameras, widgets;
    std::set<std::string> logged;
    std::unordered_map<void*, HudPart> hud;
    std::unordered_map<void*, Sides> sides;  // video image -> the black panels at its sides
    std::unordered_map<void*, std::pair<double, double>> scaled;  // render scale that the fix gave to a widget
};
inline State S;

inline uint16_t KindOf(void* cls) {
    auto& e = S.kinds[cls];
    uint32_t id = NameId(cls);
    if ((e.second & Known) && e.first == id) return e.second;
    uint16_t k = Known;
    for (void* c = cls; c; c = At<void*>(c, off::Super)) {
        std::string n = ObjName(c);
        if (n == "CameraComponent") k |= Camera;
        else if (n == "UserWidget") k |= Widget;
        else if (n == "PanelWidget") k |= Panel;
        else if (n == "CanvasPanelSlot") k |= CanvasSlot;
        else if (n == "PaperCharacter") k |= Paper;
        else if (n == "Image") k |= Image;
        else if (n == "CanvasPanel") k |= Canvas;
        if (n.starts_with("WB_") && n.find("HUD") != n.npos) k |= Hud;
        if (n.starts_with("WB_") && (n.find("Movie") != n.npos || n.find("Video") != n.npos)) k |= Movie;
        if (cfg.hudClasses.count(n)) k |= HudRoot;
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
    void *cam = nullptr, *uw = nullptr, *lib = nullptr, *slot = nullptr, *panel = nullptr, *tree = nullptr, *image = nullptr, *statics = nullptr, *canvas = nullptr;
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
        else if (n == "Image") image = it->object;
        else if (n == "CanvasPanel") canvas = it->object;
        else if (n == "GameplayStatics") statics = it->object;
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
    fn.setScale = Need(uw, "SetRenderScale", 16);
    fn.setTranslation = Need(uw, "SetRenderTranslation", 16);
    fn.geometry = FindFunction(uw, "GetCachedGeometry");
    NeedProperty(uw, "RenderTransform"); NeedProperty(uw, "RenderTransformPivot");
    int g = fn.geometry ? At<uint16_t>(fn.geometry, off::FuncParmsSize) : 0;
    if (g < 0x30 || g > 0x60) { Log("WARNING: GetCachedGeometry has %d bytes. Backgrounds stay 16:9.", g); fn.geometry = nullptr; }
    if (image && statics && canvas) {
        auto want = [](void* cls, const char* n, int parms) {
            void* f = FindFunction(cls, n);
            return f && (At<uint16_t>(f, off::FuncParmsSize) == parms) ? f : nullptr;
        };
        fn.spawnCDO = At<void*>(statics, off::ClassCDO);
        fn.spawn = want(statics, "SpawnObject", 24); fn.addToCanvas = want(canvas, "AddChildToCanvas", 16);
        fn.setColor = want(image, "SetColorAndOpacity", 16);
        fn.setTransform = want(image, "SetRenderTransform", 56); fn.setOpacity = want(image, "SetRenderOpacity", 4);
        fn.setVisibility = want(image, "SetVisibility", 1);
        fn.slotAnchors = want(slot, "SetAnchors", 32); fn.slotZ = want(slot, "SetZOrder", 4);
        bool props = FindProperty(image, "RenderOpacity").offset >= 0 && FindProperty(image, "Visibility").offset >= 0 && FindProperty(image, "ColorAndOpacity").offset >= 0;
        if (props && fn.spawnCDO && fn.spawn && fn.addToCanvas && fn.setColor && fn.setTransform && fn.setOpacity && fn.setVisibility && fn.slotAnchors && fn.slotZ) fn.imageClass = image;
    }
    if (!fn.imageClass) Log("WARNING: black video sides are not available.");
    auto c = FindProperty(cam, "bConstrainAspectRatio");
    if (G.constrainMask && (uint32_t(c.offset + c.byteOffset) != G.constrainField || c.mask != 1)) G.constrainMask = nullptr;
    Log("Camera cuts: %s", G.constrainMask ? "immediate" : "by scan");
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
        uint16_t k = KindOf(cls);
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
    uint16_t k = KindOf(ClassOf(w));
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

// ---- backgrounds and videos -------------------------------------------------
// A picture that covers the whole 16:9 area is zoomed, with its proportions kept, until it covers the screen.

// First members of FGeometry.
struct alignas(16) Geometry { float w, h, scale, x, y; uint8_t rest[0x60]; };
inline Geometry GeometryOf(void* w) { Geometry g{}; Call(w, fn.geometry, &g); return g; }

inline void SetScale(void* w, double x, double y) {
    Vec2& now = Ptr<Vec2>(w, "RenderTransform")[1];  // Translation, Scale, ...
    Vec2 pivot = *Ptr<Vec2>(w, "RenderTransformPivot");
    auto same = [](double a, double b) { return std::fabs(a - b) < 0.001; };
    if (!same(pivot.x, 0.5) || !same(pivot.y, 0.5) || (same(now.x, x) && same(now.y, y))) return;
    auto it = S.scaled.find(w);
    bool ours = it != S.scaled.end() && same(now.x, it->second.first) && same(now.y, it->second.second);
    if (!ours && !(same(now.x, 1) && same(now.y, 1))) return;  // the game is animating it
    Vec2 v{x, y};
    Call(w, fn.setScale, &v);
    S.scaled[w] = {x, y};
}

inline std::string Lower(std::string s) { for (char& c : s) c = char(tolower(c)); return s; }

struct Walk { Geometry screen; std::string cls; bool hud, first = true, video = false; void *canvas = nullptr, *tree = nullptr; float opacity = 1; void* owner = nullptr; bool darkBackdrop = true; };

inline void* BrushResource(void* w) {
    auto brush = FindProperty(ClassOf(w), "Brush");
    void* type = brush.raw ? At<void*>(brush.raw, off::StructType) : nullptr;
    auto r = type ? FindProperty(type, "ResourceObject") : Property{};
    return r.offset >= 0 ? At<void*>(w, brush.offset + r.offset) : nullptr;
}
// Color of a picture without a texture: the brush tint times the widget color.
inline void SolidColor(void* w, float out[4]) {
    auto brush = FindProperty(ClassOf(w), "Brush");
    void* type = brush.raw ? At<void*>(brush.raw, off::StructType) : nullptr;
    auto tint = type ? FindProperty(type, "TintColor") : Property{};
    auto* color = Ptr<float>(w, "ColorAndOpacity");
    for (int i = 0; i < 4; ++i) out[i] = (color ? color[i] : 1) * (tint.offset >= 0 ? (&At<float>(w, brush.offset + tint.offset))[i] : 1);
}

// Black panels to the left and right of a 16:9 video, so that the 3D scene never shows there.
// The video itself stays whole and keeps its size.
inline void BlackSides(void* video, const Walk& ctx) {
    if (!fn.imageClass || S.slateW <= S.boxW + 1 || !ctx.canvas || !ctx.tree) return;
    Geometry c = GeometryOf(ctx.canvas);
    const float sw = ctx.screen.w * ctx.screen.scale, cw = c.w * c.scale;
    if (std::fabs(cw - sw) > sw * 0.02f || std::fabs(c.x - ctx.screen.x) > sw * 0.02f) return;  // the canvas must be the 16:9 area
    Sides& m = S.sides[video];
    if (m.owner != ctx.owner || !m.side[0].obj || !Alive(m.side[0]) || !Alive(m.side[1])) {
        m = {};
        for (int i = 0; i < 2; ++i) {
            struct { void *cls, *outer, *ret; } sp{fn.imageClass, ctx.tree, nullptr};
            Call(fn.spawnCDO, fn.spawn, &sp);
            if (!sp.ret) { fn.imageClass = nullptr; S.sides.erase(video); Log("WARNING: could not create the video sides."); return; }
            struct { double t[2], s[2], shear[2]; float angle; float pad; } tr{{i ? c.w : -c.w, 0}, {1, 1}, {0, 0}, 0, 0};
            Call(sp.ret, fn.setTransform, &tr);
            struct { void *content, *slot; } add{sp.ret, nullptr};
            Call(ctx.canvas, fn.addToCanvas, &add);
            if (add.slot) {
                Anchors fill{{0, 0}, {1, 1}}; Margin none{0, 0, 0, 0};
                Call(add.slot, fn.slotAnchors, &fill);
                Call(add.slot, fn.setOffsets, &none);
                // Behind everything, unless the game's own backdrop is not dark.
                int32_t z = ctx.darkBackdrop ? -1000 : 1000;
                Call(add.slot, fn.slotZ, &z);
            }
            m.side[i] = {At<int32_t>(sp.ret, 0x0C), sp.ret, ClassOf(sp.ret), true, 0, 0};
            m.opacity[i] = -1;
        }
        m.owner = ctx.owner;
        Log("Video sides added: %s / %s", ctx.cls.c_str(), ObjName(video).c_str());
    }
    m.seen = S.frame;
    auto* color = Ptr<float>(video, "ColorAndOpacity");
    float dark[4] = {0, 0, 0, color[3]};
    for (int i = 0; i < 2; ++i) {
        void* o = m.side[i].obj;
        if (memcmp(Ptr<float>(o, "ColorAndOpacity"), dark, sizeof dark)) Call(o, fn.setColor, dark);
        if (m.opacity[i] != ctx.opacity) { float v = m.opacity[i] = ctx.opacity; Call(o, fn.setOpacity, &v); }
        uint8_t show = 3;  // HitTestInvisible
        if (*Ptr<uint8_t>(o, "Visibility") != show) Call(o, fn.setVisibility, &show);
    }
}
inline void HideUnusedSides(void* owner) {
    for (auto it = S.sides.begin(); it != S.sides.end();) {
        Sides& m = it->second;
        if (!Alive(m.side[0]) || !Alive(m.side[1])) { it = S.sides.erase(it); continue; }
        if (m.owner == owner && m.seen != S.frame)
            for (auto& s : m.side) {
                uint8_t hide = 1;  // Collapsed
                if (*Ptr<uint8_t>(s.obj, "Visibility") != hide) Call(s.obj, fn.setVisibility, &hide);
            }
        ++it;
    }
}
inline bool IsSide(void* w) {
    for (auto& e : S.sides) if (e.second.side[0].obj == w || e.second.side[1].obj == w) return true;
    return false;
}

inline void FixImage(void* w, Walk& ctx, bool movie) {
    Geometry g = GeometryOf(w);
    const float sw = ctx.screen.w * ctx.screen.scale, sh = ctx.screen.h * ctx.screen.scale;
    const float iw = g.w * g.scale, ih = g.h * g.scale;
    if (iw < 1 || ih < 1) return;  // not drawn yet
    bool first = ctx.first && !ctx.hud;
    ctx.first = false;
    if (iw < sw * 0.98f || std::fabs((g.x + iw / 2) - (ctx.screen.x + sw / 2)) > sw * 0.02f) return;

    void* res = BrushResource(w);
    std::string name = ObjName(w), resName = res ? ObjName(res) : "", key = Lower(name + " " + resName);
    bool named = false;
    for (auto& t : cfg.backgroundNames) named |= key.find(Lower(t)) != key.npos;
    const bool whole = ih >= sh * 0.98f;
    bool media = res && ObjName(ClassOf(res)) == "MediaTexture";
    if (res) for (auto& t : cfg.videoNames) media |= Lower(resName).find(Lower(t)) != std::string::npos;
    const bool video = whole && res && (media || (movie && !named));
    const bool band = ctx.owner && !whole && (ih <= sh * 0.16f || (ih <= sh * 0.25f && (named || !res)));

    float solid[4] = {};
    if (whole && !res) {
        SolidColor(w, solid);
        if (solid[3] > 0.01f) ctx.darkBackdrop = std::max({solid[0], solid[1], solid[2]}) < 0.02f;
    }
    double zoom = std::max(1.0, double(S.slateW / S.boxW * sw / iw)), x = 1, y = 1;
    if (video) x = y = std::min(zoom, double(cfg.videoZoom));
    else if (whole && (first || named || !res)) x = y = zoom;
    else if (band) { x = zoom; if (res) y = zoom; }  // a plain color can be widened, a picture keeps its proportions
    if (cfg.logWidgets && S.logged.size() < 2000 && S.logged.insert(ctx.cls + "/" + name + "/" + resName).second)
        Log("  %s: %s [%s] %.0fx%.0f of %.0fx%.0f%s -> %.3f x %.3f, color %.2f %.2f %.2f %.2f", ctx.cls.c_str(), name.c_str(), resName.c_str(), iw, ih, sw, sh,
            video ? " video" : first ? " first" : "", x, y, solid[0], solid[1], solid[2], solid[3]);
    if (x > 1 || S.scaled.count(w)) SetScale(w, x, y);
    if (video) { ctx.video = true; if (x < zoom - 0.01) BlackSides(w, ctx); }
}

inline void WalkImages(void* w, Walk& ctx, bool movie, int depth = 0) {
    if (!w || depth > 64) return;
    uint16_t k = KindOf(ClassOf(w));
    if (k & (Ignored | FullWidth)) return;
    if (auto* v = Ptr<uint8_t>(w, "Visibility"); v && (*v == 1 || *v == 2)) return;  // collapsed or hidden
    if ((k & Image) && IsSide(w)) return;
    struct Restore { Walk& c; void *canvas, *tree; float opacity; ~Restore() { c.canvas = canvas; c.tree = tree; c.opacity = opacity; } } restore{ctx, ctx.canvas, ctx.tree, ctx.opacity};
    if (k & Canvas) { ctx.canvas = w; ctx.opacity = 1; }
    else if (auto* o = Ptr<float>(w, "RenderOpacity")) ctx.opacity *= *o;
    if (k & Image) return FixImage(w, ctx, movie);
    if (k & Panel) {
        if (auto* a = Ptr<Array>(w, "Slots"))
            for (int i = 0; i < a->num; ++i)
                if (a->data[i]) WalkImages(GetObj(a->data[i], "Content"), ctx, movie, depth + 1);
    } else if (k & Widget) {
        if (void* tree = ctx.tree = GetObj(w, "WidgetTree")) WalkImages(GetObj(tree, "RootWidget"), ctx, movie || (k & Movie), depth + 1);
    }
}

inline void FixBackgrounds(Tracked& t, uint16_t k) {
    if (!cfg.backgrounds || !fn.geometry || (k & FullWidth)) return;
    Walk ctx{GeometryOf(t.obj), ObjName(t.cls), bool(k & Hud)};
    float aspect = ctx.screen.h > 0 ? ctx.screen.w / ctx.screen.h : 0;
    if (cfg.logWidgets && t.age == 10 && S.logged.insert(ctx.cls + "/geometry").second)
        Log("  %s: %.0fx%.0f, scale %.3f, at %.0f,%.0f", ctx.cls.c_str(), ctx.screen.w, ctx.screen.h, ctx.screen.scale, ctx.screen.x, ctx.screen.y);
    if (std::fabs(aspect - TARGET) > 0.02f) return;  // the 16:9 size is not in effect yet
    ctx.owner = t.obj;
    WalkImages(t.obj, ctx, false);
    if (t.video || ctx.video) HideUnusedSides(t.obj);
    t.video = ctx.video;
}

// ---- HUD -------------------------------------------------------------------
// Moves each HUD part from the edge of the 16:9 area to the real edge of the screen. Sizes do not change.

inline bool KeepsPlace(void* w) {
    std::string key = Lower(ObjName(w) + " " + ObjName(ClassOf(w)));
    for (auto& t : cfg.hudKeep) if (key.find(Lower(t)) != key.npos) return true;
    return false;
}

inline void ShiftPart(void* w, HudPart& p, float shift) {
    void* slot = GetObj(w, "Slot");
    if (slot && (KindOf(ClassOf(slot)) & CanvasSlot)) {
        auto* layout = Ptr<Margin>(slot, "LayoutData");                 // FAnchorData: Offsets, Anchors, Alignment
        auto* anchor = &At<double>(layout, 16);
        const bool stretched = std::fabs(anchor[2] - anchor[0]) > 0.001;  // then "right" is a margin, not a width
        const float right = stretched ? layout->r : 0;
        float dl = layout->l - (p.base[0] + p.applied), dr = right - (p.base[1] - (stretched ? p.applied : 0));
        if (std::fabs(dl) > 0.01f || std::fabs(dr) > 0.01f) {           // the game moved it
            p.moves = S.frame - p.lastMove < 10 ? p.moves + 1 : 1;
            p.lastMove = S.frame;
            // An absolute position overwrites the shift, a small step keeps it.
            const bool kept = p.applied != 0 && std::fabs(dl) < std::fabs(p.applied) * 0.5f;
            p.base[0] = layout->l - (kept ? p.applied : 0);
            p.base[1] = right + (kept && stretched ? p.applied : 0);
            if (!kept) p.applied = 0;
            if (p.moves >= 6 && !p.dynamic) { p.dynamic = true; Log("HUD: %s follows something, left in place", ObjName(w).c_str()); }
        }
        if (p.dynamic) shift = 0;
        if (std::fabs(shift - p.applied) < 0.01f) return;
        Margin m = *layout;
        m.l = p.base[0] + shift;
        if (stretched) m.r = p.base[1] - shift;
        Call(slot, fn.setOffsets, &m);
        p.applied = shift;
    } else {
        Vec2 now = *Ptr<Vec2>(w, "RenderTransform");
        if (std::fabs(now.x - p.applied) > 0.01 && std::fabs(now.x) > 0.01) return;  // the game is animating it
        if (std::fabs(now.x - shift) < 0.01) { p.applied = shift; return; }
        Vec2 v{shift, now.y};
        Call(w, fn.setTranslation, &v);
        p.applied = shift;
    }
}

inline void WalkHud(void* w, const Geometry& screen, float side, int depth = 0) {
    if (!w || depth > 12) return;
    uint16_t k = KindOf(ClassOf(w));
    if (auto* v = Ptr<uint8_t>(w, "Visibility"); v && *v == 1) return;
    if (IsSide(w)) return;
    const float sw = screen.w * screen.scale;
    HudPart* part = nullptr;
    if (depth > 0) {
        Geometry g = GeometryOf(w);
        const float iw = g.w * g.scale;
        if (iw < 1 || g.scale <= 0) return;  // not drawn yet
        if (iw < sw * 0.6f) {
            HudPart& p = S.hud[w];
            if (p.ref.obj != w || !Alive(p.ref)) { p = {}; p.ref = {At<int32_t>(w, 0x0C), w, ClassOf(w), true, 0, 0}; }
            part = &p;
            if (!p.known) {
                p.known = true;
                float center = (g.x + iw / 2 - screen.x) / sw;
                // A part that crosses the middle of the screen belongs to the center.
                bool crosses = g.x < screen.x + sw / 2 && g.x + iw > screen.x + sw / 2;
                p.side = KeepsPlace(w) || crosses ? 0 : center < 0.42f ? -1 : center > 0.58f ? 1 : 0;
                void* slot = GetObj(w, "Slot");
                double a[4] = {-1, -1, -1, -1};
                auto* layout = slot && (KindOf(ClassOf(slot)) & CanvasSlot) ? Ptr<Margin>(slot, "LayoutData") : nullptr;
                if (layout) {
                    memcpy(a, reinterpret_cast<uint8_t*>(layout) + 16, sizeof a);
                    p.base[0] = layout->l; p.base[1] = std::fabs(a[2] - a[0]) > 0.001 ? layout->r : 0;
                }
                if (cfg.logWidgets && S.logged.size() < 4000)
                    Log("HUD part %s (%s) x %.3f..%.3f y %.3f..%.3f anchors %.2f,%.2f..%.2f,%.2f -> %s", ObjName(w).c_str(), ObjName(ClassOf(w)).c_str(),
                        (g.x - screen.x) / sw, (g.x + iw - screen.x) / sw, (g.y - screen.y) / (screen.h * screen.scale), (g.y + g.h * g.scale - screen.y) / (screen.h * screen.scale),
                        a[0], a[1], a[2], a[3], p.side < 0 ? "left edge" : p.side > 0 ? "right edge" : "stays");
            }
            ShiftPart(w, *part, p.side * side / g.scale);
            return;
        }
        if (KeepsPlace(w)) return;
    }
    if (k & Panel) {
        if (auto* a = Ptr<Array>(w, "Slots"))
            for (int i = 0; i < a->num; ++i)
                if (a->data[i]) WalkHud(GetObj(a->data[i], "Content"), screen, side, depth + 1);
    } else if (k & Widget) {
        if (void* tree = GetObj(w, "WidgetTree")) WalkHud(GetObj(tree, "RootWidget"), screen, side, depth + 1);
    }
}

inline void FixHud(Tracked& t) {
    if (!fn.geometry) return;
    Geometry screen = GeometryOf(t.obj);
    if (cfg.logWidgets && screen.h > 0 && S.logged.insert(ObjName(t.cls) + "/hud").second)
        Log("HUD %s: %.0fx%.0f, scale %.3f, at %.0f,%.0f", ObjName(t.cls).c_str(), screen.w, screen.h, screen.scale, screen.x, screen.y);
    if (screen.h <= 0 || std::fabs(screen.w / screen.h - TARGET) > 0.02f) return;
    // The free space beside the 16:9 area, in pixels.
    float side = S.is2D ? 0 : (S.slateW / S.boxW - 1) * 0.5f * screen.w * screen.scale * cfg.hudShift;
    WalkHud(t.obj, screen, side);
}

inline void FixWidget(Tracked& t) {
    uint16_t k = KindOf(t.cls);
    if (k & Ignored) return;
    if (k & HudRoot) FixHud(t);
    if (GetObj(t.obj, "Slot")) { t.shown = false; return; }  // child of another widget
    uint8_t shown = 0;
    Call(t.obj, fn.inViewport, &shown);
    if (!shown) { t.shown = false; return; }
    bool refresh = !t.shown || t.w != S.slateW || t.h != S.slateH || (S.frame + t.index) % 30 == 0;
    if (refresh || (S.frame + t.index) % 8 == 0)
        if (void* tree = GetObj(t.obj, "WidgetTree")) Widen(GetObj(tree, "RootWidget"), (S.slateW - S.boxW) * 0.5f);
    t.age = t.shown ? t.age + 1 : 0;
    if (t.age < 20 || t.video || (S.frame + t.index) % 8 == 0) FixBackgrounds(t, k);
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
    if (cfg.cameras && G.constrainMask) {
        uint8_t want = (now2D || !wide) ? 1 : 0;
        DWORD old;
        if (*G.constrainMask != want && VirtualProtect(G.constrainMask, 1, PAGE_EXECUTE_READWRITE, &old)) {
            *G.constrainMask = want;
            VirtualProtect(G.constrainMask, 1, old, &old);
            FlushInstructionCache(GetCurrentProcess(), G.constrainMask, 1);
        }
    }

    Discover();
    if (S.frame % 600 == 0) std::erase_if(S.hud, [](auto& e) { return !Alive(e.second.ref); });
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
