#define _CRT_SECURE_NO_DEPRECATE

#include "tufty.h"
#define PROFILE_ANCHORS_BASE 2048
#define PROFILE_ANCHORS_LIMIT MAX_ANCHORS
#define PROFILER 1
#include "prof.h"

#define MAX_ZOOM_STEPS_FROM_ZERO 2

// DEBUG_PLATFORM_GET_FILE_SIZE(name) u32 name(char *Filename)
// DEBUG_PLATFORM_FREE_FILE_MEMORY(name) void name(void *Memory)
// DEBUG_PLATFORM_READ_ENTIRE_FILE(name) debug_read_file_result name(char *Filename)
// DEBUG_PLATFORM_WRITE_ENTIRE_FILE(name) b32 name(char *Filename, u33 MemorySize, void *Memory)
// DEBUG_PLATFORM_GET_FILE_WRITE_TIME(name) u64 name(char *Filename)
// DEBUG_PLATFORM_GET_DIR_WRITE_TIME(name) u64 name(char *SubDirName)
// DEBUG_PLATFORM_GET_LIST_OF_DIR_CONTENTS(name) void name(buffer *GamePackedFilenames, char *SubDirName, int *NumFilesFound)
//
// returns either the number of bytes read, or 0 if the file was missing, too big, or locked
// DEBUG_PLATFORM_READ_FILE_INTO(name) u32 name(char *Filename, u32 DestSize, void *Dest)
//
// IsSave = true if saving, false if loading
// #define DEBUG_PLATFORM_GET_FILE_PATH_FROM_DIALOG(name) int name(char *Dest, int DestSize, b32 IsSave)
//

// static facing_animation gWestAnimations;

// u64 static gFrameCounter;

static void
GameOutputSound(game_sound_output_buffer *SoundBuffer, int ToneHz)
{
    s16 ToneVolume = 3000;
    // NOTE(aaron): Dead code(?):
        // int WavePeriod = SoundBuffer->SamplesPerSecond/ToneHz;

    s16 *SampleOut = SoundBuffer->Samples;
    for (int SampleIdx = 0;
        SampleIdx < SoundBuffer->SampleCount;
        ++SampleIdx)
    {
#if 0
        f32 SineValue = sinf(GameState->tSine);
        s16 SampleValue = (s16)SineVavlue * ToneVolume;
#else
        s16 SampleValue = 0;

        // To test with square wave:
        // s16 SampleValue = ((SampleIdx / (WavePeriod/2)) %2) ? ToneVolume : -ToneVolume;
#endif
        *SampleOut++ = SampleValue;
        *SampleOut++ = SampleValue;
#if 0
        GameState->tSine += 2.0f*Pi32*1.0f/(f32)WavePeriod;

        if (GameState->tSine > 2.0f*Pi32)
        {
            GameState->tSine -= 2.0f*Pi32;
        }
#endif
    }
}

static b32
IsPlayerTryingToMove(void)
{
    b32 Result = (gpKeyboardController->MoveLeft.EndedDown ||
                  gpKeyboardController->MoveUp.EndedDown ||
                  gpKeyboardController->MoveRight.EndedDown ||
                  gpKeyboardController->MoveDown.EndedDown);
    return Result;
}

static b32
ShouldAllowPlayerMove(v2 Player)
{
    if (Player.X < 0 || Player.X >= gMetersInWorldX || 
        Player.Y < 0 || Player.Y >= gMetersInWorldY) {
            return false;
    }
    else {
        return true;
    }
}

// static f32 
// MetersToTileSpace(f32 Meters)
// {
//     f32 Result = Meters / gBaseTileSideM;
//     return Result;
// }
//
static bitmap
MakeEmptyBitmap(s32 Width, s32 Height, arena *pArena)
{
    bitmap Result = {};
    Result.Pixels = PushArray(pArena, u8, Width * Height * BPP);
    Result.Height = Height;
    Result.Width = Width;
    Result.BytesPerPixel = BPP;
    Result.Pitch = Width * BPP;
    return Result;
}

