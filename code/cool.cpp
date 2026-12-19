// Potentially useful code snippets that I don't want to keep in the game code but
//      don't want to throw away.

// This code tested that we were properly reading function key, e.g., F1, F2 etc., properly. 
//      When a function key was pressed, it drew that function key on the screen
//      at a given position, then faded it out over an arbitrary number of frames (in this case, 180, or
//      3 seconds if the game was running at 60 FPS). It might work as a prototype for a simple animation
//      system, because it varies the way something is drawn based on a running frame count. For example,
//      if an animation has 10 frames and lasts 1 second, and our game runs at 60 frames per second, 
//      we could initiate a counter that ticks once per frame, and advance the animation to the next frame 
//      based on the counter:
//          - The first frame of animation is shown when 0 <= counter <= 5
//          - The second frame is shown when 6 <= counter <= 11
//          - The third frame is shown when 12 <= counter <= 17
//          - Fourth frame, 18 <= counter <= 23
//          - Fifth frame, 24 <= counter <= 29
//          - Sixth frame, 30 <= counter <= 35
//          - Seventh frame, 36 <= counter <= 41
//          - Eighth frame, 42 <= counter <= 47
//          - Ninth frame, 48 <= counter <= 53
//          - Tenth frame, 54 <= counter <= 59
//  
//  ... in the code below, when a function key is pressed, the counter for that function key
//      is set to zero. Any function keys with a frame count of less than 180 are drawn on the screen,
//      and their opacity is determined by 1 - FrameCount / 180. Thus on frame zero they have
//      100% opacity, and on frame 180 they have 0 opacity (not visible).
//
//      (AS, 9/4/26)


struct fn_key_attributes
{
    u64 FrameCount;
    f32 Opacity;
};

static fn_key_attributes FnKeyAttributes[10];
static b32 FnKeysInit = false;
if(!FnKeysInit)
{
    for(int i = 0;
        i < ArrayCount(FnKeyAttributes);
        ++i)
    {
        FnKeyAttributes[i].FrameCount = 180;
    }

    FnKeysInit = true;
}

for(int FnKeyIdx = 0;
    FnKeyIdx < ArrayCount(Input->FunctionKeys.Keys);
    ++FnKeyIdx)
{
    fn_key_attributes *It = FnKeyAttributes + FnKeyIdx;
    if(Input->FunctionKeys.Keys[FnKeyIdx].EndedDown && Input->FunctionKeys.Keys[FnKeyIdx].HalfTransitionCount == 1)
    {
        It->FrameCount = 0;
    }

    if(It->FrameCount < 180)
    {
        It->Opacity = 1.0f - ((f32)It->FrameCount / 180.0f);
        f32 PrintWidth = (f32)Buffer->Width * 0.1f;
        f32 X = 30.0f + (f32)FnKeyIdx * PrintWidth;
        f32 Y = Buffer->Height - (Buffer->Height * 0.33f);
        char Temp[255];
        snprintf(Temp, 255, "F%d", FnKeyIdx+1); 
        DEBUGDrawText(Buffer, X, Y, Temp, DebugState->DebugTextBuf, 0.1f, 0.1f, 1, It->Opacity);
    }

    ++It->FrameCount;
}


static void 
LoadPlayerBitmapsDir(player *pPlayer, facing_bitmaps *pFacingBitmaps, arena *pTransArena)
{
    arr_meta_bitmap *pMetaBitmaps = &pFacingBitmaps->MetaBitmaps;
    ResetArena(&pMetaBitmaps->PixelsArena);

    // Clear bitmap structs in meta bitmaps but leave the filepaths so that bitmaps
    //      staying in the game retain their array indices and therefore tile
    //      values referring to those indices don't get messed up
    pMetaBitmaps->ClearButLeaveFilePaths();

    char FacingDirPath[gNullStringLen];
    WriteFacingBitmapsDirPathToBuffer(pPlayer, pFacingBitmaps, FacingDirPath);

    buffer OsFileNames;
    OsFileNames.Size = pFacingBitmaps-> * gNullStringLen;
    OsFileNames.Data = PushArray(pTransArena, u8, OsFileNames.Size);
    int NumFilesFound = 0;
    GetListOfDirContents(&OsFileNames, FacingDirPath, &NumFilesFound);

    // If we found no bitmaps or too many, just return
    if ((NumFilesFound >= MAX_FACING_BITMAPS) || (NumFilesFound == 0))
    {
        return;
    }

    found_filepath *pOsFilePaths = MakeOsFilePathsList(pTransArena, OsFileNames, NumFilesFound, FacingDirPath);
    pMetaBitmaps->UpdateBitmapList(pOsFilePaths, NumFilesFound);

    for (int Slot = 0; Slot < pMetaBitmaps->Capacity; ++Slot) {
        meta_bitmap *pIt = pMetaBitmaps->Get(Slot);
        if (pIt->IsPresent()) {
            ActuallyLoadBitmap(pIt);
        }
    }

    pFacingBitmaps->ReloadState.LastWriteTime = GetDirWriteTime(FacingDirPath);
}

