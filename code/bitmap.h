#pragma once
#include "tufty.h"

static void
WriteFacingBitmapsDirPathToBuffer(player *pPlayer, facing_bitmaps *pFacingBitmaps, char *Buffer)
{
    // Subtract address of start of array containing all the facing bitmaps from the 
    //      address of this particular facing bitmaps array to determine which
    //      facing it is. e.g., East is the first element in the array, so calling
    //      this with the east facing array will produce a FacingIdx of 0, which
    //      will select "east" in the char *Facings array below
    size_t FacingIdx = (size_t)pFacingBitmaps - (size_t)pPlayer->FacingBitmaps;

    char *Facings[] = {"east", "north", "west", "south"};
    snprintf(Buffer, gNullStringLen, "player/%s", Facings[FacingIdx]);
}

static void
SetHeldBitmapToNil(cursor_state *pCursorState)
{
    // As a default, the cursor holds the nil bitmap of the east facing bitmaps array
    pCursorState->HeldFacingIdx = 0;
    pCursorState->HeldSlot = 0;
}

static arr_meta_bitmap *
GetPlayerArrMetaBitmapPtr(player *pPlayer, int FacingIdx)
{
    arr_meta_bitmap *pResult = nullptr;
    if (FacingIdx >= 0 && FacingIdx < 4) {
        pResult = &pPlayer->FacingBitmaps[FacingIdx].MetaBitmaps;
    }
    return pResult;
}

static void
XorSwapU8(u8 *A, u8 *B)
{
    assert(A != B);
    *A ^= *B;
    *B ^= *A;
    *A ^= *B;
}
static void
XorSwapU32(u32 *A, u32 *B)
{
    assert(A != B);
    *A ^= *B;
    *B ^= *A;
    *A ^= *B;
}

static void
ActuallyLoadBitmap(meta_bitmap *pIt)
{
    assert(pIt->IsPresent());
    fpReadFileInto(pIt->FilePath, (u32)pIt->Bitmap.Buffer.Size, pIt->Bitmap.Buffer.Data);
    bitmap *pBmp = &pIt->Bitmap;
    ParseBitmapHeader_(pBmp);
    for (int Y = 0; Y < (int)((f32)pBmp->Height * 0.5f); ++Y) {
        for (int X = 0; X < (int)pBmp->Width; ++X) {
            u32 *Higher = (u32 *)(pBmp->Pixels + Y * pBmp->Pitch + X * BPP);
            u32 *Lower = (u32 *)(pBmp->Pixels + ((pBmp->Height - 1) * pBmp->Pitch - (Y * pBmp->Pitch)) + X * BPP);
            XorSwapU32(Higher, Lower);
        }
    }
    pIt->ReloadState.LastWriteTime = fpGetFileWriteTime(pIt->FilePath);
}

static reload_state
GetUpdatedReloadState(u64 const CheckOsWriteTime, const reload_state ReloadState)
{
    reload_state Result = ReloadState;
    if (ReloadState.WaitState == NOTHING) {
        if (CheckOsWriteTime && CheckOsWriteTime != ReloadState.LastWriteTime) {
            Result.WaitState = WAITING;
            Result.WaitedFrames = 0;
        }
    }
    else if (ReloadState.WaitState == WAITING) {
        ++Result.WaitedFrames;
        if (Result.WaitedFrames >= 3) {
            Result.WaitState = READY_TO_RELOAD;
        }
    }
    else if (ReloadState.WaitState == READY_TO_RELOAD) {
        if (CheckOsWriteTime && CheckOsWriteTime == ReloadState.LastWriteTime) {
            Result.WaitState = RELOADED;
        }
    }
    else {
        assert(ReloadState.WaitState == RELOADED);
        Result.WaitState = NOTHING;
    }
    return Result;
}


static void
ReloadBitmapIfChanged(arr_meta_bitmap *pMetaBitmaps, int Slot)
{
    meta_bitmap *pIt = pMetaBitmaps->Get(Slot);
    if (!pMetaBitmaps->IsNilBitmap(pIt) && pIt->IsPresent()) {
        u64 OsWriteTime = fpGetFileWriteTime(pIt->FilePath);
        pIt->ReloadState = GetUpdatedReloadState(OsWriteTime, pIt->ReloadState);
        if (pIt->ReloadState.WaitState == READY_TO_RELOAD) {
            size_t NewBitmapSize = fpGetFileSize(pIt->FilePath);
            bitmap *pItsBitmap = &pIt->Bitmap;
            if (NewBitmapSize != pItsBitmap->Buffer.Size) {
                pItsBitmap->Buffer.Data = PushArray(&pMetaBitmaps->PixelsArena, u8, NewBitmapSize);
                pItsBitmap->Buffer.Size = NewBitmapSize;
            }
            ActuallyLoadBitmap(pIt);
        }
    }
}

