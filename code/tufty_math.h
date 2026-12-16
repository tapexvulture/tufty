#pragma once
#include "tufty.h"

static u32
RoundF32ToU32(f32 Real)
{
    u32 Result = (u32)roundf(Real);
    return(Result);
}

static s32
RoundF32ToS32(f32 Real)
{
    s32 Result = (s32)roundf(Real);
    return(Result);
}

static s32
FloorF32ToS32(f32 Real)
{
    s32 Result = (s32)floorf(Real);
    return(Result);
}

static s32
CeilingF32ToS32(f32 Real)
{
    s32 Result = (s32)ceilf(Real);
    return(Result);
}

static s32
LerpS32(s32 A, s32 B, f32 T)
{
    s32 Result = A + T * (B - A);
    return(Result);
}

static f32
Square(f32 A)
{
    f32 Result = A * A;

    return Result;
}

static f32
Dot(v2f A, v2f B)
{
    f32 Result = A.X * B.X + A.Y * B.Y;

    return Result;
}

static v2i
GetFlooredV2iFromV2f(v2f FloatVector)
{
    // Do not use this in high-load codepaths since it calls floorf
    v2i Result = v2i{FloorF32ToS32(FloatVector.X), FloorF32ToS32(FloatVector.Y)};
    return Result;
}

static v2f
GetV2fFromV2i(v2i IntVector)
{
    v2f Result = {(f32)IntVector.X, (f32)IntVector.Y};
    return Result;
}
