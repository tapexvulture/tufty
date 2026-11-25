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
    if (Player.X < 0 || Player.X >= METERS_IN_WORLD_X || 
        Player.Y < 0 || Player.Y >= METERS_IN_WORLD_Y) {
            return false;
    }
    else {
        return true;
    }
}

// static f32 
// MetersToTileSpace(f32 Meters)
// {
//     f32 Result = Meters / BASE_TILE_SIDE_M;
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

    f32 Edge_X = (f32)METERS_IN_WORLD_X;
    f32 Edge_Y = (f32)METERS_IN_WORLD_Y;
    f32 Center_X = (f32)METERS_IN_WORLD_X * 0.5f;
    f32 Center_Y = (f32)METERS_IN_WORLD_Y * 0.5f;
    f32 EdgeOffset_X = 23.0f;
    f32 EdgeOffset_Y = 13.0f;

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
            Result.X = METERS_IN_WORLD_X * 0.5f;
            Result.Y = METERS_IN_WORLD_Y * 0.5f;
        } break;

        default:
        {
            assert(!"Passed invalid start_pos enum");
        }
    }
    return Result;
}

static v2
ComputeCameraWorldPositionPx(v2 PlayerPos, f32 TileSidePx)
{
    f32 RawCameraX = PlayerPos.X;
    f32 XHalfScreenPx = RES_X * 0.5f;
    f32 XCameraPosInWorldPx = RawCameraX * (TileSidePx / BASE_TILE_SIDE_M);
    f32 WorldWidthPx = METERS_IN_WORLD_X * (TileSidePx / BASE_TILE_SIDE_M);
    f32 DistFromLeftWallPx = XCameraPosInWorldPx;
    f32 DistFromRightWallPx = WorldWidthPx - XCameraPosInWorldPx;
    f32 OutOfBoundsLeftPx = fmaxf(0, XHalfScreenPx - DistFromLeftWallPx);
    f32 OutOfBoundsRightPx = fmaxf(0, XHalfScreenPx - DistFromRightWallPx);
    f32 XOffsetCameraFromWallPx = OutOfBoundsLeftPx - OutOfBoundsRightPx;

    f32 RawCameraY = PlayerPos.Y;
    f32 YHalfScreenPx = RES_Y * 0.5f;
    f32 YCameraPosInWorldPx = RawCameraY * (TileSidePx / BASE_TILE_SIDE_M);
    f32 WorldHeightPx = METERS_IN_WORLD_Y * (TileSidePx / BASE_TILE_SIDE_M);
    f32 DistFromLeftWallPx = YCameraPosInWorldPx;
    f32 DistFromRightWallPx = WorldHeightPx - YCameraPosInWorldPx;
    f32 OutOfBoundsLeftPx = fmaxf(0, YHalfScreenPx - DistFromLeftWallPx);
    f32 OutOfBoundsRightPx = fmaxf(0, YHalfScreenPx - DistFromRightWallPx);
    f32 YOffsetCameraFromWallPx = OutOfBoundsLeftPx - OutOfBoundsRightPx;

    v2 Result = {XCameraPosInWorldPx + XOffsetCameraFromWallPx, YCameraPosInWorldPx + YCameraOffsetFromWallPx};
    return Result;
}

