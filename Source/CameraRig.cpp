#include "Globals.h"
#include "CameraRig.h"

#include "Mouse.h"
#include "Keyboard.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace
{
    constexpr float kLookSensitivity = 0.003f; // radians per pixel
    constexpr float kSpeed            = 5.0f;  // base movement speed (units/sec)
    constexpr float kShiftMultiplier  = 2.5f;
    constexpr float kZoomStep         = 1.0f;  // distance per wheel notch
    constexpr float kMinDistance      = 0.5f;
    constexpr float kMaxPitch         = 1.55334f; // ~89 degrees
}

bool CameraRig::init()
{
    position = Vector3(0.0f, 0.0f, 10.0f);
    target = Vector3::Zero;
    yaw = 0.0f;
    pitch = 0.0f;
    distance = 10.0f;

    updateView();

    lastMilis = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();

    return true;
}

Vector3 CameraRig::forward() const
{
    const float cp = cosf(pitch);
    return Vector3(sinf(yaw) * cp, sinf(pitch), -cosf(yaw) * cp);
}

void CameraRig::updateView()
{
    const Vector3 fwd = forward();
    view = Matrix::CreateLookAt(position, position + fwd, Vector3::Up);
    camera = view.Invert();
}

void CameraRig::update()
{
    Mouse& mouse = Mouse::Get();
    const Mouse::State& mouseState = mouse.GetState();

    UINT64 currentMilis = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();

    elapsedMilis = currentMilis - lastMilis;
    lastMilis = currentMilis;

    if (enabled)
    {
        if (enableInput)
        {
            Keyboard& keyboard = Keyboard::Get();
            const Keyboard::State& keyState = keyboard.GetState();

            const float dt = elapsedMilis * 0.001f;
            const bool shift = keyState.LeftShift || keyState.RightShift;
            const bool alt = keyState.LeftAlt || keyState.RightAlt;

            const float dx = float(mouseState.x - dragPosX);
            const float dy = float(mouseState.y - dragPosY);

            const float speed = kSpeed * (shift ? kShiftMultiplier : 1.0f) * dt;

            if (mouseState.rightButton)
            {
                yaw += dx * kLookSensitivity;
                pitch -= dy * kLookSensitivity;
                pitch = (pitch < -kMaxPitch) ? -kMaxPitch : (pitch > kMaxPitch ? kMaxPitch : pitch);

                const Vector3 moveForward(sinf(yaw), 0.0f, -cosf(yaw));
                const Vector3 moveRight(cosf(yaw), 0.0f, sinf(yaw));

                Vector3 translate = Vector3::Zero;
                if (keyState.W) translate += moveForward;
                if (keyState.S) translate -= moveForward;
                if (keyState.A) translate -= moveRight;
                if (keyState.D) translate += moveRight;
                if (keyState.Q) translate += Vector3::Up;
                if (keyState.E) translate -= Vector3::Up;

                position += translate * speed;
                target = position + forward() * distance;
            }

            if (alt && mouseState.leftButton)
            {
                yaw += dx * kLookSensitivity;
                pitch -= dy * kLookSensitivity;
                pitch = (pitch < -kMaxPitch) ? -kMaxPitch : (pitch > kMaxPitch ? kMaxPitch : pitch);

                position = target - forward() * distance;
            }

            const int wheel = mouseState.scrollWheelValue - lastScrollWheel;
            lastScrollWheel = mouseState.scrollWheelValue;
            if (wheel != 0)
            {
                const float notches = float(wheel) / 120.0f;
                const float factor = shift ? kShiftMultiplier : 1.0f;
                position += forward() * (notches * kZoomStep * factor);
                distance = std::max(kMinDistance, (target - position).Length());
            }

            if (keyState.F && !prevFKey)
            {
                target = Vector3::Zero;
                distance = 10.0f;
                position = target - forward() * distance;
            }
            prevFKey = keyState.F;
        }

        updateView();
    }

    dragPosX = mouseState.x;
    dragPosY = mouseState.y;
}

Matrix CameraRig::getPerspectiveProj(float aspect) const
{
    return Matrix::CreatePerspectiveFieldOfView(fov, aspect, nearPlane, farPlane);
}