static found_filepath *
MakeOsFilePathsList(arena *pTransArena, buffer OsFileNames, int NumFilesFound, char *DirName)
{
    // difference between "filenames", which are relative to the dir we passed to the OS, and "filepath",
    //      which is the path we constructed by appending the filename the OS gave us onto the end of a path,
    //      e.g., "tiles/flower.bmp": tiles is the dirname, flower is the filename, tiles/flower.bmp is a filepath

    found_filepath *pFoundFilePaths = PushArray(pTransArena, found_filepath, (size_t)NumFilesFound);
    char *pOsFileNamesCursor = (char *)OsFileNames.Data;
    found_filepath *pFoundFilePathsCursor = pFoundFilePaths;
    for (int NthOsFileName = 0;
         NthOsFileName < NumFilesFound;
         ++NthOsFileName)
    {
        snprintf(pFoundFilePathsCursor->FilePath, gNullStringLen, "%s/%s", DirName, pOsFileNamesCursor);
        ++pFoundFilePathsCursor;
        size_t FoundFileNameLen = strlen(pOsFileNamesCursor);
        ++FoundFileNameLen; // null terminator
        pOsFileNamesCursor += FoundFileNameLen;
    }

    return pFoundFilePaths;
}

static void
UpdateBitmapList(meta_bitmap *pMetaBitmapsList, 
                 int BitmapArrayLen, found_filepath *pOsFilePaths,
                 int NumOsFilePaths)
{
    // This function compares the filepaths we have in memory with the new filepaths 
    //      passed back by the OS (hereafter "OsFilePaths"). Any OsFilePaths
    //      that are already in memory are marked LoadedYet = true. Any
    //      that aren't in memory yet are appended on to the end of the list.
    int NumLoaded = 0;
    for (int Slot = 1;
         Slot <= BitmapArrayLen; // The full len of the array we allocate to store bitmaps, e.g.,
                                 //      10 in the case of player facing bitmaps, or
                                 //      200 in the case of tile bitmaps
         ++Slot)
    {
        meta_bitmap *It = pMetaBitmapsList + Slot;
        if (strlen(It->FilePath) > 0) 
        {
            for (int NthFoundFilePath = 0;
                 NthFoundFilePath < NumOsFilePaths;
                 ++NthFoundFilePath)
            {
                found_filepath *pCompareWith = pOsFilePaths + NthFoundFilePath;
                if (strncmp(It->FilePath, pCompareWith->FilePath, gNullStringLen) == 0)
                {
                    pCompareWith->LoadedYet = true;
                    break;
                }
            }
        }
    }

    for (int NthFoundFilePath = 0;
         NthFoundFilePath < NumOsFilePaths;
         ++NthFoundFilePath)
    {
        found_filepath *pCheckIfLoaded = pOsFilePaths + NthFoundFilePath;
        if (pCheckIfLoaded->LoadedYet == false) // If an OsFilePath
        {
            for (int Slot = 1;
                 Slot <= BitmapArrayLen;
                 ++Slot)
            {
                meta_bitmap *pThisMetaBitmap = pMetaBitmapsList + Slot;
                if (strlen(pThisMetaBitmap->FilePath) == 0)
                {
                    size_t FilePathLen = strlen(pCheckIfLoaded->FilePath);
                    // FilePathLen+1 below because of null terminator
                    snprintf(pThisMetaBitmap->FilePath, FilePathLen+1, "%s", pCheckIfLoaded->FilePath);
                    pCheckIfLoaded->LoadedYet = true;
                    break;
                }
            }
        }
    }
}