// Possibly revive this later but do not use in its current form; it
//      hardcodes values for grid offset and tile side length that
//      won't work with variable zoom level.
static void
DEBUGPrintRowsCols(bitmap *Backbuf, arena *DebugTextArena, tilemap *Tilemap)
{
    int OffsetFromGridX = 15;
    int OffsetFromGridY = 15;
    // 0, 0
    DEBUGDrawText(Backbuf, OffsetFromGridX, OffsetFromGridY, "0", DebugTextArena, color{0.9f, 0.2f, 0.5f, 1.0f});

    // Cols
    for (int Col = 1;
         Col < Tilemap->NumCols;
         ++Col)
    {
        int PrintX = Col * Tilemap->TileSideInPixels + OffsetFromGridX; 
        char Temp[3];
        snprintf(Temp, 3, "%d", Col);
        DEBUGDrawText(Backbuf, PrintX, OffsetFromGridY, Temp, DebugTextArena, color{0.9f, 0.2f, 0.5f, 1.0f});
    }

    // Rows
    for (int Row = 1;
         Row < Tilemap->NumRows;
         ++Row)
    {
        int PrintY = Row * Tilemap->TileSideInPixels + OffsetFromGridY; 
        char Temp[3];
        snprintf(Temp, 3, "%d", Row);
        DEBUGDrawText(Backbuf, OffsetFromGridX, PrintY, Temp, DebugTextArena, color{0.9f, 0.2f, 0.5f, 1.0f});
    }
}

