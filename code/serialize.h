#pragma once
#include "tufty.h"


static size_t
SaveProject(tile_map *pTileMap, arena *pTransArena)
{

    char *pSavePath = PushArray(pTransArena, char, gNullStringLen);
    b32 GotFilePath = fpGetFilePathFromDialog(pSavePath, gNullStringLen, true);
    if (!GotFilePath) { 
        return 0;
    }

    arena OutfileArena;
    // At some point we'll overflow the arena if our saved projects grow to be larger than 1mb
    InitSubArena(&OutfileArena, pTransArena, Megabytes(1));
    arena *pOutfileArena = &OutfileArena;
    saved_project *pHeader = PushPackedStruct(pOutfileArena, saved_project);

    // Magic number
    char *pMagicNumber = "TUFT";
    size_t MagicNumberSize = strlen(pMagicNumber);
    Assert(MagicNumberSize == 4);
    memcpy(pHeader->MagicNumber, pMagicNumber, MagicNumberSize);

    // Version number
    pHeader->VersionNumber = 1;

    // Tile map dimensions
    pHeader->TilesInWorldX = (s32)gTilesInWorldX;
    pHeader->TilesInWorldY = (s32)gTilesInWorldY;

    // Meta bitmap size
    pHeader->MetaBitmapSize = (s32)sizeof(meta_bitmap);
    // Tile types array size
    pHeader->TileTypesArraySize = pTileMap->TileTypes.Capacity;

    // Tile types offset
    pHeader->TileTypesArrayOffset = (s32)pOutfileArena->Used;

    // Tile types array
    meta_bitmap *pCopyTileTypesHere = PushPackedArray(pOutfileArena, meta_bitmap, pTileMap->TileTypes.Capacity);
    memcpy(pCopyTileTypesHere, pTileMap->TileTypes.Data, GetByteCountForTypedArray(meta_bitmap, pTileMap->TileTypes.Capacity));

    // Tile values offset
    pHeader->TileValuesArrayOffset = (s32)pOutfileArena->Used;

    // Tile values array
    s32 *pCopyTileValuesHere = PushPackedArray(pOutfileArena, s32, gTotalTilesInWorld);
    size_t CopySize = GetByteCountForTypedArray(s32, gTotalTilesInWorld);
    memcpy(pCopyTileValuesHere, pTileMap->pTileValues, CopySize);

    // Write file
    size_t NumBytesToWrite = pOutfileArena->Used;

    size_t BytesWritten = fpWriteEntireFile(pSavePath, NumBytesToWrite, pOutfileArena->pBase);
    size_t Result = 0;
    if (BytesWritten == NumBytesToWrite) {
        Result = BytesWritten;
    }
    else {
        ReportAndReturnZero("Warning: Bytes written (%zu) by fpWriteEntireFile did not match NumBytesToWrite (%zu).",
                            BytesWritten, NumBytesToWrite);
    }
    return Result;
}

