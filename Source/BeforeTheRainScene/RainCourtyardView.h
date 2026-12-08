#pragma once
#include "Camera/CameraComponent.h"

namespace RainCourtyardView
{
inline void Apply(UCameraComponent& Camera)
{
    auto& Grade=Camera.PostProcessSettings;
    Grade.bOverride_AutoExposureBias=true;
    Grade.AutoExposureBias=-1.65f;
    Grade.bOverride_FilmToe=true;
    Grade.FilmToe=.43f;
    Grade.bOverride_LocalExposureShadowContrastScale=true;
    Grade.LocalExposureShadowContrastScale=.86f;
}
}
