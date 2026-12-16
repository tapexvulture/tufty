#pragma once
#include "tufty.h"

static void
DrawSimpleRect_(bitmap *pDestBitmap,
               v2f Min, v2f Max,
               f32 R, f32 G, f32 B)
{
    s32 MinX = RoundF32ToS32(Min.X);
    s32 MinY = RoundF32ToS32(Min.Y);
    s32 MaxX = RoundF32ToS32(Max.X);
    s32 MaxY = RoundF32ToS32(Max.Y);

    if (MinY < 0)
    {
        MinY = 0;
    }
    if (MaxY > pDestBitmap->Height)
    {
        MaxY = pDestBitmap->Height;
    }
    if (MinX < 0)
    {
        MinX = 0;
    }
    if (MaxX > pDestBitmap->Width)
    {
        MaxX = pDestBitmap->Width;
    }

    u32 Color = (((u32)0xFF << 24)                      |
                 (RoundF32ToU32(R * 255.0f) << 16) |
                 (RoundF32ToU32(G * 255.0f) << 8)  |
                 (RoundF32ToU32(B * 255.0f) << 0));

    u8 *Row = (u8 *)pDestBitmap->Pixels + (MinY * pDestBitmap->Pitch) + (MinX * pDestBitmap->BytesPerPixel);
    for (int Y = MinY;
         Y < MaxY;
         ++Y)
    {
        u32 *Pixel = (u32 *)Row;
        for (int X = MinX;
             X < MaxX;
             ++X)
        {
            *Pixel++ = Color;
        }
        Row += pDestBitmap->Pitch;
    }
}

static void
DrawSimpleRect(bitmap *pDestBitmap,
               v2f Min, v2f Max,
               f32 R, f32 G, f32 B)
{
    s32 MinX = RoundF32ToS32(Min.X);
    s32 MinY = RoundF32ToS32(Min.Y);
    s32 MaxX = RoundF32ToS32(Max.X);
    s32 MaxY = RoundF32ToS32(Max.Y);

    if (MinY < 0)
    {
        MinY = 0;
    }
    if (MaxY > pDestBitmap->Height)
    {
        MaxY = pDestBitmap->Height;
    }
    if (MinX < 0)
    {
        MinX = 0;
    }
    if (MaxX > pDestBitmap->Width)
    {
        MaxX = pDestBitmap->Width;
    }

    u32 Color = ((RoundF32ToU32(R * 255.0f) << 16) |
                 (RoundF32ToU32(G * 255.0f) << 8)  |
                 (RoundF32ToU32(B * 255.0f) << 0));

    u8 *Row = (u8 *)pDestBitmap->Pixels + (MinY * pDestBitmap->Pitch) + (MinX * pDestBitmap->BytesPerPixel);
    for (int Y = MinY;
         Y < MaxY;
         ++Y)
    {
        u32 *Pixel = (u32 *)Row;
        for (int X = MinX;
             X < MaxX;
             ++X)
        {
            *Pixel++ = Color;
        }
        Row += pDestBitmap->Pitch;
    }
}

