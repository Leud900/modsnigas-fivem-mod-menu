// Feature stubs. Intentionally empty: the menu is an UI prototype and every
// option does nothing. No game memory, no input simulation, no anti-cheat
// interaction happens here (or anywhere else in this DLL).
#include "features.h"

void Feature_SilentAim(bool enabled, float fov) {
    (void)enabled;
    (void)fov;
}

void Feature_Triggerbot(bool enabled, int delayMs) {
    (void)enabled;
    (void)delayMs;
}

void Feature_SkeletonEsp(bool enabled, const float color[4]) {
    (void)enabled;
    (void)color;
}

void Feature_HeadCircleEsp(bool enabled, const float color[4]) {
    (void)enabled;
    (void)color;
}

void Feature_TracerEsp(bool enabled, int mode, const float color[4]) {
    (void)enabled;
    (void)mode;
    (void)color;
}

void Feature_BoxEsp(bool enabled, const float color[4]) {
    (void)enabled;
    (void)color;
}

void Feature_HealHealth() {}
void Feature_HealArmor() {}

void Feature_NoClip(bool enabled) {
    (void)enabled;
}

void Feature_Shrink(bool enabled) {
    (void)enabled;
}

void Feature_FastRun(bool enabled) {
    (void)enabled;
}

void Feature_NoStamina(bool enabled) {
    (void)enabled;
}

void Feature_HighJump(bool enabled) {
    (void)enabled;
}

void Feature_VehicleSpawner() {}
void Feature_WeaponSpawner() {}
void Feature_AmmoFull() {}
void Feature_ForceWeaponWheel() {}

void Feature_AntiBan(bool enabled) {
    (void)enabled;
}

void Feature_BypassFiveGuard(bool enabled) {
    (void)enabled;
}

void Feature_BypassWave(bool enabled) {
    (void)enabled;
}

void Feature_BypassElectron(bool enabled) {
    (void)enabled;
}
