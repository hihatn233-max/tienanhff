#include "ff_game.h"

#include <atomic>
#include <mutex>
#include <thread>
#include <unistd.h>
#include <cmath>
#include <ctime>

#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

namespace ff {

Api api{};
static void* gUnityHandle = nullptr;

static void* sym(const char* n) {
    void* p = dlsym(RTLD_DEFAULT, n);
    if (p) return p;
#ifdef __APPLE__
    if (!gUnityHandle) {
        uint32_t cnt = _dyld_image_count();
        for (uint32_t i = 0; i < cnt; i++) {
            const char* nm = _dyld_get_image_name(i);
            if (nm && strstr(nm, "UnityFramework")) {
                gUnityHandle = dlopen(nm, RTLD_NOW | RTLD_NOLOAD);
                if (gUnityHandle) break;
            }
        }
    }
#endif
    if (gUnityHandle) return dlsym(gUnityHandle, n);
    return nullptr;
}

#define BIND(field, name) api.field = (decltype(api.field))sym(name)

bool bind_api() {
    BIND(domain_get, "il2cpp_domain_get");
    BIND(domain_get_assemblies, "il2cpp_domain_get_assemblies");
    BIND(assembly_get_image, "il2cpp_assembly_get_image");
    BIND(image_get_name, "il2cpp_image_get_name");
    BIND(image_get_class_count, "il2cpp_image_get_class_count");
    BIND(image_get_class, "il2cpp_image_get_class");
    BIND(class_from_name, "il2cpp_class_from_name");
    BIND(class_get_name, "il2cpp_class_get_name");
    BIND(class_get_namespace, "il2cpp_class_get_namespace");
    BIND(class_get_parent, "il2cpp_class_get_parent");
    BIND(class_get_methods, "il2cpp_class_get_methods");
    BIND(class_get_method_from_name, "il2cpp_class_get_method_from_name");
    BIND(method_get_name, "il2cpp_method_get_name");
    BIND(method_get_param_count, "il2cpp_method_get_param_count");
    BIND(method_get_param, "il2cpp_method_get_param");
    BIND(method_get_return_type, "il2cpp_method_get_return_type");
    BIND(type_get_name, "il2cpp_type_get_name");
    BIND(class_get_field_from_name, "il2cpp_class_get_field_from_name");
    BIND(class_get_fields, "il2cpp_class_get_fields");
    BIND(field_get_name, "il2cpp_field_get_name");
    BIND(field_get_type, "il2cpp_field_get_type");
    BIND(field_get_offset, "il2cpp_field_get_offset");
    BIND(field_get_value, "il2cpp_field_get_value");
    BIND(field_set_value, "il2cpp_field_set_value");
    BIND(field_static_get_value, "il2cpp_field_static_get_value");
    BIND(object_get_class, "il2cpp_object_get_class");
    BIND(object_new, "il2cpp_object_new");
    BIND(runtime_class_init, "il2cpp_runtime_class_init");
    BIND(string_new, "il2cpp_string_new");
    BIND(string_chars, "il2cpp_string_chars");
    BIND(string_length, "il2cpp_string_length");
    BIND(thread_attach, "il2cpp_thread_attach");
    BIND(gc_disable, "il2cpp_gc_disable");
    BIND(free, "il2cpp_free");
    if (!api.domain_get || !api.domain_get_assemblies || !api.class_from_name) return false;
    api.thread_attach(api.domain_get());
    if (api.gc_disable) api.gc_disable();
    return true;
}

static Settings gCfg;
Settings& settings() { return gCfg; }

static bool resolve_all();

static std::atomic<bool> gBooted{false};
static std::atomic<bool> gHasGame{false};

static Il2CppImage* gImg = nullptr;
static Il2CppClass *kPlayer = nullptr, *kFacade = nullptr, *kMatch = nullptr,
                   *kCamera = nullptr, *kTransform = nullptr, *kQuat = nullptr,
                   *kScreen = nullptr, *kAttackable = nullptr, *kEntity = nullptr;

static const MethodInfo *mLocalPlayer = nullptr, *mCurrentMatch = nullptr, *mPlayerList = nullptr,
                        *mDeadList = nullptr, *mTeamIndex = nullptr, *mPos = nullptr, *mTop = nullptr,
                        *mNick = nullptr, *mDead = nullptr, *mVisible = nullptr, *mTeammate = nullptr,
                        *mCurHP = nullptr;

static const MethodInfo *mCamMain = nullptr, *mGetTransform = nullptr, *mGetPosition = nullptr,
                        *mW2S = nullptr, *mLookRot1 = nullptr, *mLookRot2 = nullptr,
                        *mSlerp = nullptr, *mScreenW = nullptr, *mScreenH = nullptr;

static FieldInfo *fNick = nullptr, *fSpeed = nullptr, *fTeamMode = nullptr,
                 *fAimRot = nullptr, *fPlayerAttrs = nullptr;

static int gScreenW = 0, gScreenH = 0, gScreenWPrev = 0, gScreenHPrev = 0;

static Vector3 v3_sub(Vector3 a, Vector3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static float   v3_len(Vector3 a) { return sqrtf(a.x * a.x + a.y * a.y + a.z * a.z); }
static Vector3 v3_norm(Vector3 a) {
    float l = v3_len(a);
    if (l < 0.0001f) return {0, 0, 1};
    return {a.x / l, a.y / l, a.z / l};
}

static std::string read_string(Il2CppString* s) {
    std::string out;
    if (!s || !api.string_chars) return out;
    const char* p = api.string_chars(s);
    if (p) out = p;
    if (out.size() > 32) out.resize(32);
    return out;
}

static int safe_int(const MethodInfo* m, void* self, int fallback = -1) {
    return m ? call_i32_0(m, self) : fallback;
}

static const MethodInfo* find_player_list_method(Il2CppClass* matchCls) {
    const char* candidates[] = {"ILPNGCMEFFI", "JOEPKPDNGLN", "GetAllPlayers", "GetPlayerList"};
    for (const char* c : candidates) {
        const MethodInfo* m = find_method(matchCls, c, 0);
        if (m) return m;
    }
    for (const MethodInfo* m : methods_of(matchCls)) {
        if (api.method_get_param_count(m) != 0) continue;
        std::string rt = ret_type_name(m);
        if (rt.find("List`1") != std::string::npos && rt.find("Player") != std::string::npos)
            return m;
    }
    for (const MethodInfo* m : methods_of(matchCls)) {
        std::string rt = ret_type_name(m);
        if (rt.find("List`1") != std::string::npos) return m;
    }
    return nullptr;
}

bool boot() {
    if (gBooted) return gHasGame;
    if (!bind_api()) return false;
    gBooted = true;
    return resolve_all();
}

static bool resolve_all() {
    gImg = find_image("Assembly-CSharp");
    if (!gImg) return false;

    kPlayer     = find_class(gImg, "COW.GamePlay", "Player");
    kFacade     = find_class(gImg, "COW.GamePlay", "GameFacade");
    kMatch      = find_class(gImg, "COW.GamePlay", "Match");
    kAttackable = find_class(gImg, "COW.GamePlay", "AttackableEntity");
    kEntity     = find_class(gImg, "COW.GamePlay", "Entity");
    kCamera     = find_class(gImg, "UnityEngine", "Camera");
    kTransform  = find_class(gImg, "UnityEngine", "Transform");
    kQuat       = find_class(gImg, "UnityEngine", "Quaternion");
    kScreen     = find_class(gImg, "UnityEngine", "Screen");

    if (!kPlayer || !kFacade) return false;

    if (kFacade) {
        mLocalPlayer  = find_method(kFacade, "CurrentLocalPlayer", 0);
        mCurrentMatch = find_method(kFacade, "CurrentMatch", 0);
        mTeammate     = find_method(kFacade, "IsLocalTeammate", 1);
    }
    if (kPlayer) {
        mTeamIndex = find_method_h(kPlayer, "get_TeamIndex", 0);
        mPos       = find_method_h(kPlayer, "GetCameraTrackableEntityPosition", 0);
        mTop       = find_method_h(kPlayer, "GetCameraTrackableEntityTopPosition", 0);
        mNick      = find_method_h(kPlayer, "get_NickName", 0);
        mCurHP     = find_method_h(kPlayer, "get_CurHP", 0);
        fNick      = find_field_h(kPlayer, "OriginalNickName");
        fSpeed     = find_field_h(kPlayer, "Speed");
        fTeamMode  = find_field_h(kPlayer, "TeamModeID");
        fAimRot    = find_field_h(kPlayer, "m_CurrentAimRotation");
        fPlayerAttrs = find_field_h(kPlayer, "PlayerAttributes");
    }
    if (kAttackable) {
        mDead    = find_method_h(kAttackable, "get_IsDead", 0);
        mVisible = find_method_h(kAttackable, "IsVisible", 0);
    }
    if (kMatch) mPlayerList = find_player_list_method(kMatch);

    if (kCamera) {
        mCamMain      = find_method_h(kCamera, "get_main", 0);
        mGetTransform = find_method_h(kCamera, "get_transform", 0);
        mW2S          = find_method_h(kCamera, "WorldToScreenPoint", 1);
    }
    if (kTransform) mGetPosition = find_method_h(kTransform, "get_position", 0);
    if (kQuat) {
        mLookRot2 = find_method(kQuat, "LookRotation", 2);
        mLookRot1 = find_method(kQuat, "LookRotation", 1);
        mSlerp    = find_method(kQuat, "Slerp", 3);
    }
    if (kScreen) {
        mScreenW = find_method(kScreen, "get_width", 0);
        mScreenH = find_method(kScreen, "get_height", 0);
    }

    gHasGame = (mLocalPlayer != nullptr) && (mPlayerList != nullptr);
    return gHasGame;
}

bool resolved() { return gHasGame; }
int screen_w() { return gScreenW; }
int screen_h() { return gScreenH; }

static void ensure_screen() {
    if (mScreenW) gScreenW = call_static_i32_0(mScreenW);
    if (mScreenH) gScreenH = call_static_i32_0(mScreenH);
    if (gScreenW <= 0) gScreenW = gScreenWPrev > 0 ? gScreenWPrev : 1920;
    if (gScreenH <= 0) gScreenH = gScreenHPrev > 0 ? gScreenHPrev : 1080;
    gScreenWPrev = gScreenW;
    gScreenHPrev = gScreenH;
}

int snapshot(Entity* out, int maxEntities) {
    if (!gHasGame || !out) return 0;
    ensure_screen();

    Il2CppObject* local = mLocalPlayer ? call_static_obj0(mLocalPlayer) : nullptr;
    Il2CppObject* match = mCurrentMatch ? call_static_obj0(mCurrentMatch) : nullptr;
    if (!match || !mPlayerList) return 0;

    void* list = call_obj0(mPlayerList, match);
    if (!list) return 0;
    int n = list_size(list);
    void* items = list_items(list);
    if (!items || n <= 0 || n > 512) return 0;
    void* data = arr_data(items);

    Il2CppObject* cam = mCamMain ? call_static_obj0(mCamMain) : nullptr;

    int localTeam = safe_int(mTeamIndex, local, -1);
    gCfg.teamLocal = localTeam;

    int count = 0;
    for (int i = 0; i < n && count < maxEntities; i++) {
        Il2CppObject* p = *(Il2CppObject**)((char*)data + (size_t)i * sizeof(void*));
        if (!p) continue;

        Entity e{};
        Vector3 feet = mPos ? call_vec3_0(mPos, p) : Vector3{0, 0, 0};
        Vector3 head = mTop ? call_vec3_0(mTop, p) : Vector3{feet.x, feet.y + 1.6f, feet.z};
        e.feet[0] = feet.x; e.feet[1] = feet.y; e.feet[2] = feet.z;
        e.head[0] = head.x; e.head[1] = head.y; e.head[2] = head.z;
        e.team    = safe_int(mTeamIndex, p, -1);
        e.dead    = mDead ? call_bool_0(mDead, p) : false;
        e.visible = mVisible ? call_bool_0(mVisible, p) : true;
        int hp    = safe_int(mCurHP, p, -1);
        e.hp      = hp;

        std::string nm;
        if (mNick) {
            Il2CppString* s = (Il2CppString*)call_obj0(mNick, p);
            nm = read_string(s);
        } else if (fNick && api.field_get_value) {
            Il2CppString* s = nullptr;
            api.field_get_value(p, fNick, &s);
            nm = read_string(s);
        }
        snprintf(e.name, sizeof(e.name), "%s", nm.c_str());
        if (p == local) snprintf(e.name, sizeof(e.name), "[ME]%s", e.name);

        if (cam && mW2S) {
            Vector3 s = call_vec3_1(mW2S, cam, head);
            if (s.z > 0.05f) {
                e.onscreen = true;
                e.sx = s.x;
                e.sy = (float)gScreenH - s.y;
                Vector3 sf = call_vec3_1(mW2S, cam, feet);
                e.fsx = sf.x;
                e.fsy = (float)gScreenH - sf.y;
            }
        }

        out[count++] = e;
    }
    return count;
}

void aim_step(const Entity* list, int n) {
    if (!gCfg.aim || !n || !list || !mCamMain || !mW2S) return;
    Il2CppObject* cam = call_static_obj0(mCamMain);
    if (!cam) return;
    Il2CppObject* tr = mGetTransform ? call_obj0(mGetTransform, cam) : nullptr;
    Vector3 camPos = tr && mGetPosition ? call_vec3_0(mGetPosition, tr) : Vector3{0, 0, 0};

    float cx = gScreenW * 0.5f, cy = gScreenH * 0.5f;
    int best = -1;
    float bestD = gCfg.fovPx * gCfg.fovPx;
    for (int i = 0; i < n; i++) {
        const Entity& e = list[i];
        if (!e.onscreen || e.dead) continue;
        if (gCfg.skipTeam && e.team == gCfg.teamLocal) continue;
        if (gCfg.onlyVisible && !e.visible) continue;
        if (strncmp(e.name, "[ME]", 4) == 0) continue;
        float dx = e.sx - cx, dy = e.sy - cy;
        float d = dx * dx + dy * dy;
        if (d < bestD) { bestD = d; best = i; }
    }
    if (best < 0) return;

    Vector3 target = {list[best].head[0], list[best].head[1], list[best].head[2]};
    Vector3 dir = v3_norm(v3_sub(target, camPos));
    if (v3_len(v3_sub(target, camPos)) < 0.5f) return;

    Quaternion q{0, 0, 0, 1};
    if (mLookRot2)      q = call_static_quat_v3v3(mLookRot2, dir, Vector3{0, 1, 0});
    else if (mLookRot1) q = call_static_quat_v3(mLookRot1, dir);

    Il2CppObject* local = mLocalPlayer ? call_static_obj0(mLocalPlayer) : nullptr;
    if (!local) return;

    if (fAimRot && mSlerp && gCfg.smooth < 0.999f) {
        Quaternion cur{0, 0, 0, 1};
        api.field_get_value(local, fAimRot, &cur);
        q = call_static_quat_slerp(mSlerp, cur, q, gCfg.smooth);
    }

    const MethodInfo* setAim = find_method_h(kPlayer, "SetAimRotation", 1);
    if (setAim) {
        std::string pt = type_name(api.method_get_param(setAim, 0));
        if (pt.find("Quaternion") != std::string::npos) call_void_quat(setAim, local, q);
        else call_void_vec3(setAim, local, dir);
        return;
    }
    if (fAimRot) api.field_set_value(local, fAimRot, &q);
}

static std::mutex gMtx;
static Entity gSnap[128];
static int gSnapCount = 0;
static std::atomic<bool> gRun{false};

static void worker_loop() {
    while (gRun) {
        if (!gHasGame) {
            if (!boot()) { usleep(200 * 1000); continue; }
        }
        Entity tmp[128];
        int n = snapshot(tmp, 128);
        aim_step(tmp, n);
        {
            std::lock_guard<std::mutex> lk(gMtx);
            memcpy(gSnap, tmp, sizeof(Entity) * (size_t)n);
            gSnapCount = n;
        }
        usleep(6 * 1000);
    }
}

void worker_start() {
    if (gRun) return;
    gRun = true;
    std::thread(worker_loop).detach();
}

void worker_stop() { gRun = false; }

bool dump_namespace(const char* ns, const char* path) {
    if (!gImg) gImg = find_image("Assembly-CSharp");
    if (!gImg) return false;
    FILE* f = fopen(path, "w");
    if (!f) return false;
    size_t count = api.image_get_class_count(gImg);
    fprintf(f, "# FF iOS dump - namespace filter: %s\n", ns ? ns : "(all)");
    for (size_t i = 0; i < count; i++) {
        Il2CppClass* c = api.image_get_class(gImg, i);
        if (!c) continue;
        const char* cns = api.class_get_namespace(c);
        const char* cn  = api.class_get_name(c);
        if (!cn) continue;
        if (ns && *ns && (!cns || strcmp(cns, ns) != 0)) continue;
        Il2CppClass* par = api.class_get_parent ? api.class_get_parent(c) : nullptr;
        fprintf(f, "\nclass %s.%s : %s\n", cns ? cns : "", cn,
                par && api.class_get_name(par) ? api.class_get_name(par) : "-");
        for (FieldInfo* fd : fields_of(c)) {
            const char* fn = api.field_get_name(fd);
            size_t off = api.field_get_offset(fd);
            std::string t = api.field_get_type ? type_name(api.field_get_type(fd)) : "";
            fprintf(f, "  field  %-36s +0x%zX  %s\n", fn ? fn : "?", off, t.c_str());
        }
        for (const MethodInfo* m : methods_of(c)) {
            const char* mn = api.method_get_name(m);
            std::string rt = ret_type_name(m);
            fprintf(f, "  method %-36s argc=%u  %s\n", mn ? mn : "?",
                    api.method_get_param_count(m), rt.c_str());
        }
    }
    fclose(f);
    return true;
}

}

extern "C" {
void ff_boot(void) { ff::boot(); }
void ff_worker_start(void) { ff::worker_start(); }
void ff_worker_stop(void) { ff::worker_stop(); }
void ff_set_flag(int id, int on) {
    ff::Settings& s = ff::settings();
    switch (id) {
        case 0: s.esp = on != 0; break;
        case 1: s.box = on != 0; break;
        case 2: s.name = on != 0; break;
        case 3: s.dist = on != 0; break;
        case 4: s.aim = on != 0; break;
        case 5: s.skipTeam = on != 0; break;
        case 6: s.onlyVisible = on != 0; break;
        default: break;
    }
}
void ff_set_fov(float px) { ff::settings().fovPx = px; }
void ff_set_smooth(float t) {
    if (t < 0.02f) t = 0.02f;
    if (t > 1.0f) t = 1.0f;
    ff::settings().smooth = t;
}
void ff_screen_size(int* w, int* h) {
    if (w) *w = ff::screen_w();
    if (h) *h = ff::screen_h();
}
int ff_copy_snapshot(ff::Entity* out, int maxN) {
    std::lock_guard<std::mutex> lk(ff::gMtx);
    int n = ff::gSnapCount;
    if (n > maxN) n = maxN;
    memcpy(out, ff::gSnap, sizeof(ff::Entity) * (size_t)n);
    return n;
}
void ff_dump(const char* ns, const char* path) { ff::dump_namespace(ns, path); }
}
