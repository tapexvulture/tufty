#pragma once
#include "tufty.h"

struct arena
{
    u8 *pBase;
    mem_idx Size;
    mem_idx Used;
};

struct v2f
{
    f32 X, Y;
};

// add 
v2f
operator+(v2f A, v2f B)
{
    v2f Result;

    Result.X = A.X + B.X;
    Result.Y = A.Y + B.Y;

    return Result;
}

// negate
v2f
operator-(v2f Vector)
{
    v2f Result;

    Result.X = -Vector.X;
    Result.Y = -Vector.Y;

    return Result;
}

// subtract
v2f
operator-(v2f A, v2f B)
{
    v2f Result;

    Result.X = A.X - B.X;
    Result.Y = A.Y - B.Y;

    return Result;
}

// float scalar-vector multiplication
v2f
operator*(f32 Scalar, v2f Vector)
{
    v2f Result;

    Result.X = Scalar * Vector.X;
    Result.Y = Scalar * Vector.Y;

    return Result;
}

// float vector-scalar multiplication
v2f
operator*(v2f Vector, f32 Scalar)
{
    v2f Result;

    Result.X = Scalar * Vector.X;
    Result.Y = Scalar * Vector.Y;

    return Result;
}

// float scalar-vector multiplication in place
v2f &
operator*=(v2f &Vector, f32 Scalar)
{
    Vector.X = Vector.X * Scalar;
    Vector.Y = Vector.Y * Scalar;

    return Vector;
}

// int scalar-vector multiplication in place
v2f
operator*(int Scalar, v2f Vector)
{
    v2f Result;

    Result.X = (f32)Scalar * Vector.X;
    Result.Y = (f32)Scalar * Vector.Y;

    return Result;
}



// int vector-scalar multiplication
v2f
operator*(v2f Vector, int Scalar)
{
    v2f Result;

    Result.X = (f32)Scalar * Vector.X;
    Result.Y = (f32)Scalar * Vector.Y;

    return Result;
}

// int scalar-vector multiplication in place
v2f &
operator*=(v2f &Vector, int Scalar)
{
    Vector.X = (f32)Scalar * Vector.X;
    Vector.Y = (f32)Scalar * Vector.Y;

    return Vector;
}

// vector-vector addition in place
v2f
operator+=(v2f &A, v2f B)
{
    A = A + B;
    return A;
}

// vector-vector subtraction in place
v2f
operator-=(v2f &A, v2f B)
{
    A = A - B;
    return A;
}

// test vector equality
b32
operator==(v2f A, v2f B)
{
    b32 Result = ((A.X == B.X) && (A.Y == B.Y));
    return Result;
}

struct v2i
{
    s32 X, Y;
};

// add 
v2i
operator+(v2i A, v2i B)
{
    v2i Result;

    Result.X = A.X + B.X;
    Result.Y = A.Y + B.Y;

    return Result;
}

// negate
v2i
operator-(v2i Vector)
{
    v2i Result;

    Result.X = -Vector.X;
    Result.Y = -Vector.Y;

    return Result;
}

// subtract
v2i
operator-(v2i A, v2i B)
{
    v2i Result;

    Result.X = A.X - B.X;
    Result.Y = A.Y - B.Y;

    return Result;
}

// int scalar-vector multiplication
v2i
operator*(int Scalar, v2i Vector)
{
    v2i Result;

    Result.X = Scalar * Vector.X;
    Result.Y = Scalar * Vector.Y;

    return Result;
}

// int vector-scalar multiplication
v2i
operator*(v2i Vector, int Scalar)
{
    v2i Result;

    Result.X = Scalar * Vector.X;
    Result.Y = Scalar * Vector.Y;

    return Result;
}

// float scalar-vector multiplication in place
v2i &
operator*=(v2i &Vector, int Scalar)
{
    Vector.X = Vector.X * Scalar;
    Vector.Y = Vector.Y * Scalar;

    return Vector;
}

// vector-vector addition in place
v2i
operator+=(v2i &A, v2i B)
{
    A = A + B;
    return A;
}

v2i
operator-=(v2i &A, v2i B)
{
    A = A - B;
    return A;
}

b32
operator==(v2i A, v2i B)
{
    b32 Result = ((A.X == B.X) && (A.Y == B.Y));
    return Result;
}

