#pragma once

#include "Module.h"

// CameraRig manages the main camera with Unity-like controls:
//   - Hold Right Mouse Button: FPS-style free look (mouse) + WASD movement.
//   - Hold Alt + Left Mouse Button: orbit around the focus target.
//   - Mouse wheel: zoom in/out along the view direction.
//   - F: focus the camera on the world origin.
//   - Hold Shift: multiply movement/zoom speed.
class CameraRig : public Module
{
    Vector3 position;
    Vector3 target = Vector3::Zero;
    float   yaw = 0.0f;
    float   pitch = 0.0f;
    float   distance = 10.0f;

    Matrix  view;
    Matrix  camera;
    bool    enabled = true;
    bool    enableInput = true;
    int     dragPosX = 0;
    int     dragPosY = 0;
    int     lastScrollWheel = 0;
    bool    prevFKey = false;
    UINT64  lastMilis = 0;
    UINT64  elapsedMilis = 0;
    float   nearPlane = 0.1f;
    float   farPlane = 250.0f;
    float   fov = XM_PIDIV4;

public:
    bool init() override;
    void update() override;

    void setEnable(bool flag) { enabled = flag; }
    bool getEnabled() const { return enabled; }

    void setEnableInput(bool flag) { enableInput = flag; }
    bool getEnableInput() const { return enableInput; }

    const Matrix&  getCamera() const { return camera; }
    const Matrix&  getView() const { return view; }
    const Vector3& getPos() const { return position; }

    float getFov() const { return fov; }
    float getNearPlane() const { return nearPlane; }
    float getFarPlane() const { return farPlane; }

    Matrix getPerspectiveProj(float aspect) const;

private:
    Vector3 forward() const;
    void    updateView();
};