static void
DrawSpecialRect(bitmap *pDestBitmap,
                v2f Min, v2f Max,
                rgb_color RectColor, rgb_color OutlineColor)
{
    s32 MinX = RoundF32ToS32(Min.X);
    s32 MinY = RoundF32ToS32(Min.Y);
    s32 MaxX = RoundF32ToS32(Max.X);
    s32 MaxY = RoundF32ToS32(Max.Y);

    b32 HasOutline = ((OutlineColor.R > 0) || (OutlineColor.G > 0) || (OutlineColor.B > 0) || (OutlineColor.A > 0));

    if (MinY < 0) {
        MinY = 0;
    }
    if (MaxY > pDestBitmap->Height) {
        MaxY = pDestBitmap->Height;
    }
    if (MinX < 0) {
        MinX = 0;
    }
    if (MaxX > pDestBitmap->Width) {
        MaxX = pDestBitmap->Width;
    }

    u32 RectBlue = RoundF32ToU32(RectColor.B * 255.0f);
    u32 RectGreen = RoundF32ToU32(RectColor.G * 255.0f);
    u32 RectRed = RoundF32ToU32(RectColor.R * 255.0f);

    u32 PackedOutlineColor = 0;
    if (HasOutline) {
        PackedOutlineColor = ( (RoundF32ToU32(OutlineColor.R * 255.0f) << 16) |
                               (RoundF32ToU32(OutlineColor.G * 255.0f) << 8 ) | 
                               (RoundF32ToU32(OutlineColor.B * 255.0f) << 0 ) );
    }

    u8 *pRow = pDestBitmap->Pixels + (MinY * pDestBitmap->Pitch) + (MinX * BPP);
    for (int Y = MinY; Y < MaxY; ++Y) {
        u8 *pPixel = pRow;
        for (int X = MinX; X < MaxX; ++X) {
            if ( ((X == MinX) && HasOutline)   || ((Y == MinY) && HasOutline)   ||
                 ((X == MaxX-1) && HasOutline) || ((Y == MaxY-1) && HasOutline) ) {
                    *(u32 *)pPixel = PackedOutlineColor;
            }
            else {
                // Blue
                pPixel[0] = (u8)LerpS32(pPixel[0], RectBlue, RectColor.A);

                // Green
                pPixel[1] = (u8)LerpS32(pPixel[1], RectGreen, RectColor.A);

                // Red
                pPixel[2] = (u8)LerpS32(pPixel[2], RectRed, RectColor.A);

            }
            pPixel += sizeof(u32);
        }
        pRow += pDestBitmap->Pitch;
    }
}

static void
DrawStbFont(bitmap *pDestBitmap,
              f32 X, f32 Y,
              char *StringText, arena *DebugTextArena,
              rgb_color Color,
              f32 Scale = 3.5f)
{
    buffer QuadBuf = {};
    QuadBuf.Size = 400 * strlen(StringText);
    QuadBuf.Data = PushArray(DebugTextArena, u8, QuadBuf.Size);
    int NumQuads = stb_easy_font_print(0, 0, StringText, NULL, QuadBuf.Data, QuadBuf.Size);
    for (int QuadIdx = 0; QuadIdx < NumQuads; ++QuadIdx) {
        quad *ThisQuad = (quad *)(QuadBuf.Data + QuadIdx * sizeof(quad));
        v2f Min = {(X + ThisQuad->TopLeft.X*Scale), (Y + ThisQuad->TopLeft.Y*Scale)};
        v2f Max = {(X + ThisQuad->BottomRight.X*Scale), (Y + ThisQuad->BottomRight.Y*Scale)};
        if (Color.A == 1.0f) {
            DrawSimpleRect(pDestBitmap, Min, Max, Color.R, Color.G, Color.B);
        }
        else {
            DrawSpecialRect(pDestBitmap, Min, Max, Color, rgb_color{0, 0, 0, 0});
        }
    }
}

static void
DEBUGPrintPlayerCoords(bitmap *pDestBitmap, v2f PlayerPos, arena *pDebugTextArena)
{
    char Temp[512];
    snprintf(Temp, sizeof(Temp), "Player X = %.2f\nPlayer Y = %.2f", PlayerPos.X, PlayerPos.Y);
    DrawStbFont(pDestBitmap, (pDestBitmap->Width * 0.01f), 110, Temp, pDebugTextArena, rgb_color{0.2f, 1.0f, 1.0f, 1.0f});
}

static void
DEBUGPrintPlayerTileCoords(bitmap *pDestBitmap, v2i PlayerPos, arena *pDebugTextArena)
{
    char Temp[512];
    snprintf(Temp, sizeof(Temp), "Player X = %d\nPlayer Y = %d", PlayerPos.X, PlayerPos.Y);
    DrawStbFont(pDestBitmap, (pDestBitmap->Width * 0.01f), 110, Temp, pDebugTextArena, rgb_color{0.2f, 1.0f, 1.0f, 1.0f});
}

static void
DEBUGPrintCameraCoords(bitmap *pDestBitmap, v2f CameraPos, arena *pDebugTextArena)
{
    char Temp[512];
    snprintf(Temp, sizeof(Temp), "Camera X = %.2f\nCamera Y = %.2f", CameraPos.X, CameraPos.Y);
    DrawStbFont(pDestBitmap, (pDestBitmap->Width * 0.01f), 200, Temp, pDebugTextArena, rgb_color{0.6f, 0.9f, 0.2f, 1.0f});
}