static v2
ComputePlayerOffsetFromCamera(v2 PlayerPos, f32 TileSidePx)
{
    f32 XHalfScreenPx = RES_X * 0.5f;
    f32 XPlayerPosInWorldPx = PlayerPos.X * (TileSidePx / BASE_TILE_SIDE_M);
    f32 WorldWidthPx = METERS_IN_WORLD_X * (TileSidePx / BASE_TILE_SIDE_M);
    f32 DistFromLeftWallPx = XPlayerPosInWorldPx;
    f32 DistFromRightWallPx = WorldWidthPx - XPlayerPosInWorldPx;
    f32 OutOfBoundsLeftPx = fmaxf(0, XHalfScreenPx - DistFromLeftWallPx);
    f32 OutOfBoundsRightPx = fmaxf(0, XHalfScreenPx - DistFromRightWallPx);
    f32 XPlayerOffsetFromCameraPx = OutOfBoundsRightPx - OutOfBoundsLeftPx;

    f32 YHalfScreenPx = RES_Y * 0.5f;
    f32 YPlayerPosInWorldPx = PlayerPos.Y * (TileSidePx / BASE_TILE_SIDE_M);
    f32 WorldHeightPx = METERS_IN_WORLD_Y * (TileSidePx / BASE_TILE_SIDE_M);
    f32 DistFromTopWallPx = YPlayerPosInWorldPx;
    f32 DistFromBottomWallPx = WorldHeightPx - YPlayerPosInWorldPx;
    f32 OutOfBoundsTopPx = fmaxf(0, YHalfScreenPx - DistFromTopWallPx);
    f32 OutOfBoundsBottomPx = fmaxf(0, YHalfScreenPx - DistFromBottomWallPx);
    f32 YPlayerOffsetFromCameraPx = OutOfBoundsBottomPx - OutOfBoundsTopPx;

    v2 Result = v2{XHalfScreenPx + XPlayerOffsetFromCameraPx, YHalfScreenPx + YPlayerOffsetFromCameraPx};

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
        int KbForAllTileValuesInWorld = TILES_IN_WORLD_NUM_BYTES / Kilobytes(1);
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
        pTileMap->TileSideInPixels = BASE_TILE_SIDE_PX;
        pTileMap->TileSideInMeters = BASE_TILE_SIDE_M;

        // Tile types, i.e., the tiles that populate the tiles menu in the editor
        arr_meta_bitmap *pTileTypes = &pTileMap->TileTypes;
        pTileTypes->Len = MAX_TILE_TYPES+1;
        pTileTypes->NextEmptySlot = 1;
        pTileMap->ReloadState.WaitState = READY_TO_RELOAD;
        LoadTileBitmapsDir(pTileMap, pTransArena);

        // Tile values, i.e., the int array that says what type of tile each tile in the world is
        pTileMap->TileValues = PushArray(&pTileMap->TileValuesArena, s32, TILES_IN_WORLD);

        // Randomly assign tile values as test; tiles have 1/3 chance of being a tile
        for (int NthTile = 0; NthTile < TILES_IN_WORLD; ++NthTile) {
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
        pGameState->CameraPos = pPlayer->Pos;
        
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

    f32 XTilesToDrawFloat = RES_X / TileSidePx;
    f32 XMetersToDraw = XTilesToDrawFloat * BASE_TILE_SIDE_M;
    f32 CameraOffsetLeft = -(XMetersToDraw * 0.5f);
    f32 LeftmostMeterCoordinate = Camera.X + CameraOffsetLeft;
    f32 LeftmostTileCoordinate = LeftmostMeterCoordinate / BASE_TILE_SIDE_M;
    f32 RightmostTileCoordinate = LeftmostTileCoordinate + XTilesToDrawFloat;
    if (LeftmostTileCoordinate < 0) {
        LeftmostTileCoordinate = 0;
    }
    if (RightmostTileCoordinate >= (TILES_IN_WORLD_X - 1)) {
        XTilesToDrawFloat -= (RightmostTileCoordinate - (TILES_IN_WORLD_X - 1));
    }
    s32 LeftmostTile = floorf(LeftmostTileCoordinate);
    f32 LeftmostTileOffset = LeftmostTileCoordinate - LeftmostTile;
    f32 XDrawOffsetFloat = LeftmostTileOffset * TileSidePx;
    s32 MinusXDrawOffsetInt = -1 * RoundF32ToS32(XDrawOffsetFloat);

    f32 YTilesToDrawFloat = RES_Y / TileSidePx;
    f32 YMetersToDraw = YTilesToDrawFloat * BASE_TILE_SIDE_M;
    f32 CameraOffsetUp = -(YMetersToDraw * 0.5f);
    f32 UpmostMeterCoordinate = Camera.Y + CameraOffsetUp;
    f32 UpmostTileCoordinate = UpmostMeterCoordinate / BASE_TILE_SIDE_M;
    if (UpmostTileCoordinate < 0) {
        UpmostTileCoordinate = 0;
    }
    if (UpmostTileCoordinate >= (TILES_IN_WORLD_Y - 1)) {
        UpmostTileCoordinate = (TILES_IN_WORLD_Y - 1);
    }
    s32 UpmostTile = floorf(UpmostTileCoordinate);
    f32 UpmostTileOffset = UpmostTileCoordinate - UpmostTile;
    f32 YDrawOffsetFloat = UpmostTileOffset * TileSidePx;
    s32 MinusYDrawOffsetInt = -1 * RoundF32ToS32(YDrawOffsetFloat);

    s32 YTilesToDrawInt = (s32)ceilf(YTilesToDrawFloat + YDrawOffsetFloat);
    s32 XTilesToDrawInt = (s32)ceilf(XTilesToDrawFloat + XDrawOffsetFloat);

    v2 PlayerTileCoords = v2{floorf(pPlayer->Pos.X / BASE_TILE_SIDE_M),
                             floorf(pPlayer->Pos.Y / BASE_TILE_SIDE_M)};

    

    // @RenderTiles
    for (int Y = 0; Y < YTilesToDrawInt; ++Y) {
        int YTileCoord = UpmostTile + Y;
        for (int X = 0; X < XTilesToDrawInt; ++X) {
            int XTileCoord = LeftmostTile + X;
            v2 TileCoords = {(f32)XTileCoord, (f32)YTileCoord};
            int Tile1D = Get1DTileCoordFrom2DCoord(TILES_IN_WORLD_X, TileCoords);
            s32 TileValue = GetTileValueFrom1DCoord(pTileMap->TileValues, Tile1D);
            f32 DestYMin = (f32)MinusYDrawOffsetInt + Y * TileSidePx;
            f32 DestXMin = (f32)MinusXDrawOffsetInt + X * TileSidePx;
            v2 DestMin = {DestXMin, DestYMin};
            v2 DestMax = DestMin + v2{TileSidePx, TileSidePx};
            if (TileValue > 0) {
                meta_bitmap *pMetaBmp = pTileMap->TileTypes.Get(TileValue);
                bitmap *pToDraw = &pMetaBmp->Bitmap;
                ScaleAndBlitBitmap(&WrappedOsFramebuf, DestMin, DestMax, pToDraw);
            }
            if ((s32)PlayerTileCoords.X == XTileCoord && (s32)PlayerTileCoords.Y == YTileCoord) {
                DrawSpecialRect(&WrappedOsFramebuf, DestMin, DestMax, color{1, 1, 1, 0.5f}, color{0, 0, 0, 0});
            }

            // Draw world boundaries
            f32 LineThickness = 20.0f;
            // East
            if (XTileCoord == TILES_IN_WORLD_X - 1) {
                DrawSimpleRect(&WrappedOsFramebuf, v2{DestMax.X - LineThickness, DestMin.Y}, v2{DestMax.X, DestMax.Y}, 1.0f, 1.0f, 1.0f, 1.0f);
            }
            // North
            if (YTileCoord == 0) {
                DrawSimpleRect(&WrappedOsFramebuf, v2{DestMin.X, DestMin.Y}, v2{DestMax.X + DestMin.Y + LineThickness}, 1.0f, 1.0f, 1.0f, 1.0f);
            }
            // West
            if (XTileCoord == 0) {
                DrawSimpleRect(&WrappedOsFramebuf, v2{DestMin.X, DestMin.Y}, v2{DestMin.X + LineThickness, DestMax.Y}, 1.0f, 1.0f, 1.0f, 1.0f);
            }
            // South
            if (YTileCoord == TILES_IN_WORLD_Y - 1) {
                DrawSimpleRect(&WrappedOsFramebuf, v2{DestMin.X, DestMax.Y - LineThickness}, v2{DestMax.X, DestMax.Y}, 1.0f, 1.0f, 1.0f, 1.0f);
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

        v2 PlayerOffsetFromCamera = ComputePlayerOffsetFromCamera(pPlayer->Pos, TileSidePx);

        // For now player dimensions and tile dimensions are the same size
        f32 PlayerMinX = PlayerOffsetFromCamera.X - TileSidePx * 0.5f;
        f32 PlayerMinY = PlayerOffsetFromCamera.Y - TileSidePx;

        f32 PlayerMaxX = PlayerMinX + TileSidePx;
        f32 PlayerMaxY = PlayerMinY + TileSidePx;

        v2 PlayerMin = {PlayerMinX, PlayerMinY};
        v2 PlayerMax = {PlayerMaxX, PlayerMaxY};
        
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
    DEBUGPrintCameraCoords(&WrappedOsFramebuf, pGameState->CameraPos, pTransArena);
    DEBUGPrintPlayerCoords(&WrappedOsFramebuf, pPlayer->Pos, pTransArena);
    DEBUGPrintPlayerTileCoords(&WrappedOsFramebuf, PlayerTileCoords, pTransArena);
    DEBUGPrintZoomLevel(&WrappedOsFramebuf, pGameState->ZoomLevel, pTransArena);
}

extern "C" GAME_GET_SOUND_SAMPLES(GameGetSoundSamples)
{
    pgSharedProfData = Memory->pgSharedProfData;
    ReadCpuTimer = Memory->DEBUGReadCpuTimer;
    GameOutputSound(SoundBuffer, 400);
}
ProfilerEndOfCompilationUnit;
