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

/************************* @FunctionsBegin **************************/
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
ShouldAllowPlayerMove(v2f TestPlayerPos)
{
    if (TestPlayerPos.X < 0 || TestPlayerPos.X >= gMetersInWorldX || 
        TestPlayerPos.Y < 0 || TestPlayerPos.Y >= gMetersInWorldY) {
            return false;
    }
    else {
        return true;
    }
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

static v2f
GetStartPos(start_pos StartPos)
{
    v2f Result = {};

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

static f32
ComputeRollingFpsAvg(fps_state const *pFpsState)
{
    f32 Avg = 0;
    f32 NumberOfSnaps = (f32)ArrayCount(pFpsState->FpsSnaps);
    for (int i = 0; i < NumberOfSnaps; ++i) {
        Avg += pFpsState->FpsSnaps[i] / NumberOfSnaps;
    }
    return Avg;
}

static void
PrepForNewFrame(arena *pTransArena, game_state *pGameState, game_input *pInput)
{
// Transient arena
    // Reset the transient arena
    pTransArena->Used = 0;

// global variables that we have to reset every frame 
    gpBagel = pGameState->pBagel; 
    gpKeyboardController = GetController(pInput, 0);
    gpDevKeys = &pInput->DevKeys;
    gpMouse = &pInput->Mouse;
    gMousePx = GetV2fFromV2i((v2i){pInput->Mouse.X, pInput->Mouse.Y});

// Player
    player *pPlayer = &pGameState->Player;
    // Store last frame player facing
    pPlayer->OldFacing = pPlayer->IsFacing;
    // Store bool for whether player is trying to move
    pPlayer->TryingToMove = IsPlayerTryingToMove();

// Update fps counter
    fps_state *pFpsState = &pGameState->EditorState.FpsState;
    debug_strings *pDebugStrings = &pGameState->EditorState.DebugStrings;
    // Add the new reading to the array and update the print counter
    pFpsState->FpsSnaps[pFpsState->PrintCounter] = pInput->Fps;
    ++pFpsState->PrintCounter;
    if (pFpsState->PrintCounter == ArrayCount(pFpsState->FpsSnaps)) {
        pFpsState->PrintCounter = 0;
    }
    f32 RollingAvg = ComputeRollingFpsAvg((fps_state const *)pFpsState);
    s32 FpsAvgIntForPrint = RoundF32ToS32(RollingAvg);
    int PrintBytesNeededLessNullTerm = snprintf(NULL, 0, "%d FPS", FpsAvgIntForPrint);
    pDebugStrings->FpsReadoutString.Len = PrintBytesNeededLessNullTerm;
    int PrintBytesNeeded = PrintBytesNeededLessNullTerm + 1;
    pDebugStrings->FpsReadoutString.Data = PushArray(pTransArena, char, PrintBytesNeeded);
    snprintf(pDebugStrings->FpsReadoutString.Data, PrintBytesNeeded, "%d FPS", FpsAvgIntForPrint);

// Debug strings stuff to do on every frame
    pGameState->EditorState.DebugStrings.NewFramePrep(pInput->dtForFrame);

// Update camera state
    camera_state *pCamState = &pGameState->EditorState.CameraState;
    b32 LastFrameUsedFreeCamera = (pCamState->FreeMode == true);
    if (gpDevKeys->C.EndedDown && gpDevKeys->C.HalfTransitionCount == 1) {
        pCamState->FreeMode = !pCamState->FreeMode;
        pGameState->EditorState.DebugStrings.PushNotification(1.0f, "Free cam");
    }
    gFreeCameraIsActive = (pCamState->FreeMode == true);
    if (gFreeCameraIsActive && LastFrameUsedFreeCamera == false) {
        pCamState->Velo = v2f{0, 0};
        pCamState->Pos = pPlayer->Pos;
    }
}

static v2f
ComputeAcceleration(v2f Acceleration, v2f Velo, b32 Turbo)
{
    if ((Acceleration.X != 0) && (Acceleration.Y != 0)) {
        Acceleration *= 0.707106781187f;
    }
    f32 Speed = Turbo ? 100.0f : 30.0f;
    Acceleration *= Speed;
    Acceleration += -8.0f * Velo;
    return Acceleration;
}

static v2f
ComputePosition(v2f Pos, v2f Velo, v2f Acceleration, f32 dtForFrame)
{
    v2f Result = Pos + 
                 Velo * dtForFrame + 
                 (0.5f * Acceleration * Square(dtForFrame));
    return Result;
}

static v2f
ComputeVeloUpdate(v2f Acceleration, f32 dtForFrame)
{
    v2f Result = Acceleration * dtForFrame;
    return Result;
}



/************************* @FunctionsEnd **************************/

// Resolution of backbuffer or framebuffer is 1920 x 1080

// #define GAME_UPDATE_AND_RENDER(name) void name(game_memory *Memory, game_input *pInput, game_offscreen_buffer *Buffer)
extern "C" GAME_UPDATE_AND_RENDER(GameUpdateAndRender)
{
    game_state *pGameState = (game_state *)pMemory->PermanentStorage;
    arena *pTransArena = (arena *)pMemory->TransientStorage;

    // Convenience pointers
    tilemap *pTilemap = &pGameState->Tilemap;
    player *pPlayer = &pGameState->Player;
    undo_state *pUndoState = &pGameState->EditorState.UndoState;

    pgSharedProfData = pMemory->pgSharedProfData;
    GetFileSize = pMemory->DEBUGPlatformGetFileSize;
    FreeFileMemory = pMemory->DEBUGPlatformFreeFileMemory;
    ReadEntireFile = pMemory->DEBUGPlatformReadEntireFile;
    WriteEntireFile = pMemory->DEBUGPlatformWriteEntireFile;
    GetFileWriteTime = pMemory->DEBUGPlatformGetFileWriteTime;
    GetDirWriteTime = pMemory->DEBUGPlatformGetDirWriteTime;
    GetListOfDirContents = pMemory->DEBUGPlatformGetListOfDirContents;
    ReadFileInto = pMemory->DEBUGPlatformReadFileInto;
    GetFilepathFromDialog = pMemory->DEBUGPlatformGetFilepathFromDialog;
    DebugOutput = pMemory->DebugOutput;
    ReadCpuTimer = pMemory->DEBUGReadCpuTimer;

    /************************* @InitBegin **************************/
    if (!pMemory->IsInitialized)
    {
        // Seed random number generator
        pGameState->RandomSeries = SeedRandomSeries(pInput->CpuTimerReading);

        // ARENAS
        // World
        arena *pWorldArena = &pGameState->WorldArena;
        InitializeArena(pWorldArena, (u8 *)pMemory->PermanentStorage + sizeof(game_state), pMemory->PermanentStorageSize - sizeof(game_state));
        InitSubArena(&pGameState->FailBitmapsArena, pWorldArena, Megabytes(1));

        // Tiles
        //
        // Meta bitmaps data (e.g., filepath, reload state...)
        pTilemap->TileTypes.Data = PushArray(pWorldArena, meta_bitmap, MAX_TILE_TYPES);
        // Bitmaps for tiles
        InitSubArena(&pTilemap->TileTypes.PixelsArena, pWorldArena, Megabytes(4));

        // Tiles::s32 values for tiles that say e.g. tile is grass, tree, etc
        // Compute bytes needed to store tile values for all the tiles in the world, rounded up to the nearest kb:
        int KbForAllTileValuesInWorld = gTilesInWorldNumBytes / Kilobytes(1);
        ++KbForAllTileValuesInWorld;

        InitSubArena(&pGameState->Tilemap.TileValuesArena, pWorldArena, Kilobytes(KbForAllTileValuesInWorld));

        // Undo state
        InitSubArena(&pGameState->EditorState.UndoState.UndoStepsArena, pWorldArena, Kilobytes(KbForAllTileValuesInWorld) * MAX_UNDO_STEPS);
        InitSubArena(&pGameState->EditorState.UndoState.SingleFrameUndoArena, pWorldArena, Kilobytes(KbForAllTileValuesInWorld) * 2);

        // Player animations
        InitSubArena(&pPlayer->AnimationsArena, pWorldArena, Megabytes(1));

        // Transient memory
        InitializeArena(pTransArena, (u8 *)pMemory->TransientStorage + sizeof(arena), pMemory->TransientStorageSize - sizeof(arena));

        // TILE DATA STRUCTS
        // Tilemap dimensions
        pTilemap->TileSideInPixels = gBaseTileSidePx;
        pTilemap->TileSideInMeters = gBaseTileSideM;

        // Tile types, i.e., the tiles that populate the tiles menu in the editor
        arr_meta_bitmap *pTileTypes = &pTilemap->TileTypes;
        pTileTypes->Capacity = MAX_TILE_TYPES;
        pTileTypes->NextEmptySlot = 1;
        pTilemap->ReloadState.WaitState = READY_TO_RELOAD;
        LoadTileBitmapsDir(pTilemap, pTransArena);

        // Tile values, i.e., the int array that says what type of tile each tile in the world is
        pTilemap->TileValues = PushArray(&pTilemap->TileValuesArena, s32, gTotalTilesInWorld);

        // Randomly assign tile values as test; tiles have 1/3 chance of being a tile
        for (int NthTile = 0; NthTile < gTotalTilesInWorld; ++NthTile) {
            if (RandomF64InRange(&pGameState->RandomSeries, 0.0, 1.0) <= 0.33f) {
                pTilemap->TileValues[NthTile] = 
                    RandomS32InRange(&pGameState->RandomSeries, 1, pTileTypes->CountNonEmptySlots());
            }
        }

        // UNDO
        // Write the initial state of the game into the first slot in the undo steps array.
        // Note that unlike our other arrays, at this point we do not reserve the zeroth
        //      index in the undo steps array for a nil value because we wrote it
        //      before we started doing the nil thing and I don't want to update
        //      the code right now >:(
        pUndoState->UndoStepsArr[0] = PushNewUndoStep(&pUndoState->UndoStepsArena);
        WriteUndoStep(pUndoState->UndoStepsArr[0], pTilemap->TileValues);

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

        // DEBUG STRINGS
        debug_strings *pDebugStrings = &pGameState->EditorState.DebugStrings; 

        // Ad hoc debug strings
        int MaxAdHocStrings = 20;

        // MaxAdHocStrings + 1 because 0 slot is always null
        pDebugStrings->pAdHocStrings = PushArray(pWorldArena, string, MaxAdHocStrings + 1);
        pDebugStrings->AdHocCapacity = MaxAdHocStrings + 1;

        // Notifications indicating a key was pressed
        int MaxNotifications = 10;
        pDebugStrings->pNotificationStrings = PushArray(pWorldArena, key_pressed_notification_string, MaxNotifications + 1);
        pDebugStrings->NotificationCapacity = MaxNotifications + 1; // So that we can still have MaxNotifications but have
                                                                    //      first slot always be null
        for (int i = 1; i < MaxNotifications + 1; ++i) {
            pDebugStrings->pNotificationStrings[i].String.Data = PushArray(pWorldArena, char, NULL_STRING_LEN);
        }

        pMemory->IsInitialized = true;
    }
    /************************* @InitEnd **************************/

    /************************* @MainBegin **************************/



    PrepForNewFrame(pTransArena, pGameState, pInput);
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
    pTilemap->ReloadState = GetUpdatedReloadState(CheckTilesUpdateTime, pTilemap->ReloadState);
    if (pTilemap->ReloadState.WaitState == READY_TO_RELOAD) {
        LoadTileBitmapsDir(pTilemap, pTransArena);
    }
    else {
        // If we're not planning to reload all bitmaps on the next frame, check each bitmap
        //      individually to see if that bitmap has been updated.
        arr_meta_bitmap *pTileTypes = &pTilemap->TileTypes;
        for (int Slot = 0; Slot < pTileTypes->Capacity; ++Slot) {
            ReloadBitmapIfChanged(pTileTypes, Slot);
        }
    }

    /************************* @Controller **************************/
    game_controller_input *pController = GetController(pInput, 0);
    v2f Acceleration = {};
    facing NewFacing;
    if (pController->MoveRight.EndedDown) {
        Acceleration.X += 1.0f;
        NewFacing = EAST;
    }
    if (pController->MoveUp.EndedDown) {
        Acceleration.Y -= 1.0f;
        NewFacing = NORTH;
    }
    if (pController->MoveLeft.EndedDown) {
        Acceleration.X -= 1.0f;
        NewFacing = WEST;
    }
    if (pController->MoveDown.EndedDown && !pInput->DevKeys.Ctrl.EndedDown) {
        Acceleration.Y += 1.0f;
        NewFacing = SOUTH;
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
    if ((Acceleration.X != 0) && (Acceleration.Y != 0)) {
        Acceleration *= 0.707106781187f;
    }

    /************************* @Physics **************************/
    if (gFreeCameraIsActive) {
        camera_state *pCamState = &pGameState->EditorState.CameraState;
        Acceleration = ComputeAcceleration(Acceleration, pCamState->Velo, pController->Back.EndedDown);
        pCamState->Pos = ComputePosition(pCamState->Pos, pCamState->Velo, Acceleration, pInput->dtForFrame);
        pCamState->Velo += ComputeVeloUpdate(Acceleration, pInput->dtForFrame);
    }
    else {
        if (pGameState->EditorState.WhichEditor == NO_EDITOR) {
            pPlayer->IsFacing = NewFacing;
            Acceleration = ComputeAcceleration(Acceleration, pPlayer->Velo, pController->Back.EndedDown);
            v2f TestPlayer = ComputePosition(pPlayer->Pos, pPlayer->Velo, Acceleration, pInput->dtForFrame);
            if (ShouldAllowPlayerMove(TestPlayer)) {
                pPlayer->Pos = TestPlayer;
            }
            pPlayer->Velo += ComputeVeloUpdate(Acceleration, pInput->dtForFrame);
            UpdatePlayerAnimationCel(pPlayer, pInput->dtForFrame);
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
    WrappedOsFramebuf.Width = pOsFramebuf->Width;
    WrappedOsFramebuf.Height = pOsFramebuf->Height;
    WrappedOsFramebuf.Pitch = pOsFramebuf->Pitch;
    WrappedOsFramebuf.BytesPerPixel = BPP;
    WrappedOsFramebuf.Pixels = (u8 *)pOsFramebuf->Memory;

    render_params RenderParams = GetRenderParams(WrappedOsFramebuf.Width, WrappedOsFramebuf.Height, pPlayer->Pos,
                                                 pGameState->EditorState.CameraState.Pos, pGameState->ZoomLevel);
    const render_params *pRenderParams = &RenderParams;

    // Underlayer
    DrawSimpleRect_(&WrappedOsFramebuf, v2f{0, 0}, v2f{(f32)WrappedOsFramebuf.Width, (f32)WrappedOsFramebuf.Height}, 0.5f, 0.55f, 0.6f);

// @RenderTiles
    v2f WorldMOfTopLeftPixel = GetWorldMFromScreenPx(v2f{0, 0}, pRenderParams);
    v2i StartTile = v2i{FloorF32ToS32(WorldMOfTopLeftPixel.X / gBaseTileSideM), 
                            FloorF32ToS32(WorldMOfTopLeftPixel.Y / gBaseTileSideM)};
    v2f WorldMOfBottomRightPixel = GetWorldMFromScreenPx( v2f{(f32)WrappedOsFramebuf.Width, 
                                                              (f32)WrappedOsFramebuf.Height}, 
                                                              pRenderParams);
    v2i DoNotCrossTile = v2i{CeilingF32ToS32(WorldMOfBottomRightPixel.X / gBaseTileSideM),
                                CeilingF32ToS32(WorldMOfBottomRightPixel.Y / gBaseTileSideM)};
    for (int Y = StartTile.Y; Y <= DoNotCrossTile.Y; ++Y) {
        for (int X = StartTile.X; X <= DoNotCrossTile.X; ++X) {
            s32 TileValue = GetTileValue(pTilemap->TileValues, v2i{X,Y});
            if (TileValue > 0) {
                meta_bitmap *pMetaBmp = pTilemap->TileTypes.Get(TileValue);
                bitmap *pToDraw = &pMetaBmp->Bitmap;
                v2f DrawMinWorldM = GetWorldMFromTileCoord( v2i{X,Y} );
                v2f DrawMinScreenPx = GetScreenPxFromWorldM(DrawMinWorldM, pRenderParams);
                v2f DrawMaxWorldM = GetWorldMFromTileCoord( v2i{X+1, Y+1} );
                v2f DrawMaxScreenPx = GetScreenPxFromWorldM(DrawMaxWorldM, pRenderParams);
                ScaleAndBlitBitmap(&WrappedOsFramebuf, DrawMinScreenPx, DrawMaxScreenPx, pToDraw);
            }
        }
    }
    // @RenderPlayer
    bitmap *pToDraw = GetPlayerAnimationCelForThisFrame(pPlayer);

    // Highlight the tile the player is standing on
    v2i PlayerStandingOnTile = GetTileCoordFromWorldM(pPlayer->Pos);
    v2f DrawMinWorldM = GetWorldMFromTileCoord(PlayerStandingOnTile);
    v2f DrawMinScreenPx = GetScreenPxFromWorldM(DrawMinWorldM, pRenderParams);
    v2f DrawMaxWorldM = GetWorldMFromTileCoord(v2i{PlayerStandingOnTile.X+1, PlayerStandingOnTile.Y+1});
    v2f DrawMaxScreenPx = GetScreenPxFromWorldM(DrawMaxWorldM, pRenderParams);
    DrawSpecialRect(&WrappedOsFramebuf, DrawMinScreenPx, DrawMaxScreenPx, 
                    rgb_color{1, 1, 1, 0.5f}, rgb_color{0, 0, 0, 0});

    // Draw the player
    v2f PlayerScreenPx = GetScreenPxFromWorldM(pPlayer->Pos, pRenderParams);
    f32 TileSidePx = gBaseTileSideM * pRenderParams->PixelsPerMeter;
    v2f PlayerMin = PlayerScreenPx - v2f{TileSidePx * 0.5f, TileSidePx};
    v2f PlayerMax = PlayerMin + v2f{TileSidePx, TileSidePx};
    ScaleAndBlitCel(&WrappedOsFramebuf, PlayerMin, PlayerMax, pToDraw);

    if (pGameState->EditorState.WhichEditor == TILE) {
        // Vertical gridlines
        for (int X = StartTile.X; X < DoNotCrossTile.X; ++X) {
            f32 DrawMinWorldM = gBaseTileSideM * X;
            v2f DrawMinScreenPx = GetScreenPxFromWorldM( v2f{ DrawMinWorldM, 0 }, pRenderParams);
            DrawMinScreenPx.Y = 0;
            v2f DrawMaxScreenPx = DrawMinScreenPx + v2f{1.0f, (f32)WrappedOsFramebuf.Height};
            DrawSimpleRect(&WrappedOsFramebuf, DrawMinScreenPx, DrawMaxScreenPx, 0, 0, 0);
        }

        // Horizontal gridlines
        for (int Y = StartTile.Y; Y < DoNotCrossTile.Y; ++Y) {
            f32 DrawMinWorldM = gBaseTileSideM * Y;
            v2f DrawMinScreenPx = GetScreenPxFromWorldM( v2f{ 0, DrawMinWorldM }, pRenderParams);
            DrawMinScreenPx.X = 0;
            v2f DrawMaxScreenPx = DrawMinScreenPx + v2f{ (f32)WrappedOsFramebuf.Width, 1.0f };
            DrawSimpleRect(&WrappedOsFramebuf, DrawMinScreenPx, DrawMaxScreenPx, 0, 0, 0);
        }

        undo_step Result = DrawTileEditor(&WrappedOsFramebuf, pGameState, pTransArena, pRenderParams, pInput->dtForFrame);
        UpdateTilemapAfterEditorExit(pTilemap, Result);
    }
    // Note MoveDown is the "S" key
    if (gpKeyboardController->MoveDown.EndedDown && gpDevKeys->Ctrl.EndedDown) {
        SaveProject(pTilemap, pPlayer, pTransArena);
    }

    // and ActionRight is the "L" key
    if (gpKeyboardController->ActionRight.EndedDown && gpDevKeys->Ctrl.EndedDown) {
        LoadProject(pPlayer, pTilemap, pTransArena);
    }

    hsv_color Temp = RgbToHsv(rgb_color{0.3f, 0.9f, 0.6f, 1.0f});

    debug_strings *pDebugStrings = &pGameState->EditorState.DebugStrings;

    // v2i PlayerTileCoords = {(s32)(pPlayer->Pos.X / gBaseTileSideM), (s32)(pPlayer->Pos.Y / gBaseTileSideM)}; 
    // pDebugStrings->PushAdHoc(pTransArena, "Player Tile X = %d\nPlayer Tile Y = %d", PlayerTileCoords.X, PlayerTileCoords.Y);
    // v2i CameraTileCoords = {(s32)CameraTileXFloat, (s32)CameraTileYFloat};
    // pDebugStrings->PushAdHoc(pTransArena, "Camera Tile X = %d\nCamera Tile Y = %d", CameraTileCoords.X, CameraTileCoords.Y);
    // pDebugStrings->PushAdHoc(pTransArena, "Mouse Tile X = %d\nMouse Tile Y = %d", MouseTileCoords.X, MouseTileCoords.Y);
    // pDebugStrings->PushAdHoc(pTransArena, "TACO REDPANDA BOOK HAPPY YAY");
    const camera_state *pCamState = &pGameState->EditorState.CameraState;
    if (gFreeCameraIsActive) {
        pDebugStrings->PushAdHoc(pTransArena, "FreeCam Pos X = %.1f\nFreeCam Pos Y = %.1f", pCamState->Pos.X, pCamState->Pos.Y);
        pDebugStrings->PushAdHoc(pTransArena, "FreeCam Velo X = %.1f\nFreeCam Velo Y = %.1f", pCamState->Velo.X, pCamState->Velo.Y);
    }

    DrawDebugText(&WrappedOsFramebuf, pTransArena, pDebugStrings);
/************************* @MainEnd **************************/
}

extern "C" GAME_GET_SOUND_SAMPLES(GameGetSoundSamples)
{
    pgSharedProfData = pMemory->pgSharedProfData;
    ReadCpuTimer = pMemory->DEBUGReadCpuTimer;
    GameOutputSound(pSoundBuffer, 400);
}
ProfilerEndOfCompilationUnit;