static void
DEBUGPrintCameraTileCoords(bitmap *pDestBitmap, v2i CameraPos, arena *pDebugTextArena)
{
    char Temp[512];
    snprintf(Temp, sizeof(Temp), "Camera X = %d\nCamera Y = %d", CameraPos.X, CameraPos.Y);
    DrawStbFont(pDestBitmap, (pDestBitmap->Width * 0.01f), 200, Temp, pDebugTextArena, rgb_color{0.6f, 0.9f, 0.2f, 1.0f});
}

static void
DEBUGPrintZoomLevel(bitmap *pDestBitmap, s32 ZoomLevel, arena *pDebugTextArena)
{
    char Temp[512];
    snprintf(Temp, sizeof(Temp), "Zoom = %d", ZoomLevel);
    DrawStbFont(pDestBitmap, (pDestBitmap->Width * 0.01f), 290, Temp, pDebugTextArena, rgb_color{0.9f, 0.9f, 0.5f, 1.0f});
}

static void
DEBUGPrintFps(bitmap *pDestBitmap, f32 NewFpsReading, arena *pDebugTextArena)
{
#define FPS_SNAPS 30
    static f32 FpsSnaps[FPS_SNAPS] = {};
    static int FpsPrintCounter = 0;
    f32 FpsAvg = 0;
    FpsSnaps[FpsPrintCounter] = NewFpsReading;
    ++FpsPrintCounter;
    for (int SnapIdx = 0;
         SnapIdx < FPS_SNAPS;
         ++SnapIdx)
    {
        FpsAvg += FpsSnaps[SnapIdx];
    }
    FpsAvg /= FPS_SNAPS;

    if (FpsPrintCounter == FPS_SNAPS)
    {
        FpsPrintCounter = 0;
    }
    char Temp[256];
    snprintf(Temp, 256, "%d FPS", RoundF32ToS32(FpsAvg));
    DrawStbFont(pDestBitmap, (pDestBitmap->Width * 0.9f), 30, Temp, pDebugTextArena, rgb_color{0.9f, 0.2f, 0.5f, 1.0f});
#undef FPS_SNAPS
}

// static void
// DEBUGPrintRowsCols(bitmap *Backbuf, arena *DebugTextArena, tilemap *Tilemap)
// {
//     int OffsetFromGridX = 15;
//     int OffsetFromGridY = 15;
//     // 0, 0
//     DEBUGDrawText(Backbuf, OffsetFromGridX, OffsetFromGridY, "0", DebugTextArena, color{0.9f, 0.2f, 0.5f, 1.0f});
//
//     // Cols
//     for (int Col = 1;
//          Col < Tilemap->NumCols;
//          ++Col)
//     {
//         int PrintX = Col * Tilemap->TileSideInPixels + OffsetFromGridX; 
//         char Temp[3];
//         snprintf(Temp, 3, "%d", Col);
//         DEBUGDrawText(Backbuf, PrintX, OffsetFromGridY, Temp, DebugTextArena, color{0.9f, 0.2f, 0.5f, 1.0f});
//     }
//
//     // Rows
//     for (int Row = 1;
//          Row < Tilemap->NumRows;
//          ++Row)
//     {
//         int PrintY = Row * Tilemap->TileSideInPixels + OffsetFromGridY; 
//         char Temp[3];
//         snprintf(Temp, 3, "%d", Row);
//         DEBUGDrawText(Backbuf, OffsetFromGridX, PrintY, Temp, DebugTextArena, color{0.9f, 0.2f, 0.5f, 1.0f});
//     }
// }
//
static void
DrawFilepathTooltip(bitmap *pDestBitmap, arena *pDebugTextArena, 
                    v2f MouseCoords, meta_bitmap *pHoveredBitmap)
{
    f32 TooltipWidth = ((f32)strlen(pHoveredBitmap->Filepath)) * 11.2f;
    v2f TooltipMin = MouseCoords + v2f{20.0f, -30.0f};
    if (TooltipMin.X + TooltipWidth >= pDestBitmap->Width) {
        TooltipMin.X -= TooltipWidth;
    }
    v2f TooltipMax = TooltipMin + v2f{TooltipWidth, 30.0f};
    DrawSpecialRect(pDestBitmap, TooltipMin, TooltipMax, rgb_color{1, 1, 0.88f, 0.75f}, rgb_color{0, 0, 0, 0});
    DrawStbFont(pDestBitmap, TooltipMin.X + 5.0f, TooltipMin.Y + 6.0f, 
                  pHoveredBitmap->Filepath, pDebugTextArena, rgb_color{0, 0, 0, 1}, 2.0f);
}

