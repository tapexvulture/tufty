#pragma once
#include "tufty.h"

static int
GetCanonUndoIndex(int OriginIdx, int Step)
{
    assert(Step == 1 || Step == -1);

    // This is a ring buffer that allows the undo index to be incremented and decremented. 
    // An example to follow as we compute this:
    //      gMaxUndoSteps is 5, so valid slots are 0 through 4 
    //      OriginIdx is 0 
    //      Step is -1
    int Result = ((OriginIdx + Step) % gMaxUndoSteps); // e.g. Using the sample numbers above: 
                                                        //      Result = ((0 - 1) % 5) = -1 % 5 = -1

    // In C++, the result of the expression (Dividend % Divisor) takes the sign of Dividend, 
    //      so if (CurrIdx + step) in the line above evals to negative, 
    //      we add max undo steps again to make it positive.
    Result += gMaxUndoSteps; // e.g. -1 += 5; Result is now 4

    // Wrap values that now exceed the ring buffer size
    Result %= gMaxUndoSteps;

    return Result;

    // Another example, with a non-negative number
    //      OriginIdx = 3
    //      Step = 1
    //
    // int Result = ((3 + 1) % 5) = 4
    // Result += gMaxUndoSteps is 4 += 5; Result is now 9
    // Result %= gMaxUndoSteps is 9 %= 5; Result is now 4.
}

static undo_step **
ReadUndoStep(undo_state *pUndoState, int Idx)
{
    undo_step **ppResult = &pUndoState->UndoStepsArr[Idx];
    return ppResult;
}

static void
WriteUndoStep(undo_step *pWriteHere, const s32 *pTileValues)
{

    size_t NumBytesToCopy = GetByteCountForTypedArray(s32, gTotalTilesInWorld);
    memcpy(pWriteHere->TileValues, pTileValues, NumBytesToCopy);
}

static undo_step *
PushNewUndoStep(arena *pArena)
{
    // The returned struct will have a valid TileValues pointer but 
    //      will not have any values in the array; caller must copy these in
    undo_step *pNew = PushStruct(pArena, undo_step);
    pNew->TileValues = PushArray(pArena, s32, (size_t)gTotalTilesInWorld);
    return pNew;
}

static void
IncrementUndoHead(undo_state *pUndoState, undo_step ToPush)
{
    int NewIdx = GetCanonUndoIndex(pUndoState->HeadIdx, 1);
    undo_step **ppPushHere = ReadUndoStep(pUndoState, NewIdx);
    if (*ppPushHere == nullptr) {
        *ppPushHere = PushNewUndoStep(&pUndoState->UndoStepsArena);
    }
    WriteUndoStep(*ppPushHere, ToPush.TileValues);
    pUndoState->HeadIdx = NewIdx;
    pUndoState->CurrIdx = NewIdx;
}

static b32
IsUndoStepValid(undo_state *pUndoState, int ProspectiveStep)
{
    undo_step **ppCheck = ReadUndoStep(pUndoState, ProspectiveStep);
    if (*ppCheck == nullptr ||                            
        ProspectiveStep == pUndoState->HeadIdx) {
            return false;
    }
    else {
        return true;
    }
}

static b32
IsRedoStepValid(undo_state *pUndoState, int ProspectiveStep)
{
    undo_step **ppCheck = ReadUndoStep(pUndoState, ProspectiveStep);
    if (*ppCheck == nullptr || 
        ProspectiveStep == (pUndoState->HeadIdx)+1 ) {
            return false;
    }
    else {
        return true;
    }
}

static b32
ShouldPushUndoStep(undo_step LastFrameState, undo_step ThisFrameState)
{
    for (int TileIdx = 0; TileIdx < gTotalTilesInWorld; ++TileIdx) {
        if (LastFrameState.TileValues[TileIdx] != ThisFrameState.TileValues[TileIdx]) {
            return true;
        }
    }
    return false;
}

static undo_step *
UndoRedoAndGetTheStep(undo_state *pUndoState, int NewUndoStepIdx)
{
    pUndoState->CurrIdx = NewUndoStepIdx;
    return pUndoState->UndoStepsArr[NewUndoStepIdx];
}

static void
UpdateTilemapAfterEditorExit(tile_map *pTilemap, undo_step UndoStepToCopy)
{
    size_t NumBytesToCopy = GetByteCountForTypedArray(s32, gTotalTilesInWorld);
    memcpy(pTilemap->pTileValues, UndoStepToCopy.TileValues, NumBytesToCopy);
}

static void
ResetUndoState(game_state *pGameState)
{
    undo_state *pUndoState = &pGameState->EditorState.UndoState;
    ResetArena(&pUndoState->UndoStepsArena);
    for (int i = 0; i < gMaxUndoSteps; ++i) {
        pUndoState->UndoStepsArr[i] = nullptr;
    }
    pUndoState->HeadIdx = 0;
    pUndoState->CurrIdx = 0;
    pUndoState->UndoStepsArr[0] = PushNewUndoStep(&pUndoState->UndoStepsArena);
    WriteUndoStep(pUndoState->UndoStepsArr[0], pGameState->TileMap.pTileValues);
}