static size_t
LoadProject(game_state *pGameState, arena *pTransArena)
{
    tile_map *pTileMap = &pGameState->TileMap;
    
    char *pLoadedFileFilePath = PushArray(pTransArena, char, gNullStringLen);
    b32 GotFilePath = fpGetFilePathFromDialog(pLoadedFileFilePath, gNullStringLen, false);
    
    // Load checks
    if (!GotFilePath) {
        return 0;
    }

    size_t LoadedFileSize = fpGetFileSize(pLoadedFileFilePath);
    if (LoadedFileSize == 0) {
        ReportAndReturnZero("Failed to get size of selected project file. Aborting.");
    } 
    if (LoadedFileSize > Megabytes(4)) {
        ReportAndReturnZero("Selected project size is larger than 4 megabytes, which is the current limit. "
                            "Aborting.");
    }

    u8 *pLoadedDataStart = PushArray(pTransArena, u8, LoadedFileSize);
    size_t BytesReadIntoBuffer = fpReadFileInto(pLoadedFileFilePath, LoadedFileSize, pLoadedDataStart);
    if (BytesReadIntoBuffer != LoadedFileSize) {
        ReportAndReturnZero("Failed to read project file. Aborting.");
    } 

    saved_project *pHeader = (saved_project *)pLoadedDataStart;

    // check that the file is at least as long as pHeader before we read anything
    //      out of pHeader, in the case that the file is corrupted
    if (BytesReadIntoBuffer < sizeof(saved_project)) {
        ReportAndReturnZero("Loaded file wasn't large enough to contain required "
                            "header info. Aborting.");
    }

    // check magic number
    char *pCompareMagicNumber = "TUFT";
    if (memcmp(pHeader->MagicNumber, pCompareMagicNumber, strlen(pCompareMagicNumber)) != 0) {
        ReportAndReturnZero("Failed to read magic number \"TUFT\". Project file is invalid. Aborting.");
    }

    // check tile map dimensions
    if (pHeader->TilesInWorldX != gTilesInWorldX) {
        ReportAndReturnZero("Number of columns for tile map in loaded file (%d) "
                               "not equal to number of columns in the game running right now (%d). Aborting.",
                               pHeader->TilesInWorldX, (s32)gTilesInWorldX);
    }
    if (pHeader->TilesInWorldY != gTilesInWorldY) {
        ReportAndReturnZero("Number of rows for tile map in loaded file (%d) "
                               "not equal to number of rows in the game running right now (%d). Aborting.", 
                               pHeader->TilesInWorldY, (s32)gTilesInWorldY);
    }

    // check meta bitmap size. Have to cast sizeof(meta_bitmap) to s32 because it's
    //      an unsigned type
    if (pHeader->MetaBitmapSize != (s32)sizeof(meta_bitmap)) {
        ReportAndReturnZero("Size of meta bitmap in loaded project (%d) not equal to size of meta "
                            "bitmap in the game running right now (%zu). Aborting.", 
                            pHeader->MetaBitmapSize, sizeof(meta_bitmap));
    }


    // Tile types array checks
    if (pHeader->TileTypesArraySize < 0) {
        ReportAndReturnZero("Loaded file reported negative size for tile types array. "
                            "File appears to be corrupted. Aborting.");
    }
    if (pHeader->TileTypesArrayOffset < 0) {
        ReportAndReturnZero("Loaded file reported negative offset for tile types array. "
                            "File appears to be corrupted. Aborting.");
    }
    if (pHeader->TileTypesArraySize > pTileMap->TileTypes.Capacity) {
        ReportAndReturnZero("Number of tile types (%d) in the project you attempted to load exceeded "
                            "the max capacity set for the game running right now (%d, including nil zero slot). Aborting.", 
                            pHeader->TileTypesArraySize, pTileMap->TileTypes.Capacity);
    }
    size_t TileTypesArrayByteCount = GetByteCountForTypedArray(meta_bitmap, pHeader->TileTypesArraySize);
    size_t CheckTileTypesArrayEnd = pHeader->TileTypesArrayOffset + TileTypesArrayByteCount;
    if (CheckTileTypesArrayEnd > BytesReadIntoBuffer) {
        ReportAndReturnZero("Loaded file reports tile types array that would overflow the file's size. "
                            "File appears to be corrupted. Aborting.");

    }

    // Tile values array checks
    if (pHeader->TileValuesArrayOffset < 0) {
        ReportAndReturnZero("Loaded file reported negative offset for tile values array. "
                            "File appears to be corrupted. Aborting.");
    }
    int ReportedTileValuesCount = pHeader->TilesInWorldX * pHeader->TilesInWorldY;
    size_t TileValuesArrayByteCount = GetByteCountForTypedArray(s32, ReportedTileValuesCount);
    size_t CheckTileValuesArrayEnd = pHeader->TileValuesArrayOffset + TileValuesArrayByteCount;
    if (CheckTileValuesArrayEnd > BytesReadIntoBuffer) {
        ReportAndReturnZero("Loaded file reports tile values array that would overflow the file's size. "
                            "File appears to be corrupted. Aborting.");
    }

    // Copy tile types
    pTileMap->TileTypes.FullClear();
    memcpy(pTileMap->TileTypes.Data, (pLoadedDataStart + pHeader->TileTypesArrayOffset), TileTypesArrayByteCount);

    // Load the new bitmaps
    LoadTileBitmapsDir(pTileMap, pTransArena);

    
    // Copy tile values
    memcpy(pTileMap->pTileValues, (pLoadedDataStart + pHeader->TileValuesArrayOffset), TileValuesArrayByteCount);

    // Reset undo state
    ResetUndoState(pGameState);

    return LoadedFileSize;
}