static void
DEBUGDrawFadingText(bitmap *pDestBitmap, fading_text *pFadingText, 
                    arena *pDebugTextArena, rgb_color Color = {1, 1, 1, 1})
{
    if (pFadingText->FrameCount >= pFadingText->FrameDuration) {
        return;
    }
    else {
        f32 InverseOpacity = (f32)pFadingText->FrameCount / (f32)pFadingText->FrameDuration;
        Color = {Color.R, Color.G, Color.B, 1 - InverseOpacity};
        DrawStbFont(pDestBitmap, pFadingText->X, pFadingText->Y, pFadingText->Text, pDebugTextArena, Color);
        ++pFadingText->FrameCount;
    }
}

static void
UpdateCursorStateHoverTime(cursor_state *pCursorState, f32 dtForFrame)
{
    pCursorState->LastFrameCoords = pCursorState->ThisFrameCoords;
    pCursorState->ThisFrameCoords = gMousePx;
    if (pCursorState->ThisFrameCoords == pCursorState->LastFrameCoords) {
        pCursorState->HoverTime += dtForFrame;
    }
    else {
        pCursorState->HoverTime = 0;
    }
}


#if 0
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
        char Temp[NULL_STRING_LEN];
        snprintf(Temp, NULL_STRING_LEN, "Facing %s", Dirs[NthFace]);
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
            DrawFilepathTooltip(pDestBitmap, pTransArena, MouseCoords, pHoveredBitmap);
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
#endif

