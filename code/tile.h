#pragma once
#include "tufty.h"

static void
SetTileValue(s32 *TileValues, s32 IdxToChange, s32 NewValue)
{
    TileValues[IdxToChange] = NewValue;
}

static int
SearchAndReplaceTileValue(tile_map *pTileMap, s32 GetsReplaced, s32 ReplaceWith)
{
    int NumValuesReplaced = 0;
    for (int NthTile = 0;
         NthTile < gTotalTilesInWorld;
         ++NthTile)
    {
        s32 *ThisTileValue = pTileMap->TileValues + NthTile;
        if (*ThisTileValue == GetsReplaced)
        {
            *ThisTileValue = ReplaceWith;
            ++NumValuesReplaced;
        }
    }
    return NumValuesReplaced;
}

static int
Get1DTileCoordFrom2DCoord(int NumCols, v2i CoordIn2D)
{
    assert(CoordIn2D.X >= 0);
    assert(CoordIn2D.Y >= 0);
    int Result = CoordIn2D.Y * gTilesInWorldX + CoordIn2D.X;
    return Result;
}

static f32
GetTileSideForZoomLevel(s32 ZoomLevel)
{
    assert(-2 <= ZoomLevel && 2 >= ZoomLevel);
    f32 Result = (f32)(16 << (ZoomLevel + 2));
    return Result;
}

static v2i
GetTileCoordsFromMouseCoords(s32 ZoomLevel, v2f MostTile)
{
    v2i Result = {};
    f32 TileSidePx = GetTileSideForZoomLevel(ZoomLevel);
    Result.X = MostTile.X + gpMouse->X / TileSidePx;
    Result.Y = MostTile.Y + gpMouse->Y / TileSidePx;
    
    return Result;
}

static s32
GetTileValueFrom1DCoord(s32 *pTileValues, int CoordIn1D)
{
    s32 Result = pTileValues[CoordIn1D];
    return Result;
}

static meta_bitmap *
GetTileTypePointer(const tile_map *pTileMap, int Slot)
{
    meta_bitmap *pResult = pTileMap->TileTypes.Get(Slot);
    return pResult;
}