static void
LoadTileBitmapsDir(tile_map *pTileMap, arena *pTransArena)
{
    // Always update the last write time immediately so we don't keep trying
    //      every frame in the case that we encounter a failure condition below
    //      (too many tiles in the dir or zero tiles in the dir)
    pTileMap->ReloadState.LastWriteTime = fpGetDirWriteTime("tiles");

    arr_meta_bitmap *pTileTypes = &pTileMap->TileTypes;
    ResetArena(&pTileTypes->PixelsArena);

    buffer OsFileNames;
    OsFileNames.Size = pTileTypes->Capacity * gNullStringLen;
    OsFileNames.Data = PushArray(pTransArena, u8, OsFileNames.Size);
    int NumFilesFound = 0;
    fpGetListOfDirContents(&OsFileNames, "tiles", &NumFilesFound);

    if (NumFilesFound >= pTileTypes->Capacity) {
        Report("Number of files in tiles directory (%d) exceeds maximum capacity (%d). "
               "Remove some files from the directory and try again.", NumFilesFound, pTileTypes->Capacity-1);
        return;
    }
    if (NumFilesFound == 0) {
        // We don't want to notify here; any time there are no tiles in the directory,
        //      it's likely they were all removed intentionally.
        return;
    }

    // Ensure zeroth slot is always empty
    pTileTypes->SetEmpty(0);

    // Clear bitmap structs in tile types array
    pTileTypes->ClearButLeaveFilePaths();

    found_filepath *pOsFilePaths = MakeOsFilePathsList(pTransArena, OsFileNames, NumFilesFound, "tiles");
    pTileTypes->UpdateBitmapList(pOsFilePaths, NumFilesFound);

    for (int Slot = 0; Slot < pTileTypes->Capacity; ++Slot) {
        meta_bitmap *pIt = pTileTypes->Get(Slot);
        if (pIt->IsPresent()) {
            ActuallyLoadBitmap(pIt);
        }
    }

}

static void
ScaleAndBlitBitmap(bitmap *pDestBitmap, v2f Min, v2f Max, bitmap *pSrcBitmap)
{
    if (pSrcBitmap->Pixels == nullptr)
    {
        pSrcBitmap = &gpBagel->Bitmap;
    }
    f32 XCoef = (f32)pSrcBitmap->Width / (Max.X - Min.X);
    f32 YCoef = (f32)pSrcBitmap->Height / (Max.Y - Min.Y);

    s32 DestMinY = RoundF32ToS32(Min.Y);
    s32 DestMaxY = RoundF32ToS32(Max.Y);
    s32 DestMinX = RoundF32ToS32(Min.X);
    s32 DestMaxX = RoundF32ToS32(Max.X);

    s32 SampledDestMinY = DestMinY;
    s32 SampledDestMaxY = DestMaxY;
    s32 SampledDestMinX = DestMinX;
    s32 SampledDestMaxX = DestMaxX;

    if (DestMinY < 0)
    {
        SampledDestMinY = 0;
    }
    if (DestMinX < 0)
    {
        SampledDestMinX = 0;
    }
    if (DestMaxY > pDestBitmap->Height)
    {
        SampledDestMaxY = pDestBitmap->Height;
    }
    if (DestMaxX > pDestBitmap->Width)
    {
        SampledDestMaxX = pDestBitmap->Width;
    }

    // Pixels are always 32 bits wide, memory order BB GG RR XX
    u8 *DestRow = (u8 *)pDestBitmap->Pixels + SampledDestMinY * pDestBitmap->Pitch + SampledDestMinX * BPP;
    for (int Y = SampledDestMinY; Y < SampledDestMaxY; ++Y)
    {
        s32 SrcRow = FloorF32ToS32(YCoef*((f32)(Y-DestMinY)+0.5f));
        u8 *DestPixel = DestRow;
        for (int X = SampledDestMinX; X < SampledDestMaxX; ++X)
        {
            s32 SrcCol = FloorF32ToS32(XCoef*((f32)(X-DestMinX)+0.5f));
            u8 *SrcPixel = pSrcBitmap->Pixels + SrcRow * pSrcBitmap->Pitch + SrcCol * BPP;

            // Get the alpha value
            f32 Alpha = ((f32)SrcPixel[3]) / 255.0f;

            //Blue
            DestPixel[0] = (u8)LerpS32(DestPixel[0], SrcPixel[0], Alpha);

            // Green
            DestPixel[1] = (u8)LerpS32(DestPixel[1], SrcPixel[1], Alpha);

            // Red
            DestPixel[2] = (u8)LerpS32(DestPixel[2], SrcPixel[2], Alpha);

            DestPixel += sizeof(u32);   
        }
        DestRow += pDestBitmap->Pitch;
    }
}