static undo_step
DrawTileEditor(bitmap *pWrappedOsFramebuf, 
               game_state *pGameState, 
               arena *pTransArena, 
               const render_params *pRenderParams,
               f32 dtForFrame)
{
    editor_state *pEditorState = &pGameState->EditorState;
    undo_state *pUndoState = &pEditorState->UndoState;
    tilemap *pTilemap = &pGameState->Tilemap;
    arr_meta_bitmap *pTileTypes = &pTilemap->TileTypes;

    ResetArena(&pUndoState->SingleFrameUndoArena);

    undo_step *pLastFrameState = PushNewUndoStep(&pUndoState->SingleFrameUndoArena);
    WriteUndoStep(pLastFrameState, pTilemap->TileValues);
    undo_step *pThisFrameState = PushNewUndoStep(&pUndoState->SingleFrameUndoArena);
    WriteUndoStep(pThisFrameState, pTilemap->TileValues);

    v2f BrowserMin = {(f32)(pWrappedOsFramebuf->Width * 0.8f), 0};
    v2f BrowserMax = {(f32)(pWrappedOsFramebuf->Width), (f32)(pWrappedOsFramebuf->Height)};
    b32 MouseInWindow = IsInRect(gMousePx, v2f{0,0}, v2f{(f32)pWrappedOsFramebuf->Width, (f32)pWrappedOsFramebuf->Height});
    b32 MouseInBrowser = IsInRect(gMousePx, BrowserMin, BrowserMax);
    v2i MouseTile = GetTileCoordsFromMouseCoords(pRenderParams);
    b32 MouseTileInTilemap = TileCoordIsInsideTilemap(MouseTile);

    menu_bitmap *pMenuTiles = PushArray(pTransArena, menu_bitmap, MAX_TILE_TYPES);

    // Panel

    // Draw background of  tile browser
    DrawSpecialRect(pWrappedOsFramebuf, BrowserMin, BrowserMax, rgb_color{0.5f, 0.5f, 0.5f, 0.85f}, rgb_color{});

    // Draw tile text of tile browser
    DrawStbFont(pWrappedOsFramebuf, BrowserMin.X + 120, 80, "Tile Menu", pTransArena, rgb_color{1, 1, 1, 1}, 3.5);

    /***********MAKE ARRAY OF TILES TO DRAW**************/
    f32 Y = 160;
    f32 InnerPadding = 40;
    f32 OuterPadding = 56;
    f32 StartX = BrowserMin.X + OuterPadding;
    f32 X = StartX;
    int TilesDrawnInThisRow = 0;
    menu_bitmap *pMenuTilesCursor = pMenuTiles;
    menu_bitmap *pMenuHovered = nullptr; 
    for (int Slot = 0; Slot < pTileTypes->Capacity; ++Slot) {
        meta_bitmap *pIt = pTileTypes->Get(Slot);
        if (pIt->IsEmpty()) { continue; }

        pMenuTilesCursor->Slot = Slot;
        pMenuTilesCursor->TileMin = {X, Y};
        pMenuTilesCursor->TileMax = pMenuTilesCursor->TileMin + v2f{pTilemap->TileSideInPixels, pTilemap->TileSideInPixels};

        if (IsInRect(gMousePx, pMenuTilesCursor->TileMin, pMenuTilesCursor->TileMax)) {
            pMenuHovered = pMenuTilesCursor;
        }

        ++TilesDrawnInThisRow;
        if (TilesDrawnInThisRow == 3)
        {
            TilesDrawnInThisRow = 0;
            X = StartX;
            Y += pTilemap->TileSideInPixels + InnerPadding;
        }
        else
        {
            X += pTilemap->TileSideInPixels + InnerPadding;
        }

        ++pMenuTilesCursor;
    }

    /*********** DRAW THE MENU TILES AND DRAW BOXES AROUND THEM **************/
    int NumToDraw = pMenuTilesCursor - pMenuTiles;
    pMenuTilesCursor = pMenuTiles;
    for (int NthMenuTile = 0; NthMenuTile < NumToDraw; ++NthMenuTile, ++pMenuTilesCursor) {
        meta_bitmap *pToDraw = pTilemap->TileTypes.Get(pMenuTilesCursor->Slot);
        bitmap *pBitmap = &pToDraw->Bitmap;
        ScaleAndBlitBitmap(pWrappedOsFramebuf, pMenuTilesCursor->TileMin, pMenuTilesCursor->TileMax, pBitmap);
        v2f OutlineMin = {pMenuTilesCursor->TileMin.X-1, pMenuTilesCursor->TileMin.Y-1};
        v2f OutlineMax = {pMenuTilesCursor->TileMax.X+1, pMenuTilesCursor->TileMax.Y+1};
        DrawSpecialRect(pWrappedOsFramebuf, OutlineMin, OutlineMax, rgb_color{}, rgb_color{0, 0, 0, 1});
    }

    if (pMenuHovered != nullptr) {
        v2f OutlineMin = {pMenuHovered->TileMin.X-1, pMenuHovered->TileMin.Y-1};
        v2f OutlineMax = {pMenuHovered->TileMax.X+1, pMenuHovered->TileMax.Y+1};
        DrawSpecialRect(pWrappedOsFramebuf, OutlineMin, OutlineMax, rgb_color{1, 1, 1, 0.5f}, rgb_color{0, 0, 0, 0});
        // If hovering for a half second or more
        if (pCursorState->HoverTime >= 0.5f) {
            meta_bitmap *pHoveredBitmap = pTilemap->TileTypes.Get(pMenuHovered->Slot);
            DrawFilepathTooltip(pWrappedOsFramebuf, pTransArena, gMousePx, pHoveredBitmap);
        }
    }

    /*********** UPDATE CURSOR STATE **************/

    // Hover time
    cursor_state *pCursorState = &pGameState->EditorState.CursorState;
    UpdateCursorStateHoverTime(pCursorState, dtForFrame);

    // What mode primary button is in
    if (gpMouse->Primary.EndedDown == false) {
        pCursorState->PrimaryMode = IDLE;
    }

    else if (pCursorState->PrimaryMode == IDLE &&
             gpMouse->Primary.EndedDown &&
             gpMouse->Primary.HalfTransitionCount == 1) {

            pCursorState->PrimaryMode = CONSUMED;
            // If the user clicked on a tile in the browser, pMenuHovered will be set
            if (pMenuHovered != nullptr) {
                // If they clicked the bagel, a tile was missing.
                //      If they are holding a valid tile, replace
                //      the missing tile with the held one, and
                //      set held tile to nil.
                meta_bitmap *pHoveredBitmap = pTilemap->TileTypes.Get(pMenuHovered->Slot);
                meta_bitmap *pHeldBitmap = pTilemap->TileTypes.Get(pCursorState->HeldSlot);
                if(pHoveredBitmap->IsMissing() && pHeldBitmap->IsPresent()) {
                    pTilemap->TileTypes.ReplaceSlotAWithSlotB(pMenuHovered->Slot, pCursorState->HeldSlot);
                    SearchAndReplaceTileValue(pTilemap, pMenuHovered->Slot, pCursorState->HeldSlot);
                    SetHeldBitmapToNil(pCursorState);
                }
                // Else if the tile they clicked on is valid, replace current held tile
                //      with clicked tile
                else if (pHoveredBitmap->IsPresent()) {
                    ChangeHeldTileType(pCursorState, pMenuHovered->Slot);
                }
            }

            // Else if they clicked in the tilemap
            else if (MouseInWindow && 
                     MouseInBrowser == false && 
                     MouseTileInTilemap) {
                        // And they are holding a valid tile
                        meta_bitmap *pHeldTile = pTilemap->TileTypes.Get(pCursorState->HeldSlot);
                        if (pHeldTile->IsPresent()) {
                            // Go to painting, unless user is already secondary painting
                            if (pCursorState->SecondaryMode != PAINTING) {
                                pCursorState->PrimaryMode = PAINTING;
                            }
                        }
                        // If not holding a tile, pick up the one under the cursor, unless it's empty
                        else {
                            s32 TileValue = GetTileValue(pThisFrameState->TileValues, MouseTile); 
                            if (TileValue > 0) {
                                ChangeHeldTileType(pCursorState, TileValue);
                            }
                        }
            }
    }

    // What mode secondary button is in
    if (gpMouse->Secondary.EndedDown == false) {
        pCursorState->SecondaryMode = IDLE;
    }

    // If they clicked the secondary mouse button
    if (pCursorState->SecondaryMode==IDLE &&
        gpMouse->Secondary.EndedDown &&
        gpMouse->Secondary.HalfTransitionCount == 1) {

            pCursorState->SecondaryMode = CONSUMED;
            meta_bitmap *pHeldTileType = pTilemap->TileTypes.Get(pCursorState->HeldSlot);

            // If they are holding a tile, drop it
            if (pHeldTileType->IsPresent()) {
                SetHeldBitmapToNil(pCursorState);
            }
            // Otherwise, check if they are inside the tilemap, and if so, begin painting,
            //      provided they are not already painting with the primary mouse button
            else {
                if (MouseInWindow && 
                    MouseInBrowser == false &&
                    MouseTileInTilemap) {
                    if (pCursorState->PrimaryMode != PAINTING) {
                        pCursorState->SecondaryMode = PAINTING;
                    }
                }
            }
    }

    // ---Drawing---

    // Mouse cursor stuff. Do nothing related to the cursor if it's not in the window.
    if (MouseInWindow) {

        meta_bitmap *pHeldTile = pTilemap->TileTypes.Get(pCursorState->HeldSlot);
        if (pHeldTile->IsPresent())
        {
            DrawHeldTile(pWrappedOsFramebuf, &pHeldTile->Bitmap);
        }

        if (MouseInBrowser) {
            if (pCursorState->HoverTime >= 0.5f 
                && pMenuHovered != nullptr) {
                    DrawFilepathTooltip(pWrappedOsFramebuf, pTransArena, gMousePx, pHoveredBitmap);
            }
        }
        else if (MouseTileInTilemap) { 
                // Outline the tile in the tilemap that the mouse is hovering over
                v2f MouseTileWorldMMin = GetWorldMFromTileCoord(MouseTile);
                v2f OutlineMin = GetScreenPxFromWorldM(MouseTileWorldMMin, pRenderParams);
                v2f MouseTileWorldMMax = GetWorldMFromTileCoord( v2i{MouseTile.X+1, MouseTile.Y+1} );
                v2f OutlineMax = GetScreenPxFromWorldM(MouseTileWorldMMax, pRenderParams);
                DrawSpecialRect(pWrappedOsFramebuf, OutlineMin, OutlineMax, rgb_color{1, 1, 1, 0.5f}, rgb_color{0, 0, 0, 0});

                if (pCursorState->HoverTime >= 0.5f) {
                    s32 HoveredTileValue = GetTileValue(pThisFrameState->TileValues, MouseTile);
                    meta_bitmap *pHoveredTileType = pTileMap->TileTypes.Get(HoveredTileValue);
                    if (pHoveredTileType->IsMissing()) {
                        DrawFilepathTooltip(pWrappedOsFramebuf, pTransArena, gMousePx, pHoveredTileType);
                    }
                }

                // If 
                if (pCursorState->PrimaryMode == PAINTING 
                    && pHeldTile->IsPresent()) {
                        SetTileValue(pThisFrameState->TileValues, MouseTile, pCursorState->HeldSlot);
                }
                // If painting, not in browser, and the mouse is inside the tilemap...
                else if (pCursorState->SecondaryMode == PAINTING && 
                         MouseInBrowser == false &&
                         MouseTileInTilemap) {
                        SetTileValue(pThisFrameState->TileValues, MouseTile, 0);
                }
        }

    }

    // If the user made a change to the tile map, store the current state 
    //      and increment the undo head
    if (ShouldPushUndoStep(*pLastFrameState, *pThisFrameState)) {
        IncrementUndoHead(pUndoState, *pThisFrameState);
    }
    // Otherwise, if the user pushed Redo key combo, try that and if it was valid
    //      draw a fading notification on screen
    else if (gpDevKeys->Ctrl.EndedDown && 
             gpDevKeys->Y.EndedDown && 
             gpDevKeys->Y.HalfTransitionCount == 1) {
            int ProspectiveStep = GetCanonUndoIndex(pUndoState->CurrIdx, 1);
            if (IsRedoStepValid(pUndoState, ProspectiveStep)) {
                int NewStep = ProspectiveStep;
                pThisFrameState = UndoRedoAndGetTheStep(pUndoState, NewStep);
                pGameState->EditorState.DebugStrings.PushNotification(1.0f, "Redo");
            }
    }
    // As above but for undo
    else if (gpDevKeys->Ctrl.EndedDown && 
             gpDevKeys->Z.EndedDown && 
             gpDevKeys->Z.HalfTransitionCount == 1) {
            int ProspectiveStep = GetCanonUndoIndex(pUndoState->CurrIdx, -1);
            if (IsUndoStepValid(pUndoState, ProspectiveStep)) {
                int NewStep = ProspectiveStep;
                pThisFrameState = UndoRedoAndGetTheStep(pUndoState, NewStep);
                pGameState->EditorState.DebugStrings.PushNotification(1.0f, "Undo");
            }
    }

    // This draws all the undo state indices on the screen, marks the head index with an H, and
    //      marks the current index with an arrow
#if 0
    X = 30.0f;
    Y = pBackbuf->Height - 30.0f;
    char Temp[NULL_STRING_LEN];
    for (int Step = 0; Step < MAX_UNDO_STEPS; ++Step) {
        snprintf(Temp, NULL_STRING_LEN, "%s %d %s", Step == pUndoState->HeadIdx ? "H" : "", Step, Step == pUndoState->CurrIdx ? "<-" : "");
        DEBUGDrawText(pBackbuf, X, Y, Temp, pDebugTextArena, color{1, 1, 1, 1});
        Y -= 30.0f;
        if (Y <= 30.0f) {
            Y = pBackbuf->Height - 30.0f;
            X += 200.0f;
        }
    }
#endif

    return *pThisFrameState;
}

