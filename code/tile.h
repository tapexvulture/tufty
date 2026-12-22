#pragma once
#include "tufty.h"

static s32
ReplaceMissingTile(s32 *pTileValues, s32 GetsReplaced, s32 ReplaceWith)
{
    int NumValuesReplaced = 0;
    for (int i = 0; i < gTotalTilesInWorld; ++i) {
        if (pTileValues[i] == GetsReplaced) {
            pTileValues[i] = ReplaceWith;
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
GetTileTypePointer(const tile_map *pTileMap, int Slot)
{
    meta_bitmap *pResult = pTileMap->TileTypes.Get(Slot);
    return pResult;
}