static void
ScaleAndBlitCel(bitmap *pDestBitmap, v2f Min, v2f Max, bitmap *pSrcBitmap)
{
    if (pSrcBitmap->Pixels == nullptr)
    {
        pSrcBitmap = &gpBagel->Bitmap;
    }
    f32 XCoef = (f32)pSrcBitmap->Width / (Max.X - Min.X);
    f32 YCoef = (f32)pSrcBitmap->Height / (Max.Y - Min.Y);

    s32 DestMinY = RoundF32ToS32(Min.Y);
    s32 DestMaxY = RoundF32ToS32(Max.Y);
    s32 DestMinX = RoundF32ToS32(Min.X);
    s32 DestMaxX = RoundF32ToS32(Max.X);

    s32 SampledDestMinY = DestMinY;
    s32 SampledDestMaxY = DestMaxY;
    s32 SampledDestMinX = DestMinX;
    s32 SampledDestMaxX = DestMaxX;

    if (DestMinY < 0)
    {
        SampledDestMinY = 0;
    }
    if (DestMinX < 0)
    {
        SampledDestMinX = 0;
    }
    if (DestMaxY > pDestBitmap->Height)
    {
        SampledDestMaxY = pDestBitmap->Height;
    }
    if (DestMaxX > pDestBitmap->Width)
    {
        SampledDestMaxX = pDestBitmap->Width;
    }

    // Pixels are always 32 bits wide, memory order BB GG RR XX
    u8 *pDestRow = pDestBitmap->Pixels + SampledDestMinY * pDestBitmap->Pitch + SampledDestMinX * BPP;
    for (int Y = SampledDestMinY; Y < SampledDestMaxY; ++Y)
    {
        s32 SrcRow = FloorF32ToS32(YCoef*((f32)(Y-DestMinY)+0.5f));
        u8 *pDestPixel = pDestRow;
        for (int X = SampledDestMinX; X < SampledDestMaxX; ++X)
        {
            s32 SrcCol = FloorF32ToS32(XCoef*((f32)(X-DestMinX)+0.5f));
            u8 *SrcPixel = pSrcBitmap->Pixels + SrcRow * pSrcBitmap->Pitch + SrcCol * BPP;

            // Get the alpha value
            f32 Alpha = ((f32)SrcPixel[3]) / 255.0f;

            //Blue
            pDestPixel[0] = (u8)LerpS32(pDestPixel[0], SrcPixel[0], Alpha);

            // Green
            pDestPixel[1] = (u8)LerpS32(pDestPixel[1], SrcPixel[1], Alpha);

            // Red
            pDestPixel[2] = (u8)LerpS32(pDestPixel[2], SrcPixel[2], Alpha);

            pDestPixel += sizeof(u32);   
        }
        pDestRow += pDestBitmap->Pitch;
    }
}
static void
DrawHeldTile(bitmap *pDestBitmap, bitmap *pSrcBitmap)
{
    v2f Min = gMousePx + v2f{20.0f, 20.0f};
    v2f Max = Min + v2f{30.0f, 30.0f};
    ScaleAndBlitBitmap(pDestBitmap, Min, Max, pSrcBitmap);
}

static int
CountBitmaps(meta_bitmap *pMetaBitmapsList, size_t ListLen)
{
    int Count = 0;
    for (int Slot = 1;
         Slot <= ListLen;
         ++Slot)
    {
        if (strlen(pMetaBitmapsList[Slot].FilePath) > 0)
        {
            ++Count;
        }
    }
    return Count;
}

static void
ChangeHeldPlayerMetaBitmap(player *pPlayer, cursor_state *pCursorState,
                           int NewFacingIdx, int NewSlot)
{
    if (NewFacingIdx >= 0 && NewFacingIdx < 4) {
        // TODO: static analyzer flags us not using pNewFacingBitmaps, but since player
        //      editor is not working right now, cannot check to see if it's ok to remove this.
        // arr_meta_bitmap *pNewFacingBitmaps = &pPlayer->FacingBitmaps[NewFacingIdx].MetaBitmaps;
        pCursorState->HeldFacingIdx = NewFacingIdx;
        pCursorState->HeldSlot = NewSlot;
    }
}

static void
ChangeHeldTileType(cursor_state *pCursorState, int NewSlot)
{
    pCursorState->HeldSlot = NewSlot;
}

static meta_bitmap *
GetPlayerMetaBitmapPointer(player *pPlayer, int FacingIdx, int Slot) 
{
    meta_bitmap *pResult;
    if (FacingIdx < 0 || FacingIdx >= 4) {
        pResult = &pPlayer->FacingBitmaps[0].MetaBitmaps.Data[0];
    }
    else {
        pResult = pPlayer->FacingBitmaps[FacingIdx].MetaBitmaps.Get(Slot);
    }
    return pResult;
}

static b32
IsBitmapPresent(bitmap *pBitmap)
{
    if (pBitmap->Pixels != nullptr) {
         return true;
    }
    else {
        return false;
    }
}
