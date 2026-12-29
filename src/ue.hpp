// Minimal Unreal Engine 5.6 reflection layer. No generated SDK, no fixed addresses.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace ue {

template <class T> inline T& At(const void* base, size_t off) {
    return *reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(base) + off);
}

// ---- engine layout (UE 5.6, shipping) -------------------------------------
namespace off {
constexpr size_t ObjFlags = 0x08, ObjClass = 0x10, ObjName = 0x18;
constexpr size_t FieldNext = 0x28;                                  // UField
constexpr size_t Super = 0x40, Children = 0x48, ChildProps = 0x50;  // UStruct
constexpr size_t ClassCDO = 0x110;                                  // UClass
constexpr size_t FuncParmsSize = 0xB6, FuncFlags = 0xB0;            // UFunction
constexpr size_t PropNext = 0x18, PropName = 0x20, PropOffset = 0x44; // FField / FProperty
constexpr size_t BoolByteOffset = 0x71, BoolMask = 0x73;            // FBoolProperty
constexpr size_t StructType = 0x70;                                 // FStructProperty
}
constexpr uint32_t RF_CDO_OR_ARCHETYPE = 0x10 | 0x20;
// Garbage | PendingConstruction | AsyncLoading | Unreachable
constexpr uint32_t ITEM_SKIP = (1u << 21) | (1u << 26) | (1u << 27) | (1u << 28);

struct ObjectItem { void* object; uint32_t flags; int32_t cluster; int32_t serial; int32_t refs; };
static_assert(sizeof(ObjectItem) == 24);
struct ObjectArray { ObjectItem** chunks; void* prealloc; int32_t maxElements, numElements, maxChunks, numChunks; };
struct FName { uint32_t index, number; };
struct Array { void** data; int32_t num, max; };

using ProcessEventFn = void (*)(void* obj, void* func, void* params);

struct Globals {
    ObjectArray* objects = nullptr;
    uint8_t* namePool = nullptr;     // FNamePool*, blocks at +0x10
    int processEventIndex = -1;
    std::vector<void**> tickSlots;   // vtable slots that hold UGameEngine::Tick
    void* tick = nullptr;
    uint8_t* constrainMask = nullptr; // immediate byte in UCameraComponent::GetCameraView, optional
    uint32_t constrainField = 0;      // camera field that the instruction reads
};
inline Globals G;

inline std::string NameOf(uint32_t id) {
    auto* block = At<uint8_t*>(G.namePool, 0x10 + size_t(id >> 16) * 8);
    if (!block) return {};
    auto* e = block + size_t(id & 0xFFFF) * 2;
    uint16_t hdr = At<uint16_t>(e, 0);
    size_t len = hdr >> 6;
    if (hdr & 1) {  // wide
        std::string s;
        for (size_t i = 0; i < len; ++i) s += char(At<uint16_t>(e, 2 + i * 2));
        return s;
    }
    return std::string(reinterpret_cast<char*>(e + 2), len);
}
inline void* ClassOf(const void* o) { return At<void*>(o, off::ObjClass); }
inline uint32_t NameId(const void* o) { return At<FName>(o, off::ObjName).index; }
inline std::string ObjName(const void* o) { return NameOf(NameId(o)); }

inline ObjectItem* Item(int32_t i) {
    auto* a = G.objects;
    if (i < 0 || i >= a->numElements || !a->chunks) return nullptr;
    auto* c = a->chunks[i >> 16];
    return c ? &c[i & 0xFFFF] : nullptr;
}

struct Property { int32_t offset = -1; uint8_t byteOffset = 0, mask = 0xFF; void* raw = nullptr; };

inline Property FindProperty(void* cls, const char* name) {
    // Keyed by class pointer plus its name, because a freed Blueprint class can have its address reused.
    // The name is keyed by address: callers pass string literals.
    struct Key { void* cls; const char* name; uint32_t id; bool operator==(const Key&) const = default; };
    struct Hash { size_t operator()(const Key& k) const { return (size_t(k.cls) >> 4) * 31 ^ size_t(k.name) * 0x9E3779B97F4A7C15ull ^ k.id; } };
    static std::unordered_map<Key, Property, Hash> cache;
    Key key{cls, name, NameId(cls)};
    if (auto it = cache.find(key); it != cache.end()) return it->second;
    Property r;
    for (void* s = cls; s && r.offset < 0; s = At<void*>(s, off::Super))
        for (void* p = At<void*>(s, off::ChildProps); p; p = At<void*>(p, off::PropNext))
            if (NameOf(At<FName>(p, off::PropName).index) == name) {
                r = {At<int32_t>(p, off::PropOffset), At<uint8_t>(p, off::BoolByteOffset), At<uint8_t>(p, off::BoolMask), p};
                break;
            }
    return cache[key] = r;
}
template <class T> inline T* Ptr(void* obj, const char* name) {
    if (!obj) return nullptr;
    auto p = FindProperty(ClassOf(obj), name);
    return p.offset < 0 ? nullptr : &At<T>(obj, p.offset);
}
inline void* GetObj(void* obj, const char* name) {
    auto* p = Ptr<void*>(obj, name);
    return p ? *p : nullptr;
}

inline void* FindFunction(void* cls, const char* name) {
    for (void* s = cls; s; s = At<void*>(s, off::Super))
        for (void* f = At<void*>(s, off::Children); f; f = At<void*>(f, off::FieldNext))
            if (ObjName(f) == name) return f;
    return nullptr;
}
inline void Call(void* obj, void* func, void* params) {
    (*reinterpret_cast<ProcessEventFn**>(obj))[G.processEventIndex](obj, func, params);
}

}  // namespace ue
