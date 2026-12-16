#pragma once
#include "tufty.h"

struct render_params
{
    v2f CameraM;
    v2f ScreenCenter;
    f32 PixelsPerMeter;
};

static v2i
GetTileCoordFromWorldM(v2f WorldM)
{
    WorldM = (1.0f / gBaseTileSideM) * WorldM;
    v2i Result = GetFlooredV2iFromV2f(WorldM);
    return Result;
}

static v2f
GetWorldMFromTileCoord(v2i TileCoord)
{
    v2f Result = gBaseTileSideM * GetV2fFromV2i(TileCoord);
    return Result;
}

static v2f
GetScreenPxFromWorldM(v2f WorldM, const render_params *pRenderParams)
{
    // ScreenPx = ScreenCenter + PPM * (WorldM - CameraM)
    v2f Result = pRenderParams->ScreenCenter + pRenderParams->PixelsPerMeter * (WorldM - pRenderParams->CameraM);
    return Result;
}

static v2f
GetWorldMFromScreenPx(v2f ScreenPx, const render_params *pRenderParams)
{
    // WorldM = CameraM + (ScreenPx - ScreenCenter) / PPM
    v2f Result = pRenderParams->CameraM + (1.0f / pRenderParams->PixelsPerMeter) * (ScreenPx - pRenderParams->ScreenCenter);
    return Result;
}

static v2f
ClampCamera(v2f PlayerM, v2f ScreenCenter, f32 PixelsPerMeter) 
{
    v2f HalfScreenM = (1.0f / PixelsPerMeter) * ScreenCenter;
    v2f CamMin = v2f{HalfScreenM.X, HalfScreenM.Y};
    v2f CamMax = v2f{gMetersInWorldX - HalfScreenM.X, gMetersInWorldY - HalfScreenM.Y};

    f32 X = CamMin.X > PlayerM.X ? CamMin.X : PlayerM.X;
    X = X < CamMax.X ? X : CamMax.X;

    f32 Y = CamMin.Y > PlayerM.Y ? CamMin.Y : PlayerM.Y;
    Y = Y < CamMax.Y ? Y : CamMax.Y;

    v2f Result = v2f{X, Y};

    return Result;
}

static hsv_color
RgbToHsv(rgb_color Rgb)
{
    hsv_color Result = {};
    f32 Max = Rgb.R;
    f32 Min = Rgb.R;
    for (int i = 1; i < 3; ++i) {
        if (Rgb.Channels[i] > Max) {
            Max = Rgb.Channels[i];
        }
        if (Rgb.Channels[i] < Min) {
            Min = Rgb.Channels[i];
        }
    }

    f32 SixtyDegrees = TWO_PI / 6;
    f32 WheelOffset = 0;
    f32 Pull = 0;
    if (Max == Rgb.R) {
        WheelOffset = 0;
        Pull = SixtyDegrees * (Rgb.G - Rgb.B);
    }
    else if (Max == Rgb.G) {
        WheelOffset = SixtyDegrees * 2.0f;
        Pull = SixtyDegrees * (Rgb.B - Rgb.R);
    }
    else if (Max == Rgb.B) {
        WheelOffset = SixtyDegrees * 4.0f;
        Pull = SixtyDegrees * (Rgb.R - Rgb.G);
    }
    f32 Denominator = Max - Min;

    if (Denominator == 0) {
        Result.H = 0;
    }
    else {
        Result.H = WheelOffset + Pull / Denominator;
    }

    if (Max == 0) {
        Result.S = 0;
    }
    else {
        Result.S = (Max - Min) / Max;
    }

    Result.V = Max;

    return Result;
}

static rgb_color
HsvToRgb(hsv_color Hsv)
{
    f32 Chroma = Hsv.V * Hsv.S;
    f32 Grayness = Hsv.V - Chroma;
    f32 SixtyDegrees = TWO_PI / 6;
    f32 HuePrime = Hsv.H / SixtyDegrees;
    s32 HueSlice = (s32)HuePrime;
    f32 MiddleChannel = Chroma * (1.0f - fabs(fmodf(HuePrime, 2.0f) - 1.0f));
    rgb_color BeforeGrayAddedBack = {};
    switch (HueSlice) {
        case 0:
            {
                BeforeGrayAddedBack = {Chroma, MiddleChannel, 0};
            } break;

        case 1:
            {
                BeforeGrayAddedBack = {MiddleChannel, Chroma, 0};
            } break;

        case 2:
            {
                BeforeGrayAddedBack = {0, Chroma, MiddleChannel};
            } break;

        case 3:
            {
                BeforeGrayAddedBack = {0, MiddleChannel, Chroma};
            } break;

        case 4:
            {
                BeforeGrayAddedBack = {MiddleChannel, 0, Chroma};
            } break;

        case 5:
            {
                BeforeGrayAddedBack = {Chroma, 0, MiddleChannel};
            } break;
    }

    rgb_color Result = {BeforeGrayAddedBack.R + Grayness,
        BeforeGrayAddedBack.G + Grayness,
        BeforeGrayAddedBack.B + Grayness,
        1.0f};

    return Result;
}

static v2i
GetTileCoordsFromMouseCoords(const render_params *pRenderParams)
{
    v2i Result;
    v2f MouseWorldM = GetWorldMFromScreenPx(gMousePx, pRenderParams);
    Result = GetTileCoordFromWorldM(MouseWorldM);

    return Result;
}

static f32
GetPixelsPerMeterForZoomLevel(s32 ZoomLevel)
{
    assert(-2 <= ZoomLevel && 2 >= ZoomLevel);
    f32 Result = (f32)(16 << (ZoomLevel + 2));

    f32 TileSidePx = (f32)(16 << (ZoomLevel + 2));
    Result = TileSidePx / gBaseTileSideM;

    return Result;
}

static render_params
GetRenderParams(f32 FramebufWidth, f32 FramebufHeight, v2f PlayerPos, v2f CameraPos, s32 ZoomLevel)
{
    render_params Result = {};

    Result.PixelsPerMeter = GetPixelsPerMeterForZoomLevel(ZoomLevel);
    Result.ScreenCenter = v2f{FramebufWidth * 0.5f, FramebufHeight * 0.5f};

    if (gFreeCameraIsActive) {
        Result.CameraM = CameraPos;
    }
    else {
        Result.CameraM = ClampCamera(PlayerPos, Result.ScreenCenter, Result.PixelsPerMeter);
    }

    return Result;
}

