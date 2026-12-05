#pragma once
#include "ff_il2cpp.h"

namespace ff {

struct Entity {
    float head[3];
    float feet[3];
    float sx, sy;
    float fsx, fsy;
    float dist;
    int   team;
    int   hp;
    bool  dead, visible, onscreen;
    char  name[40];
};

struct Settings {
    bool  esp         = true;
    bool  box         = true;
    bool  name        = true;
    bool  dist        = true;
    bool  aim         = false;
    bool  skipTeam    = true;
    bool  onlyVisible = false;
    float fovPx       = 260.f;
    float smooth      = 0.28f;
    int   teamLocal   = -1;
};

Settings& settings();
bool boot();
bool resolved();
int screen_w();
int screen_h();
int  snapshot(Entity* out, int maxEntities);
void aim_step(const Entity* list, int n);
void worker_start();
void worker_stop();
bool dump_namespace(const char* ns, const char* path);

}
