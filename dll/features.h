#pragma once

// Feature placeholders.
// This build is a pure UI prototype: every function below is intentionally
// empty. Nothing reads or writes FiveM memory, input or game state.
void Feature_SilentAim(bool enabled, float fov);
void Feature_Triggerbot(bool enabled, int delayMs);

void Feature_SkeletonEsp(bool enabled, const float color[4]);
void Feature_HeadCircleEsp(bool enabled, const float color[4]);
void Feature_TracerEsp(bool enabled, int mode, const float color[4]);
void Feature_BoxEsp(bool enabled, const float color[4]);

void Feature_HealHealth();
void Feature_HealArmor();
void Feature_NoClip(bool enabled);
void Feature_Shrink(bool enabled);
void Feature_FastRun(bool enabled);
void Feature_NoStamina(bool enabled);
void Feature_HighJump(bool enabled);

void Feature_VehicleSpawner();
void Feature_WeaponSpawner();
void Feature_AmmoFull();
void Feature_ForceWeaponWheel();

void Feature_AntiBan(bool enabled);
void Feature_BypassFiveGuard(bool enabled);
void Feature_BypassWave(bool enabled);
void Feature_BypassElectron(bool enabled);
