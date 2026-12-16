#pragma once

class Camera;
bool InitializeBulletModel(const char* fbxPath);
void SetBulletModelCamera(Camera* camera);
void FinalizeBulletModel();