static f32
GetTileSideForZoomLevel_Px(s32 ZoomLevel)
{
    assert(-2 <= ZoomLevel && 2 >= ZoomLevel);
    f32 Result = (f32)(16 << (ZoomLevel + 2));
    return Result;
}

enum start_pos
{
    START_EAST,
    START_NORTH_EAST,
    START_NORTH,
    START_NORTH_WEST,
    START_WEST,
    START_SOUTH_WEST,
    START_SOUTH,
    START_SOUTH_EAST,
    START_CENTER,
    START_RANDOM,
};

static v2
GetStartPos(start_pos StartPos)
{
    v2 Result = {};

    f32 Edge_X = gMetersInWorldX;
    f32 Edge_Y = gMetersInWorldY;
    f32 Center_X = gMetersInWorldX * 0.5f;
    f32 Center_Y = gMetersInWorldY * 0.5f;
    f32 EdgeOffset_X = 5.0f;
    f32 EdgeOffset_Y = 5.0f;

    switch (StartPos)
    {
        case START_EAST:
        {
            Result.X = Edge_X - EdgeOffset_X;
            Result.Y = Center_Y;
        } break;

        case START_NORTH_EAST:
        {
            Result.X = Edge_X - EdgeOffset_X;
            Result.Y = EdgeOffset_Y;
        } break;
        
        case START_NORTH:
        {
            Result.X = Center_X;
            Result.Y = EdgeOffset_Y;
        } break;

        case START_NORTH_WEST:
        {
            Result.X = EdgeOffset_X;
            Result.Y = EdgeOffset_Y;
        } break;

        case START_WEST:
        {
            Result.X = EdgeOffset_X;
            Result.Y = Center_Y;
        } break;

        case START_SOUTH_WEST:
        {
            Result.X = EdgeOffset_X;
            Result.Y = Edge_Y - EdgeOffset_Y;
        } break;

        case START_SOUTH:
        {
            Result.X = Center_X;
            Result.Y = Edge_Y - EdgeOffset_Y;
        } break;

        case START_SOUTH_EAST:
        {
            Result.X = Edge_X - EdgeOffset_X;
            Result.Y = Edge_Y - EdgeOffset_Y;
        } break;

        case START_CENTER:
        {
            Result.X = gMetersInWorldX * 0.5f;
            Result.Y = gMetersInWorldY * 0.5f;
        } break;

        default:
        {
            assert(!"Passed invalid start_pos enum");
        }
    }
    return Result;
}

static v2
ComputeCameraOffset(v2 PlayerPos_M, f32 TileSidePx)
{
    v2 Result = {};
    // Convert world position in meters to world position in pixels
    v2 CameraPosM = PlayerPos_M;
    v2 CameraPosPx = (TileSidePx / gBaseTileSideM) * CameraPosM;

    f32 CameraPxFromLeftBound = CameraPosPx.X;
    f32 PxInWorld_X = gTilesInWorldX * TileSidePx;
    f32 CameraPxFromRightBound = PxInWorld_X - CameraPxFromLeftBound;
    f32 HalfScreenPx_X = RES_X * 0.5f;
    f32 OutOfBoundsPxLeft = fmaxf(0, HalfScreenPx_X - CameraPxFromLeftBound);
    f32 OutOfBoundsPxRight = fmaxf(0, HalfScreenPx_X - CameraPxFromRightBound);
    Result.X = OutOfBoundsPxLeft - OutOfBoundsPxRight;

    f32 CameraPxFromUpBound = CameraPosPx.Y;
    f32 PxInWorld_Y = gTilesInWorldY * TileSidePx;
    f32 CameraPxFromDownBound = PxInWorld_Y - CameraPxFromUpBound;
    f32 HalfScreenPx_Y = RES_Y * 0.5f;
    f32 OutOfBoundsPxUp = fmaxf(0, HalfScreenPx_Y - CameraPxFromUpBound);
    f32 OutOfBoundsPxDown = fmaxf(0, HalfScreenPx_Y - CameraPxFromDownBound);
    Result.Y = OutOfBoundsPxUp - OutOfBoundsPxDown;

    return Result;
}