static void
InitializeCursorState(cursor_state *pCursorState) 
{
    *pCursorState = {};
    SetHeldBitmapToNil(pCursorState);
}

static v2f
ComputeCameraOffset(v2f CameraPosInWorldPx, f32 TileSidePx)
{
    v2f Result = {};

    f32 CameraPxFromLeftBound = CameraPosInWorldPx.X;
    f32 PxInWorld_X = gTilesInWorldX * TileSidePx;
    f32 CameraPxFromRightBound = PxInWorld_X - CameraPxFromLeftBound;
    f32 HalfScreenPx_X = RES_X * 0.5f;
    f32 OutOfBoundsPxLeft = fmaxf(0, HalfScreenPx_X - CameraPxFromLeftBound);
    f32 OutOfBoundsPxRight = fmaxf(0, HalfScreenPx_X - CameraPxFromRightBound);
    Result.X = OutOfBoundsPxLeft - OutOfBoundsPxRight;

    f32 CameraPxFromUpBound = CameraPosInWorldPx.Y;
    f32 PxInWorld_Y = gTilesInWorldY * TileSidePx;
    f32 CameraPxFromDownBound = PxInWorld_Y - CameraPxFromUpBound;
    f32 HalfScreenPx_Y = RES_Y * 0.5f;
    f32 OutOfBoundsPxUp = fmaxf(0, HalfScreenPx_Y - CameraPxFromUpBound);
    f32 OutOfBoundsPxDown = fmaxf(0, HalfScreenPx_Y - CameraPxFromDownBound);
    Result.Y = OutOfBoundsPxUp - OutOfBoundsPxDown;

    return Result;
}

