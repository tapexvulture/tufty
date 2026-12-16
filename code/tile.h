#pragma once
#include "tufty.h"

static int
SearchAndReplaceTileValue(tilemap *pTilemap, s32 GetsReplaced, s32 ReplaceWith)
{
    int NumValuesReplaced = 0;
    for (int NthTile = 0;
         NthTile < gTotalTilesInWorld;
         ++NthTile)
    {
        s32 *ThisTileValue = pTilemap->TileValues + NthTile;
        if (*ThisTileValue == GetsReplaced)
        {
            *ThisTileValue = ReplaceWith;
            ++NumValuesReplaced;
        }
    }
    return NumValuesReplaced;
}

static b32
TileCoordIsInsideTilemap(v2i TileCoord)
{
    b32 Result = (TileCoord.X >= 0 && 
                  TileCoord.X < gTilesInWorldX &&
                  TileCoord.Y >= 0 &&
                  TileCoord.Y < gTilesInWorldY);

    return Result;
}

static void
SetTileValue(s32 *pTileValues, v2i TileToChange, s32 NewValue)
{
    assert(TileCoordIsInsideTilemap(TileToChange));
    s32 Coord1D = TileToChange.Y * gTilesInWorldX + TileToChange.X;
    pTileValues[Coord1D] = NewValue;
}

static s32
GetTileValue(s32 *pTileValues, v2i TileToGet)
{
    if (TileCoordIsInsideTilemap(TileToGet) == false) {
        return 0;
    }
    s32 Coord1D = TileToGet.Y * gTilesInWorldX + TileToGet.X;
    s32 Result = pTileValues[Coord1D];
    return Result;
}

static meta_bitmap *
GetTileTypePointer(const tilemap *pTilemap, int Slot)
{
    meta_bitmap *pResult = pTilemap->TileTypes.Get(Slot);
    return pResult;
}


