#pragma once
#include "tufty.h"

// static size_t
// SaveProject(tile_map *pTileMap, player *pPlayer, arena *pTransArena)
// {
//     // If we successfully got a filepath from the OS file dialog and wrote the project to a file,
//     //      this function returns the number of bytes written to that file. If we didn't have
//     //      anything to write (e.g., empty project), or some failure occurred along the way,
//     //      we return 0. The caller can interpret this in whichever way they choose.
//
//     size_t Result = 0;
//
//     // On Windows we call GetSaveFileNameA. It returns either nonzero or zero.
//     //      The return value is NONZERO if: 
//     //              - the user specifies a filepath, and 
//     //              - clicks the OK button, and
//     //              - the function is successful.
//     //      The return value is ZERO if:
//     //              - the user cancels, or
//     //              - the user closes the dialog box, or
//     //              - an error, such as the file name buffer being too small, occurred.
//     char *pSavepath = PushArray(pTransArena, char, gNullStringLen);
//     int GetFilePathResult = fpGetFilePathFromDialog(pSavepath, gNullStringLen, true);
//     if (GetFilePathResult == 0) { 
//         return 0;
//     }
//
//     arena OutfileArena;
//     InitSubArena(&OutfileArena, pTransArena, Megabytes(1));
//     arena *pOutfileArena = &OutfileArena;
//     saved_project *pHeader = PushPackedStruct(pOutfileArena, saved_project);
//
//     // Magic number
//     char *pMagicNumber = "TUFT";
//     size_t MagicNumberSize = strnlen(pMagicNumber, gNullStringLen);
//     assert(MagicNumberSize == 4);
//     for (int NthLetter = 0; NthLetter < MagicNumberSize; ++NthLetter) {
//         pHeader->MagicNumber[NthLetter] = pMagicNumber[NthLetter];
//     }
//
//     // Fields we can just copy    
//     pHeader->NumTileTypes = pTileMap->TileTypes.CountNonEmptySlots();
//
//     // Tile type filepaths
//     pHeader->TileTypesOffset = pOutfileArena->Used;
//     arr_meta_bitmap *pTypes = &pTileMap->TileTypes;
//     for (int Slot = 0; Slot < pTypes->Capacity; ++Slot) {
//         meta_bitmap *pIt = pTypes->Get(Slot);
//         if (pIt->IsEmpty() == false) {
//             size_t FilePathLen = strlen(pIt->FilePath);
//             ++FilePathLen;
//             char *FilePathBufferInOutfile = PushPackedArray(pOutfileArena, char, FilePathLen);
//             snprintf(FilePathBufferInOutfile, FilePathLen, "%s", pIt->FilePath);
//         }
//     }
//
//     // Tile values
//     pHeader->TileValuesOffset = pOutfileArena->Used;
//     s32 *TileValuesInOutfile = PushPackedArray(pOutfileArena, s32, gTotalTilesInWorld);
//     memcpy(TileValuesInOutfile, pTileMap->pTileValues, gTilesInWorldNumBytes);
//
//     // Write file
//     size_t NumBytesToWrite = pOutfileArena->Used;
//
//     // TODO(AARON): On Windows we have updated WriteEntireFile to return the number of bytes the file wrote,
//     //      so that we can return that from this function.
//     size_t BytesWritten = fpWriteEntireFile(pSavepath, NumBytesToWrite, pOutfileArena->pBase);
//     if (BytesWritten != NumBytesToWrite) {
//         Result = 0;
//     }
//     else {
//         Result = BytesWritten;
//     }
//
//     return Result;
// }

static size_t
LoadProject(player *pPlayer, tile_map *pTileMap, arena *pTransArena)
{
    char *pLoadedFileFilePath = PushArray(pTransArena, char, gNullStringLen);
    int GetFilePathResult = fpGetFilePathFromDialog(pLoadedFileFilePath, gNullStringLen, false);
    
    // Load checks
    if (GetFilePathResult == 0) {
        Report("Failed to get file path. Aborting.");
        return 0;
    }

    u32 LoadedFileSize = fpGetFileSize(pLoadedFileFilePath);
    if (LoadedFileSize == 0) {
        Report("Failed to get size of selected project file. Aborting.");
        return 0;
    } 

    u8 *pLoadedDataStart = PushArray(pTransArena, u8, LoadedFileSize);
    size_t BytesReadIntoBuffer = fpReadFileInto(pLoadedFileFilePath, LoadedFileSize, pLoadedDataStart);
    if (BytesReadIntoBuffer == 0) {
        Report("Failed to read project file. Aborting.");
        return 0;
    } 

    saved_project *pHeader = (saved_project *)pLoadedDataStart;

    // check magic number
    char *pCompareMagicNumber = "TUFT";
    for (int LetterIdx = 0; LetterIdx < 4; ++LetterIdx) {
        if (pCompareMagicNumber[LetterIdx] != pHeader->MagicNumber[LetterIdx]) {
            Report("Failed to read magic number \"TUFT\". Project file is invalid. Aborting.");
        }
        return 0;
    }

    // check tile map dimensions
    if (pHeader->TileMapDimensions.X != gTilesInWorldX) {
        Report("Number of columns for tile map in loaded file (%d) "
               "not equal to number of columns in the game running right now (%d). Aborting.",
               pHeader->TileMapDimensions.X, gTilesInWorldX);
        return 0;
    }
    if (pHeader->TileMapDimensions.Y != gTilesInWorldY) {
        Report("Number of rows for tile map in loaded file (%d) "
               "not equal to number of rows in the game running right now (%d). Aborting.", 
               pHeader->TileMapDimensions.Y, gTilesInWorldY);
        return 0;
    }

    // Tile types
    if (pHeader->TileTypesArraySize >= pTileMap->TileTypes.Capacity) {
        Report("Number of tile types (%d) in the project you attempted to load exceeded "
               "the max capacity set for the game running right now (%d, including nil zero slot). Aborting.", 
               pHeader->TileTypesArraySize, pTileMap->TileTypes.Capacity);
        return 0;
    }

    if (pHeader->MetaBitmapSize != sizeof(meta_bitmap)) {
        Report("Size of meta bitmap in loaded project (%d) not equal to size of meta "
               "bitmap in the game running right now (%d). Aborting.", 
               pHeader->MetaBitmapSize, sizeof(meta_bitmap));
        return 0;
    }

    // Copy tile types
    memcpy(pTileMap->TileTypes.Data, 
           (pLoadedDataStart + pHeader->TileTypesOffset), 
           GetByteCountForTypedArray(meta_bitmap, pHeader->TileTypesArraySize));

    // Copy tile values
    size_t TotalTiles = pHeader->TileMapDimensions.X * pHeader->TileMapDimensions.Y;
    memcpy(pTileMap->pTileValues, 
           pLoadedDataStart + pHeader->TileValuesOffset, 
           GetByteCountForTypedArray(s32, TotalTiles));

    LoadTileBitmapsDir(pTileMap, pTransArena);
    // 

    return 0;
}

