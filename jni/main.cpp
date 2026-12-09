#include <mod/amlmod.h>
#include <mod/logger.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

MYMOD(net.johnjuan.onehitonekill, OneHitOneKill, 1.1, JohnJuan)

struct CVector { float x, y, z; };

static void* g_lib = nullptr;
static void* (*FindPlayerPed)(int) = nullptr;
static bool  (*IsAlive)(void*) = nullptr;

static bool  g_affectNPCs = false;
static float g_prevVz = 0.0f;
static void* g_prevVeh = nullptr;
static float g_prevCarSpd = 0.0f;

static inline void* Veh(void* p) { return *(void**)((uint8_t*)p + 0x590); }
static inline float Health(void* p) { return *(float*)((uint8_t*)p + 0x544); }
static inline float Armour(void* p) { return *(float*)((uint8_t*)p + 0x54C); }
static inline void KillInstant(void* p) {
    *(float*)((uint8_t*)p + 0x544) = 0.0f;
    *(float*)((uint8_t*)p + 0x54C) = 0.0f;
}
static inline CVector Speed(void* e) { return *(CVector*)((uint8_t*)e + 0x44); }

static void LoadOrCreateINI() {
    const char* paths[] = {
        "/sdcard/Android_unprotected/data/com.rockstargames.gtasa/configs/OneHitOneKill.ini",
        "/sdcard/Android/data/com.rockstargames.gtasa/configs/OneHitOneKill.ini"
    };
    FILE* f = nullptr;
    for(const char* p : paths) {
        f = fopen(p, "r");
        if(f) break;
    }
    if(!f) {
        f = fopen(paths[0], "w");
        if(f) {
            fprintf(f, "[Settings]\n; 0 = So o CJ morre com 1 hit | 1 = NPCs tambem morrem com 1 hit\nAffectNPCs=0\n");
            fclose(f);
        }
        return;
    }
    char line[128];
    while(fgets(line, sizeof(line), f)) {
        int val = 0;
        if(sscanf(line, "AffectNPCs=%d", &val) == 1) {
            g_affectNPCs = (val != 0);
        }
    }
    fclose(f);
}

DECL_HOOKv(ComputeDamageHook, void* calc, void* victim, void* resp, bool b) {
    float hpBefore = victim ? Health(victim) : 0.0f;
    float armBefore = victim ? Armour(victim) : 0.0f;

    ComputeDamageHook(calc, victim, resp, b);
    if(!victim) return;

    void* player = FindPlayerPed ? FindPlayerPed(0) : nullptr;
    if(victim != player && !g_affectNPCs) return;

    if(Health(victim) < hpBefore || Armour(victim) < armBefore) {
        KillInstant(victim);
    }
}

DECL_HOOKv(PlayerControlHook, void* player) {
    PlayerControlHook(player);
    if(!player || (IsAlive && !IsAlive(player)) || Health(player) <= 0.0f) {
        g_prevVz = 0.0f;
        g_prevVeh = nullptr;
        g_prevCarSpd = 0.0f;
        return;
    }

    void* v = Veh(player);
    if(v) {
        CVector sp = Speed(v);
        float spd = sqrtf(sp.x*sp.x + sp.y*sp.y + sp.z*sp.z);
        if(v == g_prevVeh && (g_prevCarSpd - spd) > 0.14f) {
            KillInstant(player);
        }
        g_prevVeh = v;
        g_prevCarSpd = spd;
        g_prevVz = 0.0f;
    } else {
        float vz = Speed(player).z;
        if(g_prevVz < -0.11f && vz > -0.02f) {
            KillInstant(player);
        }
        g_prevVz = vz;
        g_prevVeh = nullptr;
        g_prevCarSpd = 0.0f;
    }
}

#define SYM(var, name) *(uintptr_t*)(&var) = aml->GetSym(g_lib, name)

extern "C" void OnModLoad() {
    g_lib = aml->GetLibHandle("libGTASA.so");
    if(!g_lib) return;

    LoadOrCreateINI();

    SYM(FindPlayerPed, "_Z13FindPlayerPedi");
    SYM(IsAlive, "_ZNK4CPed7IsAliveEv");

    HOOKSYM(ComputeDamageHook, g_lib, "_ZN28CPedDamageResponseCalculator21ComputeDamageResponseEP4CPedR18CPedDamageResponseb");
    HOOKSYM(PlayerControlHook, g_lib, "_ZN10CPlayerPed14ProcessControlEv");
}