static void
DrawPlayerEditor(bitmap *pDestBitmap, game_state *pGameState, arena *pTransArena)
{
    // editor_state *pEditorState = &pGameState->EditorState;
    player *pPlayer = &pGameState->Player;
    v2f MouseCoords = {(f32)gpMouse->X, (f32)gpMouse->Y};
    v2f BrowserMin = {(f32)(pDestBitmap->Width * 0.5f), 0};
    v2f BrowserMax = {(f32)(pDestBitmap->Width), (f32)(pDestBitmap->Height)};
    b32 BagelActive = false;

    // Get an array of menu_tile structs accommodating the maximum number of player bitmaps the game supports.
    //      Note that this is different than the length of the actual arr_meta_bitmaps.Data array for
    //      player bitmaps because that array contains the special nil bitmap at the front
    menu_bitmap *pMenuBitmaps = PushArray(pTransArena, menu_bitmap, 4 * (MAX_FACING_BITMAPS));

    DrawSpecialRect(pDestBitmap, BrowserMin, BrowserMax, rgb_color{0.5f, 0.5f, 0.5f, 0.85f}, rgb_color{0, 0, 0, 0});

    DrawStbFont(pDestBitmap, BrowserMin.X + 300, 60, "Player Bitmaps Menu", pTransArena, rgb_color{1, 1, 1, 1});

    char *Dirs[] = {"East", "North", "West", "South"};
    menu_bitmap *pMenuHovered = nullptr;
    f32 VerticalSpaceBetweenSections = 220;
    v2f HeaderTextStart = {BrowserMin.X + 30, 120};
    f32 CenterAroundThisVerticalLine = HeaderTextStart.Y + VerticalSpaceBetweenSections * 0.5f;
    menu_bitmap *pMenuBitmapsCursor = pMenuBitmaps;
    for (int NthFace = 0; NthFace < 4; ++NthFace) {
        arr_meta_bitmap *pMetaBitmaps = &pPlayer->FacingBitmaps[NthFace].MetaBitmaps;
        char Temp[gNullStringLen];
        snprintf(Temp, gNullStringLen, "Facing %s", Dirs[NthFace]);
        DrawStbFont(pDestBitmap, HeaderTextStart.X, HeaderTextStart.Y, Temp, pTransArena, rgb_color{0.9, 0.9, 0.9, 1}, 2.4);

        f32 XDrawCoord = HeaderTextStart.X;
        for (int Slot = 0; Slot < pMetaBitmaps->Capacity; ++Slot) {
            meta_bitmap *pIt = pMetaBitmaps->Get(Slot);

            if (pIt->IsEmpty()) { continue; }

            pMenuBitmapsCursor->FacingIdx = NthFace;
            pMenuBitmapsCursor->Slot = Slot;
            if (pPlayer->FacingBitmaps[NthFace].DrawThis == Slot) {
                pMenuBitmapsCursor->DrawThis = true;
            }

            f32 Width, Height;
            if (pIt->IsMissing()) {
                BagelActive = true;
                Width = gpBagel->Bitmap.Width;
                Height = gpBagel->Bitmap.Height;
            }
            else {
                Width = pIt->Bitmap.Width;
                Height = pIt->Bitmap.Height;
            }

            pMenuBitmapsCursor->TileMin = v2f{(f32)XDrawCoord, CenterAroundThisVerticalLine - Height * 0.5f};
            pMenuBitmapsCursor->TileMax = pMenuBitmapsCursor->TileMin + v2f{Width, Height};

            if (IsInRect(MouseCoords, pMenuBitmapsCursor->TileMin, pMenuBitmapsCursor->TileMax)) {
                pMenuHovered = pMenuBitmapsCursor;
            }

            XDrawCoord = pMenuBitmapsCursor->TileMax.X + 30.0f;
            ++pMenuBitmapsCursor;
        }
        HeaderTextStart += v2f{0, VerticalSpaceBetweenSections};
        CenterAroundThisVerticalLine = HeaderTextStart.Y + VerticalSpaceBetweenSections * 0.5f;
    }

    int NumMenuBitmaps = pMenuBitmapsCursor - pMenuBitmaps;
    pMenuBitmapsCursor = pMenuBitmaps;
    for (int NthBitmap = 0; NthBitmap < NumMenuBitmaps; ++NthBitmap, ++pMenuBitmapsCursor) {
        meta_bitmap *pToDraw = 
            GetPlayerMetaBitmapPointer(pPlayer, pMenuBitmapsCursor->FacingIdx, pMenuBitmapsCursor->Slot);
        bitmap *pBitmap;
        if (pToDraw->IsMissing()) {
            pBitmap = &gpBagel->Bitmap;
        }
        else {
            pBitmap = &pToDraw->Bitmap;
        }
        ScaleAndBlitBitmap(pDestBitmap, pMenuBitmapsCursor->TileMin, pMenuBitmapsCursor->TileMax, pBitmap);
        v2f OutlineMin = {pMenuBitmapsCursor->TileMin.X-1, pMenuBitmapsCursor->TileMin.Y-1};
        v2f OutlineMax = {pMenuBitmapsCursor->TileMax.X+1, pMenuBitmapsCursor->TileMax.Y+1};
        if (pMenuBitmapsCursor->DrawThis) {
            DrawSpecialRect(pDestBitmap, OutlineMin, OutlineMax, rgb_color{0, 0, 0, 0}, rgb_color{0, 0.6, 0.5, 0.8});
        }
        else {
            DrawSpecialRect(pDestBitmap, OutlineMin, OutlineMax, rgb_color{0, 0, 0, 0}, rgb_color{0.1, 0.1, 0.1, 0.8});        
        }
    }

    cursor_state *pCursorState = &pGameState->EditorState.CursorState;
    UpdateCursorStateHoveredFrames(pCursorState);
    // Hilight hovered tile and draw tooltip filepath text
    if (pMenuHovered != nullptr) {
        v2f OutlineMin = {pMenuHovered->TileMin.X-1, pMenuHovered->TileMin.Y-1};
        v2f OutlineMax = {pMenuHovered->TileMax.X+1, pMenuHovered->TileMax.Y+1};
        DrawSpecialRect(pDestBitmap, OutlineMin, OutlineMax, rgb_color{1, 1, 1, 0.5f}, rgb_color{0, 0, 0, 0});
        if (pCursorState->HoveredFrames >= 30) {
            meta_bitmap *pHoveredBitmap = 
                GetPlayerMetaBitmapPointer(pPlayer, pMenuHovered->FacingIdx, pMenuHovered->Slot);
            DrawFilePathTooltip(pDestBitmap, pTransArena, MouseCoords, pHoveredBitmap);
        }
    }

    /*********** UPDATE CURSOR STATE **************/


    // If ended up always go to idle
    if (gpMouse->Primary.EndedDown == false) {
        pCursorState->PrimaryMode = IDLE;
    }

    // If the user clicked, always go to consumed
    else if (pCursorState->PrimaryMode == IDLE &&
             gpMouse->Primary.EndedDown &&
             gpMouse->Primary.HalfTransitionCount == 1) {

            pCursorState->PrimaryMode = CONSUMED;

            // If the user clicked on an actual bmp
            if (pMenuHovered != nullptr) {
                if (BagelActive) {
                    // If the tile they clicked on is valid, replace
                    //      current held tile with clicked bmp
                    meta_bitmap *pHoveredBitmap = 
                        GetPlayerMetaBitmapPointer(pPlayer, pMenuHovered->FacingIdx, pMenuHovered->Slot);
                    if (pHoveredBitmap->IsPresent()) {
                        ChangeHeldPlayerMetaBitmap(pPlayer, pCursorState, pMenuHovered->FacingIdx, pMenuHovered->Slot);
                    }
                    // If they clicked a bagel, a bmp was missing. If they are
                    //      holding a valid bmp, replace the clicked
                    //      bmp with the held one, and set held bmp to nil
                    if (pHoveredBitmap->IsMissing() && pCursorState->HeldFacingIdx == pMenuHovered->FacingIdx) {
                        // NOTE(aaron): Dead code(?):
                        // meta_bitmap *pHeldBitmap =
                        //     GetPlayerMetaBitmapPointer(pPlayer, pCursorState->HeldFacingIdx, pCursorState->HeldSlot);
                        arr_meta_bitmap *pHoveredContainingArr = GetPlayerArrMetaBitmapPtr(pPlayer, pMenuHovered->FacingIdx);
                        assert(pHoveredContainingArr != nullptr);
                        pHoveredContainingArr->ReplaceSlotAWithSlotB(pMenuHovered->Slot, pCursorState->HeldSlot);
                        SetHeldBitmapToNil(pCursorState);
                    }
                }
                // Else if no bagel is active, all tiles are present, and clicking one
                //      changes the player's facing direction in game and the DrawThis
                //      index to match the clicked bmp
                else {
                    pPlayer->FacingBitmaps[pMenuHovered->FacingIdx].DrawThis = pMenuHovered->Slot;
                    pPlayer->IsFacing = pMenuHovered->FacingIdx;
                }
            }
    }

    if (gpMouse->Secondary.EndedDown == false) {
        pCursorState->SecondaryMode = IDLE;
    }
    // Right clicking while holding a player bmp drops it
    else if (pCursorState->SecondaryMode == IDLE &&
             gpMouse->Secondary.EndedDown &&
             gpMouse->Secondary.HalfTransitionCount == 1) {
            SetHeldBitmapToNil(pCursorState);
    }

    // Draw held bmp
    arr_meta_bitmap *pHeldContainingArr = GetPlayerArrMetaBitmapPtr(pPlayer, pCursorState->HeldFacingIdx);
    if (pHeldContainingArr != nullptr) {
        meta_bitmap *pIt = pHeldContainingArr->Get(pCursorState->HeldSlot);
        if (pIt->IsPresent()) {
            bitmap *pBitmap = &pIt->Bitmap;
            DrawHeldTile(pDestBitmap, MouseCoords, pBitmap);
        }
    }

    // Draw player to left of browser if player editor is active, selecting
    //      whichever bmp matches the DrawThis index for the current facing
    facing_bitmaps *pCurrentFacing = pPlayer->FacingBitmaps + pPlayer->IsFacing;
    arr_meta_bitmap *pArrForCurrentFacing = GetPlayerArrMetaBitmapPtr(pPlayer, pPlayer->IsFacing);
    if (pArrForCurrentFacing->CountNonEmptySlots() > 0)
    {
        meta_bitmap *pToDraw = pArrForCurrentFacing->Get(pCurrentFacing->DrawThis);
        if (pToDraw->IsPresent()) {
            bitmap *pBitmap = &pToDraw->Bitmap;

            f32 PlayerWidth = pBitmap->Width;
            f32 PlayerHeight = pBitmap->Height;

            v2f PlayerMin = v2f{(f32)pDestBitmap->Width * 0.25f - PlayerWidth * 0.5f, 
                (f32)pDestBitmap->Height * 0.5f - PlayerHeight * 0.5f};
            v2f PlayerMax = PlayerMin + v2f{PlayerWidth, PlayerHeight};
            ScaleAndBlitBitmap(pDestBitmap, PlayerMin, PlayerMax, pBitmap);
        }
    }
}