static void
DrawDebugText(bitmap *pWrappedOsFramebuf, arena *pTempArena, debug_strings *pDebugStrings)
{
    // Draw fps readout
    DrawStbFont(pWrappedOsFramebuf, (pWrappedOsFramebuf->Width * 0.9f), 30.0f, 
                pDebugStrings->FpsReadoutString.Data, pTempArena, rgb_color{0.9f, 0.2f, 0.5f, 1.0f});

    // Draw ad hoc debug strings
    int AdHocStringsHeight = 0;
    for (int Slot = 1; Slot < pDebugStrings->AdHocNextEmptySlot; ++Slot) {
        string *pString = pDebugStrings->GetAdHocString(Slot);
        AdHocStringsHeight += stb_easy_font_height(pString->Data);
    }

    f32 AdHocScale = 3.5f;
    if (AdHocStringsHeight > pWrappedOsFramebuf->Height) {
        AdHocScale *= pWrappedOsFramebuf->Height / AdHocStringsHeight;
    }

    f32 AdHocLineSpacing = stb_easy_font_height("\n") * AdHocScale;

    f32 AdHocX = pWrappedOsFramebuf->Width * 0.025f;
    f32 AdHocY = pWrappedOsFramebuf->Height * 0.025f;
    f32 GoldenRatioStep = TWO_PI * 0.61803398874;
    rgb_color Rgb = {1.0f, 0, 0, 1.0f};
    hsv_color Hsv = RgbToHsv(Rgb);
    for (int i = 1; i < pDebugStrings->AdHocNextEmptySlot; ++i) {
        string *pString = pDebugStrings->GetAdHocString(i);
        DrawStbFont(pWrappedOsFramebuf, AdHocX, AdHocY, pString->Data, pTempArena, Rgb, AdHocScale);
        Hsv.H += GoldenRatioStep;
        if (Hsv.H > TWO_PI) {
            Hsv.H -= TWO_PI;
        }
        Rgb = HsvToRgb(Hsv);
        AdHocY += AdHocLineSpacing;
        for (int i = 0; i < pString->Len; ++i) {
            if (pString->Data[i] == '\n') {
                AdHocY += AdHocLineSpacing;
            }
        }
    }

    // Draw notification strings, which just indicate an event occurred, e.g., undo/redo.
    //      Unlike with ad hoc strings, we assume these will never exceed the buffer 
    //      height with our usual font drawing scale and do not do anything to ensure 
    //      we don't draw off the edge of the screen.
    f32 NotificationScale = 3.5f;
    f32 NotificationLineSpacing = stb_easy_font_height("\n") * NotificationScale;
    v2f NotificationOrigin = {pWrappedOsFramebuf->Width * 0.9f, pWrappedOsFramebuf->Height * 0.95f};
    f32 NotificationY = NotificationOrigin.Y;

    for (int i = 1; i < pDebugStrings->NotificationCapacity; ++i) {
        key_pressed_notification_string *pNotification = pDebugStrings->GetNotification(i);
        if (pDebugStrings->IsNotificationStringValid(pNotification)) {
            f32 Opacity = 1.0f - (pNotification->Elapsed / pNotification->Duration);
            DrawStbFont(pWrappedOsFramebuf, NotificationOrigin.X, NotificationY, 
                        pNotification->String.Data, pTempArena, rgb_color{1.0f, 1.0f, 1.0f, Opacity});
            NotificationY -= NotificationLineSpacing;
        }
    }
}

