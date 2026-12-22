#pragma once
#include "tufty.h"

static mem_idx
SaveProject(tile_map *pTilemap, player *pPlayer, arena *pTransArena)
{
    // If we successfully got a filepath from the OS file dialog and wrote the project to a file,
    //      this function returns the number of bytes written to that file. If we didn't have
    //      anything to write (e.g., empty project), or some failure occurred along the way,
    //      we return 0. The caller can interpret this in whichever way they choose.

    mem_idx Result = 0;

    // On Windows we call GetSaveFileNameA. It returns either nonzero or zero.
    //      The return value is NONZERO if: 
    //              - the user specifies a filepath, and 
    //              - clicks the OK button, and
    //              - the function is successful.
    //      The return value is ZERO if:
    //              - the user cancels, or
    //              - the user closes the dialog box, or
    //              - an error, such as the file name buffer being too small, occurred.
    char *pSavepath = PushArray(pTransArena, char, gNullStringLen);
    int GetFilePathResult = fpGetFilePathFromDialog(pSavepath, gNullStringLen, true);
    if (GetFilePathResult == 0) { 
        return 0;
    }

    arena OutfileArena;
    InitSubArena(&OutfileArena, pTransArena, Megabytes(1));
    arena *pOutfileArena = &OutfileArena;
    saved_project *pHeader = PushPackedStruct(pOutfileArena, saved_project);

    // Magic number
    char *pMagicNumber = "TUFT";
    mem_idx MagicNumberSize = strnlen(pMagicNumber, gNullStringLen);
    assert(MagicNumberSize == 4);
    for (int NthLetter = 0; NthLetter < MagicNumberSize; ++NthLetter) {
        pHeader->MagicNumber[NthLetter] = pMagicNumber[NthLetter];
    }

    // Fields we can just copy    
    pHeader->NumTileTypes = pTilemap->TileTypes.CountNonEmptySlots();

    // Tile type filepaths
    pHeader->TileTypeFilePathsOffset = pOutfileArena->Used;
    arr_meta_bitmap *pTypes = &pTilemap->TileTypes;
    for (int Slot = 0; Slot < pTypes->Capacity; ++Slot) {
        meta_bitmap *pIt = pTypes->Get(Slot);
        if (pIt->IsEmpty() == false) {
            mem_idx FilePathLen = strlen(pIt->FilePath);
            ++FilePathLen;
            char *FilePathBufferInOutfile = PushPackedArray(pOutfileArena, char, FilePathLen);
            snprintf(FilePathBufferInOutfile, FilePathLen, "%s", pIt->FilePath);
        }
    }

    // Tile values
    pHeader->TileValuesOffset = pOutfileArena->Used;
    s32 *TileValuesInOutfile = PushPackedArray(pOutfileArena, s32, gTotalTilesInWorld);
    memcpy(TileValuesInOutfile, pTilemap->pTileValues, gTilesInWorldNumBytes);

    // Write file
    mem_idx NumBytesToWrite = pOutfileArena->Used;

    // TODO(AARON): On Windows we have updated WriteEntireFile to return the number of bytes the file wrote,
    //      so that we can return that from this function.
    mem_idx BytesWritten = fpWriteEntireFile(pSavepath, NumBytesToWrite, pOutfileArena->pBase);
    if (BytesWritten != NumBytesToWrite) {
        Result = 0;
    }
    else {
        Result = BytesWritten;
    }

    return Result;
}

static mem_idx
LoadProject(player *pPlayer, tile_map *pTilemap, arena *pTransArena)
{
    char *pLoadedFileFilePath = PushArray(pTransArena, char, gNullStringLen);
    int GetFilePathResult = fpGetFilePathFromDialog(pLoadedFileFilePath, gNullStringLen, false);
    if (GetFilePathResult == 0) {
        return 0;
    }

    u32 LoadedFileSize = fpGetFileSize(pLoadedFileFilePath);
    if (LoadedFileSize == 0) {
        return 0;
    } 

    u8 *pLoadedDataStart = PushArray(pTransArena, u8, LoadedFileSize);
    mem_idx BytesReadIntoBuffer = fpReadFileInto(pLoadedFileFilePath, LoadedFileSize, pLoadedDataStart);
    if (BytesReadIntoBuffer == 0) {
        return 0;
    } 

    saved_project *pHeader = (saved_project *)pLoadedDataStart;

    // char MagicNumber[4];
    char *pCompareMagicNumber = "TUFT";
    for (int LetterIdx = 0; LetterIdx < 4; ++LetterIdx) {
        if (pCompareMagicNumber[LetterIdx] != pHeader->MagicNumber[LetterIdx]) {
            return 0;
        }
    }

    char *pFilePathToCopyCursor = (char *)(pLoadedDataStart + pHeader->TileTypeFilePathsOffset);
    arr_meta_bitmap *pTileTypes = &pTilemap->TileTypes;
    pTileTypes->FullClear();
    for (int NthTileType = 0; NthTileType < pHeader->NumTileTypes; ++NthTileType) {
        int AddedToSlotN = pTileTypes->Add(pFilePathToCopyCursor);
        assert(AddedToSlotN);
        pFilePathToCopyCursor += strlen(pFilePathToCopyCursor) + 1;
    }

    // Tile values
    memcpy(pTilemap->pTileValues, pLoadedDataStart + pHeader->TileValuesOffset, 
           GetByteCountForTypedArray(s32, gTilesInWorldY * gTilesInWorldX));

    LoadTileBitmapsDir(pTilemap, pTransArena);

    return 0;
}