// Resolution of backbuffer or framebuffer is 1920 x 1080

// #define GAME_UPDATE_AND_RENDER(name) void name(game_memory *Memory, game_input *Input, game_offscreen_buffer *Buffer)
extern "C" GAME_UPDATE_AND_RENDER(GameUpdateAndRender)
{
    game_state *pGameState = (game_state *)Memory->PermanentStorage;
    arena *pTransArena = (arena *)Memory->TransientStorage;

    // Convenience pointers
    tile_map *pTileMap = &pGameState->TileMap;
    player *pPlayer = &pGameState->Player;
    undo_state *pUndoState = &pGameState->EditorState.UndoState;

    pgSharedProfData = Memory->pgSharedProfData;
    GetFileSize = Memory->DEBUGPlatformGetFileSize;
    FreeFileMemory = Memory->DEBUGPlatformFreeFileMemory;
    ReadEntireFile = Memory->DEBUGPlatformReadEntireFile;
    WriteEntireFile = Memory->DEBUGPlatformWriteEntireFile;
    GetFileWriteTime = Memory->DEBUGPlatformGetFileWriteTime;
    GetDirWriteTime = Memory->DEBUGPlatformGetDirWriteTime;
    GetListOfDirContents = Memory->DEBUGPlatformGetListOfDirContents;
    ReadFileInto = Memory->DEBUGPlatformReadFileInto;
    GetFilepathFromDialog = Memory->DEBUGPlatformGetFilepathFromDialog;
    DebugOutput = Memory->DebugOutput;
    ReadCpuTimer = Memory->DEBUGReadCpuTimer;

    // Global input pointers
    gpKeyboardController = GetController(Input, 0);
    gpDevKeys = &Input->DevKeys;
    gpMouse = &Input->Mouse;

/************************* @Init **************************/
    if (!Memory->IsInitialized)
    {
        // Seed random number generator
        pGameState->RandomSeries = SeedRandomSeries(Input->CpuTimerReading);

// ARENAS
        // World
        arena *pWorldArena = &pGameState->WorldArena;
        InitializeArena(pWorldArena, (u8 *)Memory->PermanentStorage + sizeof(game_state), Memory->PermanentStorageSize - sizeof(game_state));
        InitSubArena(&pGameState->FailBitmapsArena, pWorldArena, Megabytes(1));

        // Tiles
        //
        // Tiles::Meta bitmaps data (e.g., filepath, reload state...)
        pTileMap->TileTypes.Data = PushArray(pWorldArena, meta_bitmap, MAX_TILE_TYPES);
        // Tiles::Bitmaps for tiles
        InitSubArena(&pTileMap->TileTypes.PixelsArena, pWorldArena, Megabytes(4));

        // Tiles::s32 values for tiles that say e.g. tile is grass, tree, etc
        // Compute bytes needed to store tile values for all the tiles in the world, rounded up to the nearest kb:
        int KbForAllTileValuesInWorld = gTilesInWorldNumBytes / Kilobytes(1);
        ++KbForAllTileValuesInWorld;

        InitSubArena(&pGameState->TileMap.TileValuesArena, pWorldArena, Kilobytes(KbForAllTileValuesInWorld));

        // Undo state
        InitSubArena(&pGameState->EditorState.UndoState.UndoStepsArena, pWorldArena, Kilobytes(KbForAllTileValuesInWorld) * MAX_UNDO_STEPS);
        InitSubArena(&pGameState->EditorState.UndoState.SingleFrameUndoArena, pWorldArena, Kilobytes(KbForAllTileValuesInWorld) * 2);

        // Player animations
        InitSubArena(&pPlayer->AnimationsArena, pWorldArena, Megabytes(1));

        // Transient memory
        InitializeArena(pTransArena, (u8 *)Memory->TransientStorage + sizeof(arena), Memory->TransientStorageSize - sizeof(arena));
        
// TILE DATA STRUCTS
        // TileMap dimensions
        pTileMap->TileSideInPixels = gBaseTileSidePx;
        pTileMap->TileSideInMeters = gBaseTileSideM;

        // Tile types, i.e., the tiles that populate the tiles menu in the editor
        arr_meta_bitmap *pTileTypes = &pTileMap->TileTypes;
        pTileTypes->Len = MAX_TILE_TYPES+1;
        pTileTypes->NextEmptySlot = 1;
        pTileMap->ReloadState.WaitState = READY_TO_RELOAD;
        LoadTileBitmapsDir(pTileMap, pTransArena);

        // Tile values, i.e., the int array that says what type of tile each tile in the world is
        pTileMap->TileValues = PushArray(&pTileMap->TileValuesArena, s32, gTotalTilesInWorld);

        // Randomly assign tile values as test; tiles have 1/3 chance of being a tile
        for (int NthTile = 0; NthTile < gTotalTilesInWorld; ++NthTile) {
            if (RandomF64InRange(&pGameState->RandomSeries, 0.0, 1.0) <= 0.33f) {
                pTileMap->TileValues[NthTile] = 
                    RandomS32InRange(&pGameState->RandomSeries, 1, 
                                     CountBitmaps(pTileMap->TileTypes.Data, pTileMap->TileTypes.Len));
            }
        }

// UNDO
        pUndoState->UndoStepsArr[0] = PushNewUndoStep(&pUndoState->UndoStepsArena);

// PLAYER
        for (int Facing = 0; Facing < 4; ++Facing) {
            pPlayer->FacingAnimationArray[Facing].pContainingArena = &pPlayer->AnimationsArena;
        }
        LoadAnimation(&pPlayer->FacingAnimationArray[EAST], "64x64faceright_walking.aseprite");
        LoadAnimation(&pPlayer->FacingAnimationArray[NORTH], "64x64behindview_walking.aseprite");
        LoadAnimation(&pPlayer->FacingAnimationArray[WEST], "64x64faceleft_walking.aseprite");
        LoadAnimation(&pPlayer->FacingAnimationArray[SOUTH], "64x64frontview_walking.aseprite");

        pPlayer->IsFacing = WEST;
        ResetAnimationStateCelParams(&pPlayer->AnimationState);
        animation *pDefaultAnimation = GetAnimation(&pPlayer->FacingAnimationArray[pPlayer->IsFacing], 1);
        assert(IsAnimationSlotEmpty(pDefaultAnimation) == false);
        pPlayer->AnimationState.CurrAnimationIdx = 1;

// BAGEL
        // TODO(AARON): Fix crash when hot reloading tufty.cpp when bagel is on screen
        char *BagelFilepath = "bagel1.bmp";
        pGameState->pBagel = PushStruct(&pGameState->FailBitmapsArena, meta_bitmap);
        snprintf(pGameState->pBagel->Filepath, sizeof(pGameState->pBagel->Filepath), "%s", BagelFilepath);
        mem_idx BagelSize = GetFileSize(pGameState->pBagel->Filepath);
        if (BagelSize) {
            pGameState->pBagel->Bitmap.Buffer.Size = BagelSize;
            pGameState->pBagel->Bitmap.Buffer.Data = PushArray(&pGameState->FailBitmapsArena, u8, BagelSize);
        }
        ActuallyLoadBitmap(pGameState->pBagel);

        // @StartPos
        pPlayer->Pos = GetStartPos(START_SOUTH_EAST);
        
        Memory->IsInitialized = true;
    }
    
 /************************* @Main **************************/

    // Reset the transient arena
    pTransArena->Used = 0;
    pPlayer->OldFacing = pPlayer->IsFacing;
    pPlayer->TryingToMove = IsPlayerTryingToMove();
    gpBagel = pGameState->pBagel;
    
    // Bitmap reloading notes:
    //      We have the following objectives:
    //          1. Be able to immediately add bitmaps to the game
    //          2. Be able to immediately remove bitmaps from the game
    //          3. Be able to make a change to a bitmap and have that change appear immediately in the game.
    //
    //      In each case, the simplest way to avoid bugs that result from trying to read a file while
    //          it's still being updated by the OS is to simply wait a few (we wait 3) frames after a change has been detected.
    //          Therefore, we store the write times for dirs and files of interest locally, and, once per frame,
    //          we compare these with the OS's write times (in GetUpdatedReloadState). If the times match, no update has been made.
    //          If the times differ, we store the new time and set a ReadyToReload variable to true.
    //          Then we reload after three frames have elapsed.
    u64 CheckTilesUpdateTime = GetDirWriteTime("tiles");
    pTileMap->ReloadState = GetUpdatedReloadState(CheckTilesUpdateTime, pTileMap->ReloadState);
    if (pTileMap->ReloadState.WaitState == READY_TO_RELOAD) {
        LoadTileBitmapsDir(pTileMap, pTransArena);
    }
    else {
        // If we're not planning to reload all bitmaps on the next frame, check each bitmap
        //      individually to see if that bitmap has been updated.
        arr_meta_bitmap *pTileTypes = &pTileMap->TileTypes;
        for (int Slot = 0; Slot < pTileTypes->Len; ++Slot) {
            ReloadBitmapIfChanged(pTileTypes, Slot);
        }
    }

 /************************* @Controller **************************/
    for (int ControllerIdx = 0;
        ControllerIdx < ArrayCount(Input->Controllers);
        ++ControllerIdx)
    {
        game_controller_input *pController = GetController(Input, ControllerIdx);
        if (pController->IsAnalog) {

        }
        else {
            v2 Acceleration = {};
            if (pController->MoveRight.EndedDown) {
                Acceleration.X += 1.0f;
                pPlayer->IsFacing = EAST;
            }
            if (pController->MoveUp.EndedDown) {
                Acceleration.Y -= 1.0f;
                pPlayer->IsFacing = NORTH;
            }
            if (pController->MoveLeft.EndedDown) {
                Acceleration.X -= 1.0f;
                pPlayer->IsFacing = WEST;
            }
            if (pController->MoveDown.EndedDown && !Input->DevKeys.Ctrl.EndedDown) {
                Acceleration.Y += 1.0f;
                pPlayer->IsFacing = SOUTH;
            }
            if (pController->ZoomIn.EndedDown && 
                pController->ZoomIn.HalfTransitionCount == 1 && 
                pGameState->ZoomLevel > (-1 * MAX_ZOOM_STEPS_FROM_ZERO)) {
                    pGameState->ZoomLevel -= 1;
            }
            if (pController->ZoomOut.EndedDown && 
                pController->ZoomOut.HalfTransitionCount == 1 && 
                pGameState->ZoomLevel < MAX_ZOOM_STEPS_FROM_ZERO) {
                    pGameState->ZoomLevel += 1;
            }
            if (pGameState->EditorState.WhichEditor == NO_EDITOR) {
                if ((Acceleration.X != 0) && (Acceleration.Y != 0)) {
                    Acceleration *= 0.707106781187f;
                }

                f32 PlayerSpeed = 30.0f;
                if (pController->Back.EndedDown) {
                    PlayerSpeed = 100.0f;
                }
                Acceleration *= PlayerSpeed;
                Acceleration += -3.0f * pPlayer->Velo;
                v2 TestPlayer = pPlayer->Pos + 
                                (0.5f * Acceleration * Square(Input->dtForFrame) +
                                pPlayer->Velo * Input->dtForFrame);
                if (ShouldAllowPlayerMove(TestPlayer)) {
                    pPlayer->Pos = TestPlayer;
                }
                pPlayer->Velo += Acceleration * Input->dtForFrame;
            }
        }
    }

    if (gpDevKeys->F1.EndedDown && gpDevKeys->F1.HalfTransitionCount == 1)
    {
        // Zero cursor state before changing editor
        InitializeCursorState(&pGameState->EditorState.CursorState);
        if (pGameState->EditorState.WhichEditor == TILE)
        {
            pGameState->EditorState.WhichEditor = NO_EDITOR;
        }
        else
        {
            pGameState->EditorState.WhichEditor = TILE;
        }
    }
    if (gpDevKeys->F6.EndedDown && gpDevKeys->F6.HalfTransitionCount == 1)
    {
        InitializeCursorState(&pGameState->EditorState.CursorState);
        if (pGameState->EditorState.WhichEditor == PLAYER)
        {
            pGameState->EditorState.WhichEditor = NO_EDITOR;
        }
        else
        {
            pGameState->EditorState.WhichEditor = PLAYER;
        }
    }

/************************* @Render **************************/

    bitmap WrappedOsFramebuf = {};
    WrappedOsFramebuf.Width = OsFramebuf->Width;
    WrappedOsFramebuf.Height = OsFramebuf->Height;
    WrappedOsFramebuf.Pitch = OsFramebuf->Pitch;
    WrappedOsFramebuf.BytesPerPixel = BPP;
    WrappedOsFramebuf.Pixels = (u8 *)OsFramebuf->Memory;

    // Underlayer
    DrawSimpleRect_(&WrappedOsFramebuf, v2{0, 0}, v2{(f32)WrappedOsFramebuf.Width, (f32)WrappedOsFramebuf.Height}, 0.5f, 0.55f, 0.6f);

    f32 TileSidePx = GetTileSideForZoomLevel_Px(pGameState->ZoomLevel);
    
    // Clamp camera
    v2 CameraPosInWorldPx = (TileSidePx / gBaseTileSideM) * pPlayer->Pos;
    v2 OffsetCameraWorldPxBy = ComputeCameraOffset(pPlayer->Pos, TileSidePx);
    CameraPosInWorldPx += OffsetCameraWorldPxBy;

    // Convert camera coords from world pixel space to tile space
    f32 TilesToDrawXFloat = RES_X / TileSidePx;
    f32 TilesToDrawYFloat = RES_Y / TileSidePx;

    f32 CameraTileX = CameraPosInWorldPx.X / TileSidePx;
    f32 LeftmostTileFloat = CameraTileX - (TilesToDrawXFloat * 0.5f);
    s32 LeftmostTile = floorf(LeftmostTileFloat);
    f32 OffsetInLeftmostTile = LeftmostTileFloat - LeftmostTile;
    f32 OffsetInLeftmostTile_Px = OffsetInLeftmostTile * TileSidePx;
    f32 DrawOffsetX = RoundF32ToS32(OffsetInLeftmostTile_Px);
    f32 MinusDrawOffsetX = -DrawOffsetX;

    f32 CameraTileY = CameraPosInWorldPx.Y / TileSidePx;
    f32 UpmostTileFloat = CameraTileY - (TilesToDrawYFloat * 0.5f);
    s32 UpmostTile = floorf(UpmostTileFloat);
    f32 OffsetInUpmostTile = UpmostTileFloat - UpmostTile;
    f32 OffsetInUpmostTile_Px = OffsetInUpmostTile * TileSidePx;
    f32 DrawOffsetY = RoundF32ToS32(OffsetInUpmostTile_Px);
    f32 MinusDrawOffsetY = -DrawOffsetY;

    s32 TilesToDrawX = (s32)ceilf(TilesToDrawXFloat + OffsetInLeftmostTile);
    s32 TilesToDrawY = (s32)ceilf(TilesToDrawYFloat + OffsetInUpmostTile);

    for (int Y = 0; Y <= TilesToDrawY; ++Y) {
        s32 YTileCoord = UpmostTile + Y;
        for (int X = 0; X <= TilesToDrawX; ++X) {
            s32 XTileCoord = LeftmostTile + X;
            v2 TileCoords = {(f32)XTileCoord, (f32)YTileCoord};
            int Tile1D = Get1DTileCoordFrom2DCoord(gTilesInWorldX, TileCoords);
            s32 TileValue = GetTileValueFrom1DCoord(pTileMap->TileValues, Tile1D);
            if (TileValue > 0) {
                f32 DestXMin = (f32)MinusDrawOffsetX + X * TileSidePx;
                f32 DestYMin = (f32)MinusDrawOffsetY + Y * TileSidePx;
                v2 DestMin = {DestXMin, DestYMin};
                v2 DestMax = DestMin + v2{TileSidePx, TileSidePx};
                meta_bitmap *pMetaBmp = pTileMap->TileTypes.Get(TileValue);
                bitmap *pToDraw = &pMetaBmp->Bitmap;
                ScaleAndBlitBitmap(&WrappedOsFramebuf, DestMin, DestMax, pToDraw);
            }
        }
    }

    if (pGameState->EditorState.WhichEditor == TILE)
    {
        undo_step Result = DrawTileEditor(&WrappedOsFramebuf, pGameState, pTransArena);
        UpdateTileMapAfterEditorExit(pTileMap, Result);
    }
    else if (pGameState->EditorState.WhichEditor == PLAYER)
    {
        DrawPlayerEditor(&WrappedOsFramebuf, pGameState, pTransArena);
    }
    else
    {
        // @RenderPlayer
        UpdatePlayerAnimationCel(pPlayer, Input->dtForFrame);
        bitmap *pToDraw = GetPlayerAnimationCelForThisFrame(pPlayer);

        v2 ScreenCenter = v2{RES_X * 0.5f, RES_Y * 0.5f};
        v2 PlayerMin = v2{ScreenCenter.X - OffsetCameraWorldPxBy.X - TileSidePx * 0.5f,
                            ScreenCenter.Y - OffsetCameraWorldPxBy.Y - TileSidePx};
        v2 PlayerMax = PlayerMin + v2{TileSidePx, TileSidePx};

        ScaleAndBlitCel(&WrappedOsFramebuf, PlayerMin, PlayerMax, pToDraw);
    }
    // 
    // Note MoveDown is the "S" key
    if (gpKeyboardController->MoveDown.EndedDown && gpDevKeys->Ctrl.EndedDown) {
        SaveProject(pTileMap, pPlayer, pTransArena);
    }

    // and ActionRight is the "L" key
    if (gpKeyboardController->ActionRight.EndedDown && gpDevKeys->Ctrl.EndedDown) {
        LoadProject(pPlayer, pTileMap, pTransArena);
    }

    if (gpDevKeys->F2.EndedDown && gpDevKeys->F2.HalfTransitionCount == 1) {
        pGameState->EditorState.PrintRowsCols = !pGameState->EditorState.PrintRowsCols;
    }

    DEBUGPrintFps(&WrappedOsFramebuf, Input->Fps, pTransArena);
    DEBUGPrintPlayerCoords(&WrappedOsFramebuf, pPlayer->Pos, pTransArena);
    DEBUGPrintCameraCoords(&WrappedOsFramebuf, CameraPosInWorldPx, pTransArena);
    DEBUGPrintZoomLevel(&WrappedOsFramebuf, pGameState->ZoomLevel, pTransArena);
}

extern "C" GAME_GET_SOUND_SAMPLES(GameGetSoundSamples)
{
    pgSharedProfData = Memory->pgSharedProfData;
    ReadCpuTimer = Memory->DEBUGReadCpuTimer;
    GameOutputSound(SoundBuffer, 400);
}
ProfilerEndOfCompilationUnit;
