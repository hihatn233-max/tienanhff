// ff_il2cpp.h - bind il2cpp API bang dlsym (UnityFramework iOS export san 256 ham il2cpp_*)
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <dlfcn.h>

namespace ff {

struct Vector3 { float x, y, z; };
struct Quaternion { float x, y, z, w; };

struct Il2CppClass;
struct Il2CppObject;
struct MethodInfo { void* methodPointer; void* invoker_method; };
struct FieldInfo;
struct Il2CppImage;
struct Il2CppAssembly;
struct Il2CppDomain;
struct Il2CppString;
struct Il2CppType;

struct Api {
    Il2CppDomain*   (*domain_get)();
    const Il2CppAssembly** (*domain_get_assemblies)(Il2CppDomain*, size_t*);
    Il2CppImage*    (*assembly_get_image)(const Il2CppAssembly*);
    const char*     (*image_get_name)(const Il2CppImage*);
    size_t          (*image_get_class_count)(const Il2CppImage*);
    Il2CppClass*    (*image_get_class)(const Il2CppImage*, size_t);
    Il2CppClass*    (*class_from_name)(const Il2CppImage*, const char*, const char*);
    const char*     (*class_get_name)(Il2CppClass*);
    const char*     (*class_get_namespace)(Il2CppClass*);
    Il2CppClass*    (*class_get_parent)(Il2CppClass*);
    const MethodInfo* (*class_get_methods)(Il2CppClass*, void**);
    const MethodInfo* (*class_get_method_from_name)(Il2CppClass*, const char*, int);
    const char*     (*method_get_name)(const MethodInfo*);
    uint32_t        (*method_get_param_count)(const MethodInfo*);
    const Il2CppType* (*method_get_param)(const MethodInfo*, uint32_t);
    const Il2CppType* (*method_get_return_type)(const MethodInfo*);
    char*           (*type_get_name)(const Il2CppType*);
    FieldInfo*      (*class_get_field_from_name)(Il2CppClass*, const char*);
    const FieldInfo* (*class_get_fields)(Il2CppClass*, void**);
    const char*     (*field_get_name)(FieldInfo*);
    const Il2CppType* (*field_get_type)(FieldInfo*);
    size_t          (*field_get_offset)(FieldInfo*);
    void            (*field_get_value)(Il2CppObject*, FieldInfo*, void*);
    void            (*field_set_value)(Il2CppObject*, FieldInfo*, void*);
    void            (*field_static_get_value)(FieldInfo*, void*);
    Il2CppClass*    (*object_get_class)(Il2CppObject*);
    Il2CppObject*   (*object_new)(Il2CppClass*);
    void            (*runtime_class_init)(Il2CppClass*);
    Il2CppString*   (*string_new)(const char*);
    const char*     (*string_chars)(Il2CppString*);
    int32_t         (*string_length)(Il2CppString*);
    Il2CppObject*   (*thread_attach)(Il2CppDomain*);
    void            (*gc_disable)();
    void            (*free)(void*);
};

extern Api api;
bool bind_api();

inline Il2CppImage* find_image(const char* needle) {
    if (!api.domain_get || !api.domain_get_assemblies) return nullptr;
    size_t n = 0;
    const Il2CppAssembly** asms = api.domain_get_assemblies(api.domain_get(), &n);
    if (!asms) return nullptr;
    for (size_t i = 0; i < n; i++) {
        Il2CppImage* img = api.assembly_get_image(asms[i]);
        if (!img || !api.image_get_name) continue;
        const char* nm = api.image_get_name(img);
        if (nm && strstr(nm, needle)) return img;
    }
    return nullptr;
}

inline Il2CppClass* find_class_exact(Il2CppImage* img, const char* ns, const char* name) {
    if (!img || !api.class_from_name) return nullptr;
    return api.class_from_name(img, ns, name);
}

inline Il2CppClass* find_class(Il2CppImage* img, const char* ns, const char* name) {
    if (!img) return nullptr;
    Il2CppClass* k = find_class_exact(img, ns, name);
    if (k) return k;
    size_t count = api.image_get_class_count ? api.image_get_class_count(img) : 0;
    for (size_t i = 0; i < count; i++) {
        Il2CppClass* c = api.image_get_class(img, i);
        if (!c) continue;
        const char* cn = api.class_get_name(c);
        if (!cn || strcmp(cn, name) != 0) continue;
        if (!ns || !*ns) return c;
        const char* cns = api.class_get_namespace(c);
        if (cns && strcmp(cns, ns) == 0) return c;
    }
    return nullptr;
}

inline std::vector<const MethodInfo*> methods_of(Il2CppClass* k) {
    std::vector<const MethodInfo*> out;
    if (!k || !api.class_get_methods) return out;
    void* iter = nullptr;
    const MethodInfo* m = nullptr;
    while ((m = api.class_get_methods(k, &iter)) != nullptr) out.push_back(m);
    return out;
}

inline std::vector<FieldInfo*> fields_of(Il2CppClass* k) {
    std::vector<FieldInfo*> out;
    if (!k || !api.class_get_fields) return out;
    void* iter = nullptr;
    const FieldInfo* f = nullptr;
    while ((f = api.class_get_fields(k, &iter)) != nullptr)
        out.push_back(const_cast<FieldInfo*>(f));
    return out;
}

inline std::string type_name(const Il2CppType* t) {
    if (!t || !api.type_get_name) return std::string();
    char* n = api.type_get_name(t);
    return std::string(n ? n : "");
}

inline std::string ret_type_name(const MethodInfo* m) {
    return m ? type_name(api.method_get_return_type(m)) : std::string();
}

inline const MethodInfo* find_method(Il2CppClass* k, const char* name, int argc = -1) {
    if (!k || !api.class_get_methods) return nullptr;
    for (const MethodInfo* m : methods_of(k)) {
        const char* mn = api.method_get_name(m);
        if (!mn) continue;
        if (argc >= 0 && (int)api.method_get_param_count(m) != argc) continue;
        if (strcmp(mn, name) == 0) return m;
    }
    for (const MethodInfo* m : methods_of(k)) {
        const char* mn = api.method_get_name(m);
        if (!mn || !strstr(mn, name)) continue;
        if (argc >= 0 && (int)api.method_get_param_count(m) != argc) continue;
        return m;
    }
    return nullptr;
}

inline const MethodInfo* find_method_h(Il2CppClass* k, const char* name, int argc = -1) {
    for (Il2CppClass* c = k; c; c = (api.class_get_parent ? api.class_get_parent(c) : nullptr)) {
        const MethodInfo* m = find_method(c, name, argc);
        if (m) return m;
    }
    return nullptr;
}

inline FieldInfo* find_field_named(Il2CppClass* k, const char* name) {
    if (!k) return nullptr;
    if (api.class_get_field_from_name) {
        FieldInfo* f = api.class_get_field_from_name(k, name);
        if (f) return f;
    }
    for (FieldInfo* f : fields_of(k)) {
        const char* fn = api.field_get_name(f);
        if (fn && strcmp(fn, name) == 0) return f;
    }
    return nullptr;
}

inline FieldInfo* find_field_h(Il2CppClass* k, const char* name) {
    for (Il2CppClass* c = k; c; c = (api.class_get_parent ? api.class_get_parent(c) : nullptr)) {
        FieldInfo* f = find_field_named(c, name);
        if (f) return f;
    }
    return nullptr;
}

inline Il2CppObject* call_obj0(const MethodInfo* m, void* self) {
    return ((Il2CppObject* (*)(void*, const MethodInfo*))m->methodPointer)(self, m);
}
inline int32_t call_i32_0(const MethodInfo* m, void* self) {
    return ((int32_t (*)(void*, const MethodInfo*))m->methodPointer)(self, m);
}
inline bool call_bool_0(const MethodInfo* m, void* self) {
    return ((bool (*)(void*, const MethodInfo*))m->methodPointer)(self, m);
}
inline float call_f32_0(const MethodInfo* m, void* self) {
    return ((float (*)(void*, const MethodInfo*))m->methodPointer)(self, m);
}
inline Vector3 call_vec3_0(const MethodInfo* m, void* self) {
    return ((Vector3 (*)(void*, const MethodInfo*))m->methodPointer)(self, m);
}
inline Vector3 call_vec3_1(const MethodInfo* m, void* self, Vector3 a0) {
    return ((Vector3 (*)(void*, Vector3, const MethodInfo*))m->methodPointer)(self, a0, m);
}
inline bool call_bool_1(const MethodInfo* m, void* self, void* a0) {
    return ((bool (*)(void*, void*, const MethodInfo*))m->methodPointer)(self, a0, m);
}
inline void call_void_vec3(const MethodInfo* m, void* self, Vector3 a0) {
    ((void (*)(void*, Vector3, const MethodInfo*))m->methodPointer)(self, a0, m);
}
inline void call_void_quat(const MethodInfo* m, void* self, Quaternion q) {
    ((void (*)(void*, Quaternion, const MethodInfo*))m->methodPointer)(self, q, m);
}
inline Il2CppObject* call_static_obj0(const MethodInfo* m) {
    return ((Il2CppObject* (*)(const MethodInfo*))m->methodPointer)(m);
}
inline int32_t call_static_i32_0(const MethodInfo* m) {
    return ((int32_t (*)(const MethodInfo*))m->methodPointer)(m);
}
inline Quaternion call_static_quat_v3(const MethodInfo* m, Vector3 fwd) {
    return ((Quaternion (*)(Vector3, const MethodInfo*))m->methodPointer)(fwd, m);
}
inline Quaternion call_static_quat_v3v3(const MethodInfo* m, Vector3 fwd, Vector3 up) {
    return ((Quaternion (*)(Vector3, Vector3, const MethodInfo*))m->methodPointer)(fwd, up, m);
}
inline Quaternion call_static_quat_slerp(const MethodInfo* m, Quaternion a, Quaternion b, float t) {
    return ((Quaternion (*)(Quaternion, Quaternion, float, const MethodInfo*))m->methodPointer)(a, b, t, m);
}

inline void* list_items(void* list) { return *(void**)((char*)list + 0x10); }
inline int   list_size(void* list)  { return *(int*)((char*)list + 0x18); }
inline void* arr_data(void* arr)    { return (void*)((char*)arr + 0x20); }

}
